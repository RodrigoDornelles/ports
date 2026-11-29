## A session of two machines playing one game, over the frontend's netpacket
## interface (netpacket.c), lockstep: each frame runs only when both players'
## pads for it are here, a pad sampled DELAY frames before it runs so that
## the network has that long to bring the other's.
##
## The host (client id 0) says how the game starts: its levels and coins, the
## game put at the fighter selection, and then its whole state (state.c),
## which has the random seed in it, goes to the client in chunks; both then
## run from the same frame with the same pads, and every SYNC_EVERY frames
## each says a hash of what it holds. If they differ the host gives its state
## again (a resync) and both go on from there, which is also how they start.
##
## Packets, little endian, the first byte what it is:
##   HELLO   client to host: protocol, game, name
##   REFUSE  host to client: why not
##   STATE   host to client: frame, size, chunks, level, coins, host's name
##   CHUNK   host to client: index, bytes
##   READY   client to host: frame, the state is loaded
##   PAD     both: frame, buttons
##   SYNC    both: frame, hash
##   ASK     client to host: a resync, please
##   BYE     either: leaving

import std/os

const
  Protocol = 1'u8
  Delay = 3'u32             ## frames a pad is sampled before it runs
  Ring = 64                 ## frames kept of each player's pads, more than any delay
  SyncEvery = 60'u32
  ChunkSize = 60000
  Patience = 10000'u32      ## ms without hearing from the other before giving up
  Wait = 6'u32              ## ms a frame waits for the other's pad before it is skipped

type
  Phase = enum Off, Alone, Greeting, Sending, Loading, Running, Asking
  PacketKind = enum
    Hello = 1, Refuse, State, Chunk, Ready, Pad, Sync, Ask, Bye

proc mp_send(to: uint16, buf: pointer, len: csize_t) {.importc, cdecl.}
proc mp_poll_receive() {.importc, cdecl.}
proc mp_now_ms(): uint32 {.importc, cdecl.}
proc gamba_net_state(size: var csize_t): ptr UncheckedArray[byte] {.importc, cdecl.}
proc gamba_net_load(data: pointer, size: csize_t, level, arcade: cint): bool {.importc, cdecl.}
proc gamba_net_hash(): uint32 {.importc, cdecl.}
proc gamba_net_prepare(level, arcade: cint) {.importc, cdecl.}
proc gamba_net_end() {.importc, cdecl.}
proc gamba_net_game(): cint {.importc, cdecl.}
proc gamba_net_level(): cint {.importc, cdecl.}
proc gamba_net_arcade(): cint {.importc, cdecl.}
proc gamba_net_username(): cstring {.importc, cdecl.}
proc gamba_net_log(text: cstring) {.importc, cdecl.}
proc c_free(p: pointer) {.importc: "free", header: "<stdlib.h>".}

var
  phase = Off
  host = true
  me = 0                    ## this machine's player, 0 the host's
  other: uint16             ## the frontend's id for the other machine
  taken: bool               ## the host has a client (one: it takes two to play)
  hello, linked: bool       ## the host has its hello, the frontend has let it stay: only then is anything sent
  lastHello: uint32          ## when the client last said hello
  frame: uint32             ## the next frame to run
  pads: array[2, array[Ring, uint16]]
  has: array[2, array[Ring, uint32]]     ## the frame a pad in the ring is of, plus 1
  before: array[2, uint16]               ## each player's pad of the last frame, to tell what was pressed
  names: array[2, string]
  say: string                            ## what the screen says while no frame runs
  heard: uint32                          ## when a packet last came
  ownHash, theirHash: array[Ring, array[2, uint32]]  ## frame plus 1, hash
  incoming: seq[byte]                    ## the state being received
  chunks, got: int
  stateFrame: uint32
  stateLevel, stateCoins: cint

proc put8(b: var seq[byte], v: uint8) = b.add v
proc put16(b: var seq[byte], v: uint16) =
  b.add uint8(v and 0xff)
  b.add uint8(v shr 8)
proc put32(b: var seq[byte], v: uint32) =
  for k in 0 .. 3: b.add uint8(v shr (8 * k) and 0xff)
proc putText(b: var seq[byte], s: string) =
  let n = min(s.len, 15)
  b.add uint8(n)
  for k in 0 ..< n: b.add uint8(s[k])

proc get16(b: ptr UncheckedArray[byte], at: int): uint16 = uint16(b[at]) or uint16(b[at + 1]) shl 8
proc get32(b: ptr UncheckedArray[byte], at: int): uint32 =
  for k in 0 .. 3: result = result or uint32(b[at + k]) shl (8 * k)

proc send(b: seq[byte]) =
  if b.len > 0: mp_send(other, unsafeAddr b[0], csize_t(b.len))

proc packet(kind: PacketKind): seq[byte] = @[uint8(kind)]

proc listen(b: ptr UncheckedArray[byte], at, len: int): string =
  let n = int(b[at])
  if at + 1 + n > len: return ""
  for k in 0 ..< n: result.add char(b[at + 1 + k])

proc known(player: int, f: uint32): bool = has[player][int(f mod Ring)] == f + 1

proc store(player: int, f: uint32, buttons: uint16) =
  pads[player][int(f mod Ring)] = buttons
  has[player][int(f mod Ring)] = f + 1

## from this frame on, the pads of the delay are none, as at the start: neither
## machine has sent any yet, and both know it
proc begin(at: uint32) =
  gamba_net_log(cstring("running from frame " & $at & ", " & names[0] & " (host) and " & names[1]))
  frame = at
  for p in 0 .. 1:
    for k in 0 ..< Ring: has[p][k] = 0
    before[p] = 0
    for k in 0'u32 ..< Delay: store(p, at + k, 0)
  for k in 0 ..< Ring:
    ownHash[k] = [0'u32, 0]
    theirHash[k] = [0'u32, 0]
  phase = Running
  heard = mp_now_ms()

proc leave(why: string) =
  gamba_net_log(cstring("ended: " & why))
  if phase != Off:
    gamba_net_end()
  say = why
  phase = if host and phase != Off: Alone else: Off

## the state, to the client, in chunks of what a packet may hold
proc giveState(first: bool) =
  var level = gamba_net_level()
  var coins = gamba_net_arcade()
  if first:
    gamba_net_prepare(level, coins)
  var size: csize_t
  let data = gamba_net_state(size)
  if data == nil:
    leave("No state to give")
    return
  let total = int(size)
  let count = (total + ChunkSize - 1) div ChunkSize
  var head = packet(State)
  head.put32 frame
  head.put32 uint32(total)
  head.put16 uint16(count)
  head.put8 uint8(level)
  head.put8 uint8(coins)
  head.putText names[0]
  send head
  for c in 0 ..< count:
    var part = packet(Chunk)
    part.put16 uint16(c)
    for k in c * ChunkSize ..< min(total, (c + 1) * ChunkSize): part.add data[k]
    send part
  c_free(data)
  stateFrame = frame
  phase = Sending
  heard = mp_now_ms()
  say = "Sincronizando..."

proc compare(f: uint32) =
  let k = int(f mod Ring)
  if ownHash[k][0] != f + 1 or theirHash[k][0] != f + 1: return
  if ownHash[k][1] == theirHash[k][1]: return
  gamba_net_log(cstring("the hashes of frame " & $f & " differ, a resync"))
  if host:
    giveState(false)
  else:
    var ask = packet(Ask)
    ask.put32 f
    send ask
    phase = Asking
    say = "Resincronizando..."
    heard = mp_now_ms()

proc mp_on_start(id: uint16) {.exportc, cdecl.} =
  taken = false
  hello = false
  linked = false
  host = id == 0
  me = int(id)
  names[me] = $gamba_net_username()
  other = if host: 1 else: 0
  phase = if host: Alone else: Greeting
  heard = mp_now_ms()
  say = "Conectando..."
  gamba_net_log(cstring(if host: "hosting" else: "joined as client " & $id))

## the client says who it is, again until the host answers: what is sent
## before the frontend counts it as playing is dropped, without a word
proc sayHello() =
  var packet = packet(Hello)
  packet.put8 Protocol
  packet.put8 uint8(gamba_net_game())
  packet.putText names[me]
  send packet
  lastHello = mp_now_ms()

proc mp_on_stop() {.exportc, cdecl.} =
  if phase != Off: gamba_net_end()
  phase = Off

## the frontend asks if this client may stay; its first packet may have come before the question
proc mp_on_connected(id: uint16): bool {.exportc, cdecl.} =
  if phase == Off or (taken and id != other): return false
  taken = true
  linked = true
  other = id
  true

proc mp_on_disconnected(id: uint16) {.exportc, cdecl.} =
  if host and id == other and phase != Off:
    taken = false
    hello = false
    linked = false
    leave("O outro jogador saiu")

proc mp_active(): bool {.exportc, cdecl.} = phase != Off

## where the session is, for the lobby's menus
proc inSession*(): bool = phase notin {Off, Alone}
proc hostWaiting*(): bool = host and phase == Alone
proc sessionOff*(): bool = phase == Off

proc mp_frame(): uint32 {.exportc, cdecl.} = frame

proc mp_status(): cstring {.exportc, cdecl.} = cstring(say)

proc mp_name(slot: cint): cstring {.exportc, cdecl.} = cstring(names[slot])

proc mp_on_receive(buf: pointer, len: csize_t, id: uint16) {.exportc, cdecl.} =
  let b = cast[ptr UncheckedArray[byte]](buf)
  let n = int(len)
  if n < 1 or phase == Off: return
  heard = mp_now_ms()
  if host: other = id
  case PacketKind(b[0])
  of Hello:
    if not host or n < 4 or phase != Alone: return
    if taken and id != other: return
    taken = true
    if b[1] != Protocol or int(b[2]) != int(gamba_net_game()):
      var no = packet(Refuse)
      no.put8(if b[1] != Protocol: 1'u8 else: 2'u8)
      send no
      return
    names[1] = listen(b, 3, n)
    hello = true
    phase = Greeting
    frame = 0
  of Refuse:
    leave(if n > 1 and b[1] == 1: "Versao do protocolo diferente" else: "Jogo diferente do host")
    phase = Off
  of State:
    if host or n < 13: return
    stateFrame = get32(b, 1)
    let total = int(get32(b, 5))
    chunks = int(get16(b, 9))
    stateLevel = cint(b[11])
    stateCoins = cint(b[12])
    names[0] = listen(b, 13, n)
    incoming = newSeq[byte](total)
    got = 0
    phase = Loading
    say = "Sincronizando..."
  of Chunk:
    if host or phase != Loading or n < 3: return
    let at = int(get16(b, 1)) * ChunkSize
    for k in 3 ..< n:
      if at + k - 3 < incoming.len: incoming[at + k - 3] = b[k]
    inc got
    if got == chunks:
      if incoming.len > 0 and gamba_net_load(addr incoming[0], csize_t(incoming.len), stateLevel, stateCoins):
        begin(stateFrame)
        var ready = packet(Ready)
        ready.put32 stateFrame
        send ready
      else:
        leave("O estado do host nao carregou")
        phase = Off
      incoming = @[]
  of Ready:
    if host and phase == Sending and n >= 5 and get32(b, 1) == stateFrame:
      begin(stateFrame)
  of Pad:
    if n < 7 or phase != Running: return
    store(1 - me, get32(b, 1), get16(b, 5))
  of Sync:
    if n < 9 or phase != Running: return
    let f = get32(b, 1)
    theirHash[int(f mod Ring)] = [f + 1, get32(b, 5)]
    compare(f)
  of Ask:
    if host and phase == Running: giveState(false)
  of Bye:
    leave("O outro jogador saiu")

proc mp_step(local: uint16, held, pressed: ptr UncheckedArray[uint16]): cint {.exportc, cdecl.} =
  case phase
  of Off, Alone: return 0
  of Greeting, Sending, Loading, Asking:
    mp_poll_receive()
    if phase == Greeting:
      if host and hello and linked:
        giveState(true)
      elif not host and mp_now_ms() - lastHello > 500:
        sayHello()
    if mp_now_ms() - heard > Patience:
      leave("Sem resposta do outro jogador")
      return 0
    return 2
  of Running:
    let began = mp_now_ms()
    while phase == Running and not (known(0, frame) and known(1, frame)):
      mp_poll_receive()
      if phase != Running: return 2
      if mp_now_ms() - began > Wait:
        if mp_now_ms() - heard > Patience:
          leave("Sem resposta do outro jogador")
          return 0
        say = "Aguardando o outro jogador..."
        return 2
      sleep(1)
    if phase != Running: return 2
    for p in 0 .. 1:
      held[p] = pads[p][int(frame mod Ring)]
      pressed[p] = held[p] and not before[p]
      before[p] = held[p]
    let ahead = frame + Delay
    store(me, ahead, local)
    var pad = packet(Pad)
    pad.put32 ahead
    pad.put16 local
    send pad
    return 1

proc mp_after() {.exportc, cdecl.} =
  let f = frame
  inc frame
  if f mod SyncEvery == 0 and phase == Running:
    ownHash[int(f mod Ring)] = [f + 1, gamba_net_hash()]
    var sync = packet(Sync)
    sync.put32 f
    sync.put32 ownHash[int(f mod Ring)][1]
    send sync
    compare(f)

## A session of the host and its clients, up to as many as the game takes (3
## for Fainou Faiti), over the frontend's netpacket interface (netpacket.c),
## lockstep: each frame runs only when every player's pads for it are here, a
## pad sampled DELAY frames before it runs so that the network has that long
## to bring the others'. A client talks to the host only, which gives the pads
## it has of the others on.
##
## With a lobby (the frontend has rooms, lobby.nim) they wait first in the
## room: each client says it is there and marks itself ready, and the host,
## when all are, starts the match (or sends one away). When the fight is over
## the host says so and all are back in the room; a player who leaves in the
## match takes it back to the room too.
##
## The host (client id 0) says how the game starts: its levels and coins, who
## plays, the game put where they all are in, and then its whole state
## (state.c), which has the random seed in it, goes to the clients in chunks;
## all then run from the same frame with the same pads, and every SYNC_EVERY
## frames each client says a hash of what it holds. If one differs the host
## gives its state again (a resync) and all go on from there, which is also
## how they start.
##
## Packets, little endian, the first byte what it is:
##   HELLO   client to host: protocol, game, name
##   REFUSE  host to client: why not
##   STATE   host to client: frame, size, chunks, level, coins, who plays, host's name
##   CHUNK   host to client: index, bytes
##   READY   client to host: frame, the state is loaded
##   PAD     both: player, frame, buttons (the host gives the clients' on)
##   SYNC    client to host: frame, hash
##   BYE     either: leaving
##   ROSTER  host to clients, the room: players, and of each if it is here, if it is ready, what it picks, its name; the host's place
##   MARK    client to host: it is ready or not, what it picks
##   KICK    host to client: out
##   OVER    host to clients: the match is over, back to the room

import std/os

const
  Protocol = 3'u8
  Delay = 3'u32             ## frames a pad is sampled before it runs
  Ring = 64                 ## frames kept of each player's pads, more than any delay
  SyncEvery = 60'u32
  ChunkSize = 60000
  Patience = 10000'u32      ## ms without hearing from another before giving up
  Wait = 6'u32              ## ms a frame waits for the others' pads before it is skipped
  MaxPlayers = 3

type
  Phase = enum Off, Alone, Greeting, Lobby, Sending, Loading, Running
  PacketKind = enum
    Hello = 1, Refuse, State, Chunk, Ready, Pad, Sync, Bye, Roster, Mark, Kick, Over
  Hashes = array[Ring, array[2, uint32]]  ## frame plus 1, hash

proc mp_send(to: uint16, buf: pointer, len: csize_t) {.importc, cdecl.}
proc mp_poll_receive() {.importc, cdecl.}
proc mp_now_ms(): uint32 {.importc, cdecl.}
proc gamba_net_state(size: var csize_t): ptr UncheckedArray[byte] {.importc, cdecl.}
proc gamba_net_load(data: pointer, size: csize_t, level, credits: cint): bool {.importc, cdecl.}
proc gamba_net_hash(): uint32 {.importc, cdecl.}
proc gamba_net_prepare(level, credits: cint, players: cuint, picks: ptr uint8, place: cuint) {.importc, cdecl.}
proc gamba_net_picks(): cint {.importc, cdecl.}
proc gamba_net_places(): cint {.importc, cdecl.}
proc gamba_net_end() {.importc, cdecl.}
proc gamba_net_game(): cint {.importc, cdecl.}
proc gamba_net_players(): cint {.importc, cdecl.}
proc gamba_net_level(): cint {.importc, cdecl.}
proc gamba_net_credits(): cint {.importc, cdecl.}
proc gamba_net_username(): cstring {.importc, cdecl.}
proc gamba_net_log(text: cstring) {.importc, cdecl.}
proc gamba_net_over(): bool {.importc, cdecl.}
proc c_free(p: pointer) {.importc: "free", header: "<stdlib.h>".}

var
  phase = Off
  host = true
  me = 0                    ## this machine's player, 0 the host's, a client's its id
  count = 2                 ## the players the game takes
  taken, hello, linked, welcomed, loaded: array[MaxPlayers, bool]  ## the host's, by client: a packet came, its hello, the frontend lets it stay, the room knows it, its state is loaded
  seen: array[MaxPlayers, bool]          ## a client's: who the host says is in the room
  ready: array[MaxPlayers, bool]         ## who marked itself ready
  picks: array[MaxPlayers, uint8]        ## what each picks (a character): an index of the game's labels
  place: uint8                           ## what the host chose (a stage), the same
  active: array[MaxPlayers, bool]        ## who plays the match
  lastHello: uint32          ## when the client last said hello
  frame: uint32             ## the next frame to run
  pads: array[MaxPlayers, array[Ring, uint16]]
  has: array[MaxPlayers, array[Ring, uint32]]     ## the frame a pad in the ring is of, plus 1
  before: array[MaxPlayers, uint16]               ## each player's pad of the last frame, to tell what was pressed
  names: array[MaxPlayers, string]
  say: string                            ## what the screen says while no frame runs
  heardAt: array[MaxPlayers, uint32]     ## when a packet last came from each (a client's: [0], the host)
  ownHash: Hashes
  theirHash: array[MaxPlayers, Hashes]
  incoming: seq[byte]                    ## the state being received
  chunks, got: int
  stateFrame: uint32
  stateLevel, stateCoins: cint
  stateActive: uint8
  rooms: bool                            ## the frontend has a lobby: the session waits in its room
  kicked: seq[string]                    ## the names the host sent away
  why: string                            ## what ended the session
  lastBeat: uint32                       ## when the room was last told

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

## the host's client is here: it said hello and the frontend lets it stay,
## the only time anything may be sent to it
proc present(p: int): bool =
  if host: hello[p] and linked[p] else: seen[p]

proc sendTo(p: int, b: seq[byte]) =
  if b.len > 0: mp_send(uint16(p), unsafeAddr b[0], csize_t(b.len))

## the host to its clients: those who play the match, or those in the room; but not one
proc sendAll(b: seq[byte], match: bool, but = -1) =
  for p in 1 ..< count:
    if p != but and (if match: active[p] else: present(p)): sendTo(p, b)

## a packet to whoever the host is, or to the clients
proc tell(b: seq[byte]) =
  if host: sendAll(b, true) else: sendTo(0, b)

proc packet(kind: PacketKind): seq[byte] = @[uint8(kind)]

proc listen(b: ptr UncheckedArray[byte], at, len: int): string =
  let n = int(b[at])
  if at + 1 + n > len: return ""
  for k in 0 ..< n: result.add char(b[at + 1 + k])

proc known(player: int, f: uint32): bool = has[player][int(f mod Ring)] == f + 1

proc store(player: int, f: uint32, buttons: uint16) =
  pads[player][int(f mod Ring)] = buttons
  has[player][int(f mod Ring)] = f + 1

proc everyoneKnown(): bool =
  for p in 0 ..< count:
    if active[p] and not known(p, frame): return false
  true

## from this frame on, the pads of the delay are none, as at the start: nobody
## has sent any yet, and all know it
proc begin(at: uint32) =
  var who = names[0] & " (host)"
  for p in 1 ..< count:
    if active[p]: who.add ", " & names[p]
  gamba_net_log(cstring("running from frame " & $at & ", " & who))
  frame = at
  for p in 0 ..< MaxPlayers:
    for k in 0 ..< Ring: has[p][k] = 0
    before[p] = 0
    for k in 0'u32 ..< Delay: store(p, at + k, 0)
    theirHash[p] = default(Hashes)
    heardAt[p] = mp_now_ms()
  ownHash = default(Hashes)
  phase = Running

proc forget(p: int) =
  taken[p] = false
  hello[p] = false
  linked[p] = false
  welcomed[p] = false
  loaded[p] = false
  ready[p] = false
  active[p] = false
  names[p] = ""

proc leave(reason: string) =
  gamba_net_log(cstring("ended: " & reason))
  if phase != Off:
    gamba_net_end()
  say = reason
  why = reason
  if host:
    for p in 1 ..< MaxPlayers: forget p
  phase = if host and phase != Off: Alone else: Off

## the state, to the clients, in chunks of what a packet may hold
proc giveState(first: bool) =
  var level = gamba_net_level()
  var coins = gamba_net_credits()
  if first:
    var mask = 1'u32
    for p in 1 ..< count:
      active[p] = present(p)
      if active[p]: mask = mask or (1'u32 shl p)
    active[0] = true
    gamba_net_prepare(level, coins, mask, addr picks[0], cuint(place))
  var size: csize_t
  let data = gamba_net_state(size)
  if data == nil:
    leave("No state to give")
    return
  let total = int(size)
  let pieces = (total + ChunkSize - 1) div ChunkSize
  var mask = 0'u8
  for p in 0 ..< count:
    if active[p]: mask = mask or uint8(1 shl p)
  var head = packet(State)
  head.put32 frame
  head.put32 uint32(total)
  head.put16 uint16(pieces)
  head.put8 uint8(level)
  head.put8 uint8(coins)
  head.put8 mask
  head.putText names[0]
  sendAll(head, true)
  for c in 0 ..< pieces:
    var part = packet(Chunk)
    part.put16 uint16(c)
    for k in c * ChunkSize ..< min(total, (c + 1) * ChunkSize): part.add data[k]
    sendAll(part, true)
  c_free(data)
  stateFrame = frame
  for p in 0 ..< MaxPlayers: loaded[p] = false
  phase = Sending
  for p in 0 ..< MaxPlayers: heardAt[p] = mp_now_ms()
  say = "Sincronizando..."

## the host's, when a client's hash of a frame differs from its own: the state again to all
proc compare(f: uint32, p: int) =
  let k = int(f mod Ring)
  if ownHash[k][0] != f + 1 or theirHash[p][k][0] != f + 1: return
  if ownHash[k][1] == theirHash[p][k][1]: return
  gamba_net_log(cstring("the hashes of frame " & $f & " of " & names[p] & " differ, a resync"))
  giveState(false)

## the room: who is here and ready, which the host tells every second and when it changes
proc sendRoster() =
  var roster = packet(Roster)
  roster.put8 uint8(count)
  for p in 0 ..< count:
    roster.put8 uint8(int(p == 0 or present(p)) or int(ready[p]) shl 1)
    roster.put8 picks[p]
    roster.putText names[p]
  roster.put8 place
  sendAll(roster, false)
  lastBeat = mp_now_ms()

proc sendMark() =
  var mark = packet(Mark)
  mark.put8 uint8(ready[me])
  mark.put8 picks[me]
  sendTo(0, mark)
  lastBeat = mp_now_ms()

## the match is over: all in the room, nobody ready
proc toLobby() =
  gamba_net_log("the match is over, back in the room")
  gamba_net_end()
  phase = Lobby
  for p in 0 ..< MaxPlayers:
    ready[p] = false
    active[p] = false
  say = ""
  lastBeat = 0
  for p in 0 ..< MaxPlayers: heardAt[p] = mp_now_ms()

## a client is gone (or sent away): the room again, or the host alone if it was the last; a match
## it was in is over for all
proc drop(p: int, reason: string) =
  gamba_net_log(cstring(names[p] & " left: " & reason))
  let match = phase in {Sending, Running}
  forget p
  var others = false
  for q in 1 ..< count: others = others or present(q)
  if match:
    if others:
      sendAll(packet(Over), false)
      toLobby()
      say = reason
      sendRoster()
    else:
      leave(reason)
  elif phase == Lobby:
    if others: sendRoster() else: phase = Alone

proc mp_on_start(id: uint16) {.exportc, cdecl.} =
  host = id == 0
  me = int(id)
  count = clamp(int(gamba_net_players()), 2, MaxPlayers)
  for p in 0 ..< MaxPlayers:
    forget p
    seen[p] = false
  names[me] = $gamba_net_username()
  picks = default(array[MaxPlayers, uint8])
  place = 0
  kicked = @[]
  why = ""
  phase = if host: Alone else: Greeting
  for p in 0 ..< MaxPlayers: heardAt[p] = mp_now_ms()
  say = "Conectando..."
  gamba_net_log(cstring(if host: "hosting" else: "joined as client " & $id))

## the client says who it is, again until the host answers: what is sent
## before the frontend counts it as playing is dropped, without a word
proc sayHello() =
  var packet = packet(Hello)
  packet.put8 Protocol
  packet.put8 uint8(gamba_net_game())
  packet.putText names[me]
  sendTo(0, packet)
  lastHello = mp_now_ms()

proc mp_on_stop() {.exportc, cdecl.} =
  if phase != Off: gamba_net_end()
  phase = Off

## the frontend asks if this client may stay; its first packet may have come before the question
proc mp_on_connected(id: uint16): bool {.exportc, cdecl.} =
  let p = int(id)
  if phase notin {Alone, Lobby} or p < 1 or p >= count: return false
  taken[p] = true
  linked[p] = true
  true

proc mp_on_disconnected(id: uint16) {.exportc, cdecl.} =
  let p = int(id)
  if host and phase != Off and p >= 1 and p < count and taken[p]:
    drop(p, "O outro jogador saiu")

proc mp_active(): bool {.exportc, cdecl.} = phase != Off

## where the session is, for the lobby's menus
proc setRooms*(on: bool) = rooms = on
proc inMatch*(): bool = phase in {Sending, Loading, Running}
proc inLobby*(): bool = phase == Lobby
proc hostWaiting*(): bool = host and phase == Alone
proc sessionOff*(): bool = phase == Off
proc isHost*(): bool = host
proc mySlot*(): int = me
proc slots*(): int = count
proc slotHere*(p: int): bool = p == 0 and host or present(p)
proc slotName*(p: int): string = names[p]
proc slotReady*(p: int): bool = ready[p]
proc slotPick*(p: int): int = int(picks[p])
proc placeChosen*(): int = int(place)
proc sessionWhy*(): string = why

## the host may start: somebody is here, and all that are are ready
proc canStart*(): bool =
  var any = false
  for p in 1 ..< count:
    if present(p):
      if not ready[p]: return false
      any = true
  any

proc mp_frame(): uint32 {.exportc, cdecl.} = frame

proc mp_status(): cstring {.exportc, cdecl.} = cstring(say)

proc mp_name(slot: cint): cstring {.exportc, cdecl.} = cstring(names[slot])

proc mp_on_receive(buf: pointer, len: csize_t, id: uint16) {.exportc, cdecl.} =
  let b = cast[ptr UncheckedArray[byte]](buf)
  let n = int(len)
  if n < 1 or phase == Off: return
  let sender = if host: int(id) else: 0
  if sender < 0 or sender >= count: return
  heardAt[sender] = mp_now_ms()
  case PacketKind(b[0])
  of Hello:
    if not host or n < 4 or phase notin {Alone, Lobby} or sender == 0 or hello[sender]: return
    taken[sender] = true
    let who = listen(b, 3, n)
    if b[1] != Protocol or int(b[2]) != int(gamba_net_game()) or who in kicked:
      var no = packet(Refuse)
      no.put8(if b[1] != Protocol: 1'u8 elif who in kicked: 3'u8 else: 2'u8)
      sendTo(sender, no)
      taken[sender] = false
      return
    names[sender] = who
    hello[sender] = true
  of Refuse:
    leave(if n > 1 and b[1] == 1: "Versao do protocolo diferente"
      elif n > 1 and b[1] == 3: "Voce foi expulso da partida" else: "Jogo diferente do host")
    phase = Off
  of State:
    if host or n < 14: return
    stateFrame = get32(b, 1)
    let total = int(get32(b, 5))
    chunks = int(get16(b, 9))
    stateLevel = cint(b[11])
    stateCoins = cint(b[12])
    stateActive = b[13]
    names[0] = listen(b, 14, n)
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
        for p in 0 ..< MaxPlayers: active[p] = p < count and (stateActive shr p and 1) == 1
        begin(stateFrame)
        var done = packet(Ready)
        done.put32 stateFrame
        sendTo(0, done)
      else:
        leave("O estado do host nao carregou")
        phase = Off
      incoming = @[]
  of Ready:
    if host and phase == Sending and n >= 5 and get32(b, 1) == stateFrame:
      loaded[sender] = true
      var all = true
      for p in 1 ..< count:
        all = all and (not active[p] or loaded[p])
      if all: begin(stateFrame)
  of Pad:
    if n < 8 or phase != Running: return
    let player = int(b[1])
    if player >= count or not active[player] or player == me: return
    if host:
      if player != sender: return
      var again = newSeq[byte](n)
      for k in 0 ..< n: again[k] = b[k]
      sendAll(again, true, sender)
    store(player, get32(b, 2), get16(b, 6))
  of Sync:
    if not host or n < 9 or phase != Running or sender == 0: return
    let f = get32(b, 1)
    theirHash[sender][int(f mod Ring)] = [f + 1, get32(b, 5)]
    compare(f, sender)
  of Bye:
    if host: drop(sender, "O outro jogador saiu") else: leave("O host saiu")
  of Roster:
    if host or n < 2 or phase notin {Greeting, Lobby}: return
    count = clamp(int(b[1]), 2, MaxPlayers)
    var at = 2
    for p in 0 ..< count:
      if at + 2 >= n: return
      seen[p] = (b[at] and 1) == 1
      ready[p] = (b[at] and 2) == 2
      picks[p] = b[at + 1]
      names[p] = listen(b, at + 2, n)
      at += 3 + int(b[at + 2])
    if at < n: place = b[at]
    if phase == Greeting:
      phase = Lobby
      say = ""
  of Mark:
    if host and phase == Lobby and n >= 3:
      ready[sender] = b[1] == 1
      picks[sender] = uint8(min(int(b[2]), max(0, int(gamba_net_picks()) - 1)))
      sendRoster()
  of Kick:
    if not host and phase in {Greeting, Lobby}: leave("Voce foi expulso da partida")
  of Over:
    if not host and phase in {Loading, Running}: toLobby()

## the host's: whoever is silent too long is gone
proc watch() =
  let now = mp_now_ms()
  if host:
    for p in 1 ..< count:
      if (phase == Lobby and present(p)) or (phase in {Sending, Running} and active[p]):
        if now - heardAt[p] > Patience:
          drop(p, "Sem resposta do outro jogador")
          if phase == Off: return
  elif phase in {Greeting, Lobby, Loading, Running} and now - heardAt[0] > Patience:
    leave("Sem resposta do host")

## the host takes in the clients that arrived, telling the room
proc welcome() =
  var changed = false
  for p in 1 ..< count:
    if present(p) != welcomed[p]:
      welcomed[p] = present(p)
      changed = true
  if not changed: return
  var any = false
  for p in 1 ..< count: any = any or present(p)
  if any and phase == Alone: phase = Lobby
  sendRoster()

## the room of the lobby's menu, a frame at a time: the packets, the greeting,
## the news of each side every second, and the patience with the others
proc roomService*() =
  if not rooms or phase notin {Alone, Greeting, Lobby}: return
  mp_poll_receive()
  if host:
    welcome()
    if phase == Lobby and mp_now_ms() - lastBeat > 1000: sendRoster()
  elif phase == Greeting and mp_now_ms() - lastHello > 500:
    sayHello()
  elif phase == Lobby and mp_now_ms() - lastBeat > 1000:
    sendMark()
  if phase != Off: watch()

## this player picks (an index of the game's labels), the host telling the room
proc pick*(v: int) =
  if phase notin {Alone, Lobby}: return
  picks[me] = uint8(clamp(v, 0, max(0, int(gamba_net_picks()) - 1)))
  if phase == Lobby:
    if host: sendRoster() else: sendMark()

## the host chooses the place (an index of the game's labels), telling the room
proc choosePlace*(v: int) =
  if not host or phase notin {Alone, Lobby}: return
  place = uint8(clamp(v, 0, max(0, int(gamba_net_places()) - 1)))
  if phase == Lobby: sendRoster()

## a client says it is ready or not
proc markReady*(on: bool) =
  if host or phase != Lobby: return
  ready[me] = on
  sendMark()

## the host starts the match, if all are ready
proc startMatch*() =
  if not host or phase != Lobby or not canStart(): return
  frame = 0
  giveState(true)

## the host sends a client away, who may not come back to this room
proc kickSlot*(p: int) =
  if not host or phase != Lobby or p < 1 or p >= count or not present(p): return
  kicked.add names[p]
  sendTo(p, packet(Kick))
  drop(p, "Expulso")

proc mp_step(local: uint16, held, pressed: ptr UncheckedArray[uint16]): cint {.exportc, cdecl.} =
  case phase
  of Off: return 0
  of Alone:
    if not rooms:
      var all = true
      for p in 1 ..< count: all = all and present(p)
      if all: giveState(true)
    return 0
  of Greeting, Lobby, Sending, Loading:
    mp_poll_receive()
    if phase == Greeting and not rooms and not host and mp_now_ms() - lastHello > 500:
      sayHello()
    watch()
    if phase == Off: return 0
    return 2
  of Running:
    let began = mp_now_ms()
    while phase == Running and not everyoneKnown():
      mp_poll_receive()
      if phase != Running: return 2
      if mp_now_ms() - began > Wait:
        watch()
        if phase == Off: return 0
        say = "Aguardando os outros jogadores..."
        return 2
      sleep(1)
    if phase != Running: return 2
    for p in 0 ..< MaxPlayers:
      held[p] = if active[p]: pads[p][int(frame mod Ring)] else: 0
      pressed[p] = held[p] and not before[p]
      before[p] = held[p]
    let ahead = frame + Delay
    store(me, ahead, local)
    var pad = packet(Pad)
    pad.put8 uint8(me)
    pad.put32 ahead
    pad.put16 local
    tell pad
    return 1

proc mp_after() {.exportc, cdecl.} =
  let f = frame
  inc frame
  if f mod SyncEvery == 0 and phase == Running:
    ownHash[int(f mod Ring)] = [f + 1, gamba_net_hash()]
    if host:
      for p in 1 ..< count:
        if active[p]: compare(f, p)
    else:
      var sync = packet(Sync)
      sync.put32 f
      sync.put32 ownHash[int(f mod Ring)][1]
      sendTo(0, sync)
  if rooms and host and phase == Running and gamba_net_over():
    sendAll(packet(Over), false)
    toLobby()
    sendRoster()

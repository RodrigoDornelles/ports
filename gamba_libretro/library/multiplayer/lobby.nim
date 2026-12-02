## The lobby's menus, when the frontend is one that has rooms (lobby.c): the
## first screen of the game, Local play, Create match and Find match, drawn by
## the core over the game's screen, which does not run while one is up.
## Creating a match asks the frontend to host it (listed in the lobby, through
## a relay or, in the browser, straight); the list is the lobby's, of the
## rooms of this core; joining one asks the frontend to connect. Both then
## wait in the room (session.nim): the guest marks itself ready, the host
## starts the match when it is, or sends the guest away. The room comes back
## when the fight is over, and a session that ends brings the menu back.

import std/[json, strutils]
import session

type
  Screen = enum Hidden, Main, Rooms, Joining, Creating, Lobby, Notice
  Status = enum Ok, OtherGame, OtherVersion, Password
  Room = object
    nick, game, version, host, session, server: string
    players: int
    port: uint16
    status: Status

const
  LobbyReady = 2
  LobbyFailed = 3
  Relayed = 3              ## host_method of a room through a relay
  Handles = ["", "saopaulo", "nyc", "madrid", "singapore"]
  Visible = 4              ## rooms on the screen
  Patience = 12000'u32     ## ms to be in a room we asked to host or join

  PadB = 0                 ## bits of the pad (RETRO_DEVICE_ID_JOYPAD_*)
  PadY = 1
  Select = 2
  Start = 3
  Up = 4
  Down = 5
  Left = 6
  Right = 7
  PadA = 8
  PadX = 9

proc lobby_available(): bool {.importc, cdecl.}
proc lobby_list(refresh: bool, json: var cstring, size: var csize_t): cint {.importc, cdecl.}
proc lobby_host(game: cstring, listed: bool, relay: cstring, players: cuint) {.importc, cdecl.}
proc lobby_join(host: cstring, port: uint16, session: cstring) {.importc, cdecl.}
proc lobby_leave() {.importc, cdecl.}
proc lobby_browser(): bool {.importc, cdecl.}
proc lobby_begin() {.importc, cdecl.}
proc lobby_text(x, y, size: cint, color: uint32, text: cstring, align: cint) {.importc, cdecl.}
proc lobby_text_width(size: cint, text: cstring): cint {.importc, cdecl.}
proc lobby_box(l, t, r, b: cint, color: uint32, fill: bool) {.importc, cdecl.}
proc lobby_arrows(x, y: cint) {.importc, cdecl.}
proc lobby_denied() {.importc, cdecl.}
proc gamba_net_game_name(): cstring {.importc, cdecl.}
proc gamba_net_players(): cint {.importc, cdecl.}
proc gamba_net_version(): cstring {.importc, cdecl.}
proc mp_now_ms(): uint32 {.importc, cdecl.}
proc gamba_net_log(text: cstring) {.importc, cdecl.}

var
  enabled = false
  screen = Hidden
  cursor = 0
  before: uint16
  relay = 1                 ## in Handles: Sao Paulo, none in the browser
  rooms: seq[Room]
  fetched = false           ## the list asked for, not yet read
  failed = false
  member = false            ## in a session of ours, the room or the match
  since: uint32
  notice: string

proc text(n: JsonNode, key: string): string =
  if n.hasKey(key) and n[key].kind == JString: n[key].getStr else: ""

proc number(n: JsonNode, key: string): int =
  if not n.hasKey(key): return 0
  case n[key].kind
  of JInt: n[key].getInt
  of JString: (try: parseInt(n[key].getStr) except ValueError: 0)
  else: 0

proc flag(n: JsonNode, key: string): bool =
  if not n.hasKey(key): return false
  case n[key].kind
  of JBool: n[key].getBool
  of JInt: n[key].getInt != 0
  of JString: n[key].getStr in ["true", "1"]
  else: false

## where a room is played from: the region of its relay by its address, or
## the host's country
proc where(r: Room, country: string): string =
  if r.session == "":
    return if country == "": "DIRECT" else: country.toUpperAscii
  for (prefix, name) in [("southamerica-east1.", "S\xC3O PAULO"), ("us-east1.", "NEW YORK"),
      ("europe-west1.", "MADRID"), ("asia-southeast1.", "SINGAPORE")]:
    if r.host.toLowerAscii.startsWith(prefix): return name
  r.host.split('.')[0]

## the lobby's list: an array of {"fields": {...}}, the rooms of this core
proc read(raw: string) =
  rooms.setLen 0
  try:
    for item in parseJson(raw):
      let f = if item.hasKey("fields"): item["fields"] else: item
      if f.text("core_name").toLowerAscii != "cybergamba": continue
      var r = Room(nick: f.text("username"), game: f.text("game_name"), version: f.text("core_version"),
        players: f.number("player_count"))
      let relayed = f.text("mitm_session")
      if relayed != "" and f.number("host_method") == Relayed:
        r.host = f.text("mitm_ip")
        r.port = uint16(f.number("mitm_port"))
        r.session = relayed
      else:
        r.host = f.text("ip")
        r.port = uint16(f.number("port"))
      r.server = r.where(f.text("country"))
      r.status =
        if f.flag("has_password"): Password
        elif r.version != $gamba_net_version(): OtherVersion
        elif r.game != $gamba_net_game_name(): OtherGame
        else: Ok
      rooms.add r
  except CatchableError:
    rooms.setLen 0
    failed = true

proc lobby_boot() {.exportc, cdecl.} =
  enabled = lobby_available()
  gamba_net_log(if enabled: "the frontend has rooms: the lobby's menu is up"
    else: "the frontend has no rooms (its own Netplay menu is the way in)")
  screen = if enabled: Main else: Hidden
  cursor = 0
  if lobby_browser(): relay = 0
  setRooms(enabled)

## Blocked is chosen but cannot be pressed, Inert is not chosen and cannot
type Look = enum Idle, Chosen, Inert, Blocked

var tick = 0              ## frames of the menu, for the pulse of what is chosen

func rgb(r, g, b: int): uint32 = uint32(r or g shl 8 or b shl 16)

## the chosen one pulses as the resolution screen's does
proc pulse(): uint32 =
  let v = if tick <= 5: 255 elif tick <= 10: 225 else: 195
  rgb(v, v, v)

## the same pulse in red, for what is chosen and cannot be pressed
proc pulseRed(): uint32 =
  let v = if tick <= 5: 255 elif tick <= 10: 225 else: 195
  rgb(v, 60, 60)

proc look(chosen, allowed: bool): Look =
  if allowed: (if chosen: Chosen else: Idle) else: (if chosen: Blocked else: Inert)

proc begin() =
  lobby_begin()
  tick = (tick + 1) mod 16

## text at x, which it starts (0), is centered on (1) or ends at (2)
proc text(x, y, size: int, color: uint32, s: string, align = 1) =
  lobby_text(cint(x), cint(y), cint(size), color, cstring(s), cint(align))

proc framed(l, t, r, b: int, color: uint32) =
  lobby_box(cint(l), cint(t), cint(r), cint(b), color, false)

## a button centered on x, as wide as its label unless a width is given
proc button(x, y: int, label: string, look: Look, width = 0) =
  let half = if width > 0: width div 2 else: int(lobby_text_width(10, cstring(label))) div 2 + 14
  let color = case look
    of Chosen: pulse()
    of Idle: rgb(150, 150, 150)
    of Inert: rgb(70, 70, 70)
    of Blocked: pulseRed()
  framed(x - half, y - 5, x + half, y + 21, color)
  text(x, y, 10, color, label)

## the keys, at the bottom: up and down with the game's arrows, or left and right
proc hint(vertical: bool) =
  let words = if vertical: "- SELECIONA   Z - CONFIRMA" else: "< >  SELECIONA   Z - CONFIRMA"
  let width = int(lobby_text_width(7, cstring(words))) + (if vertical: 35 else: 0)
  let x = 200 - width div 2
  if vertical:
    lobby_arrows(cint(x), 268)
    text(x + 35, 270, 7, rgb(160, 160, 160), words, 0)
  else:
    text(x, 270, 7, rgb(160, 160, 160), words, 0)

proc go(to: Screen) =
  screen = to
  cursor = 0
  since = mp_now_ms()

proc say(text: string) =
  notice = text
  go Notice

proc refresh() =
  fetched = false
  failed = false
  rooms.setLen 0
  var json: cstring
  var size: csize_t
  discard lobby_list(true, json, size)

## the session is over: why, and the menu again
proc ended() =
  member = false
  lobby_leave()
  say(if sessionWhy() != "": sessionWhy().toUpperAscii else: "A PARTIDA TERMINOU")

## what a room says on the right: where it is played from and how many are in, or why not to join
## the room, with its main button chosen: START for the host, READY for the guest
proc enterLobby() =
  go Lobby
  cursor = if isHost(): 2 else: 1

proc roomNote(r: Room): string =
  case r.status
  of Ok: r.server & "  " & $r.players & "/2"
  of OtherGame: "OUTRO JOGO"
  of OtherVersion: "OUTRA VERS\xC3O"
  of Password: "COM SENHA"

proc menu(raw: uint16): bool =
  let pressed = raw and not before
  before = raw
  proc hit(bit: int): bool = (pressed shr bit and 1) == 1
  let confirm = hit(PadA) or hit(PadB)
  let back = hit(PadX) or hit(PadY) or hit(Select)
  let step = int(hit(Down)) - int(hit(Up))

  roomService()

  # the session and the menu: the room comes up when one is there, the menu again when the session ends
  case screen
  of Hidden:
    if inLobby() or hostWaiting(): enterLobby()
    elif member and sessionOff(): ended()
    else: return false
  of Creating, Joining:
    if inLobby() or hostWaiting():
      member = true
      enterLobby()
    elif screen == Joining and sessionOff() and sessionWhy() != "":
      lobby_leave()
      say(sessionWhy().toUpperAscii)
    elif sessionOff() and mp_now_ms() - since > Patience:
      lobby_leave()
      say(if screen == Creating: "N\xC3O FOI POSS\xCDVEL CRIAR A PARTIDA" else: "N\xC3O FOI POSS\xCDVEL ENTRAR NA PARTIDA")
  of Lobby:
    if inMatch():
      screen = Hidden
      return false
    elif sessionOff(): ended()
  else: discard

  case screen
  of Hidden: return false
  of Main:
    cursor = clamp(cursor + step, 0, 2)
    if confirm:
      case cursor
      of 0: screen = Hidden
      of 1:
        lobby_host(gamba_net_game_name(), true, cstring(Handles[relay]), cuint(max(2, gamba_net_players())))
        go Creating
      else: refresh(); go Rooms
    begin()
    for k, label in ["JOGO LOCAL", "CRIAR PARTIDA", "BUSCAR PARTIDA"]:
      button(200, 100 + 44 * k, label, if k == cursor: Chosen else: Idle, 200)
    hint(true)
  of Rooms:
    var json: cstring
    var size: csize_t
    let state = lobby_list(false, json, size)
    if not fetched and state == LobbyReady and json != nil:
      read(newString(0) & $json)
      fetched = true
    elif state == LobbyFailed:
      failed = true
    # 0 and 1 are the buttons VOLTAR and ATUALIZAR, the rooms come after
    cursor = clamp(cursor + step, 0, 1 + (if fetched: rooms.len else: 0))
    if cursor < 2: cursor = clamp(cursor + int(hit(Right)) - int(hit(Left)), 0, 1)
    if hit(Start): refresh()
    if back or (confirm and cursor == 0): go Main
    elif confirm and cursor == 1: refresh()
    elif confirm and rooms[cursor - 2].status == Ok:
      let r = rooms[cursor - 2]
      lobby_join(cstring(r.host), r.port, cstring(r.session))
      go Joining
    begin()
    button(110, 45, "VOLTAR", if cursor == 0: Chosen else: Idle, 130)
    button(290, 45, "ATUALIZAR", if cursor == 1: Chosen else: Idle, 130)
    let room = cursor - 2
    let first = max(0, min(room - Visible + 1, rooms.len - Visible))
    for k in first ..< min(rooms.len, first + Visible):
      let y = 100 + 38 * (k - first)
      let r = rooms[k]
      let color = if k == room: pulse() elif r.status == Ok: rgb(150, 150, 150) else: rgb(70, 70, 70)
      framed(40, y - 7, 360, y + 25, color)
      text(56, y + 2, 10, color, r.nick, 0)
      text(344, y + 2, 10, color, roomNote(r), 2)
    if failed: text(200, 140, 10, rgb(150, 150, 150), "N\xC3O FOI POSS\xCDVEL LER A LISTA")
    elif not fetched: text(200, 140, 10, rgb(150, 150, 150), "CARREGANDO...")
    elif rooms.len == 0: text(200, 140, 10, rgb(150, 150, 150), "NENHUMA PARTIDA")
    hint(true)
  of Joining, Creating:
    if back or confirm:
      lobby_leave()
      if screen == Joining: go Rooms else: go Main
    begin()
    text(200, 120, 10, rgb(255, 255, 255), if screen == Joining: "CONECTANDO..." else: "CRIANDO A PARTIDA...")
    button(200, 195, "VOLTAR", Chosen)
  of Lobby:
    let host = isHost()
    let guest = inLobby()
    let ready = guestIsReady()
    # the buttons: VOLTAR, the host's EXPULSAR and COME\xC7AR, or the guest's PRONTO
    let buttons = if host: 3 else: 2
    cursor = clamp(cursor + int(hit(Right)) - int(hit(Left)), 0, buttons - 1)
    if back or (confirm and cursor == 0):
      lobby_leave()
      member = false
      go Main
    elif confirm:
      if not host: markReady(not ready)
      elif cursor == 1 and guest: kickGuest()
      elif cursor == 2 and guest and ready: startMatch()
      else: lobby_denied()
    begin()
    for p in 0 .. 1:
      let x = 30 + 180 * p
      let here = p == 0 or guest
      let color = if not here: rgb(70, 70, 70) elif p == 0: rgb(100, 100, 255) else: rgb(255, 100, 100)
      framed(x, 60, x + 160, 150, if p == 1 and ready: rgb(120, 255, 120) else: color)
      text(x + 10, 66, 8, color, if p == 0: "1P" else: "2P", 0)
      if here:
        text(x + 80, 92, 12, rgb(255, 255, 255), if p == 0: hostName() else: guestName())
        let status = if p == 0: "HOST" elif ready: "PRONTO" else: "N\xC3O PRONTO"
        text(x + 80, 124, 9, if p == 1 and ready: rgb(120, 255, 120) else: rgb(150, 150, 150), status)
      else:
        text(x + 80, 100, 10, rgb(100, 100, 100), "AGUARDANDO...")
    if host:
      button(75, 195, "VOLTAR", if cursor == 0: Chosen else: Idle, 110)
      button(200, 195, "EXPULSAR", look(cursor == 1, guest), 110)
      button(325, 195, "COME\xC7AR", look(cursor == 2, guest and ready), 110)
    else:
      button(110, 195, "VOLTAR", if cursor == 0: Chosen else: Idle, 130)
      button(290, 195, if ready: "CANCELAR" else: "PRONTO", if cursor == 1: Chosen else: Idle, 130)
    hint(false)
  of Notice:
    if confirm or back or mp_now_ms() - since > 2500: go Main
    begin()
    text(200, 130, 10, rgb(255, 255, 255), notice)
  true

proc lobby_frame(pad: uint16): bool {.exportc, cdecl.} =
  if not enabled: return false
  menu(pad)

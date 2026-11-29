## The lobby's menus, when the frontend is one that has rooms (lobby.c): the
## first screen of the game, Local play, Create room and Rooms, drawn by the
## core over the game's screen, which does not run while one is up. Creating
## a room asks the frontend to host it (listed in the lobby or not, through a
## relay or, in the browser, straight); the list is the lobby's, of the
## rooms of this core; joining one asks the frontend to connect, and from
## there the session (session.nim) goes as it does under RetroArch's own
## Netplay menu. A session that ends brings the menu back.

import std/[json, strutils]
import session

type
  Screen = enum Hidden, Main, Create, Rooms, Joining, Waiting, Notice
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
  Names = ["OFF", "SAO PAULO", "NEW YORK", "MADRID", "SINGAPORE"]
  Visible = 7              ## rooms on the screen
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
proc lobby_draw(title, body: cstring, selected: cint, footer: cstring) {.importc, cdecl.}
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
  listed = true
  relay = 1                 ## in Handles: Sao Paulo, none in the browser
  rooms: seq[Room]
  fetched = false           ## the list asked for, not yet read
  failed = false
  hosting = false           ## a room of ours was asked for
  inRoom = false            ## the session has been up since the menu went away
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
  for (prefix, name) in [("southamerica-east1.", "SAO PAULO"), ("us-east1.", "NEW YORK"),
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

proc show(title: string, lines: seq[string], selected: int, footer: string) =
  lobby_draw(cstring(title), cstring(lines.join("\n")), cint(selected), cstring(footer))

proc go(to: Screen) =
  screen = to
  cursor = 0
  since = mp_now_ms()

proc say(text: string) =
  notice = text
  go Notice

proc roomLine(r: Room): string =
  let note =
    case r.status
    of Ok: ""
    of OtherGame: "  - jogo nao suportado (" & r.game & ")"
    of OtherVersion: "  - outra versao"
    of Password: "  - com senha"
  r.nick & "  " & r.server & "  " & $r.players & note

proc menu(raw: uint16): bool =
  let pressed = raw and not before
  before = raw
  proc hit(bit: int): bool = (pressed shr bit and 1) == 1
  let confirm = hit(PadA) or hit(PadB)
  let back = hit(PadX) or hit(PadY) or hit(Select)
  let step = int(hit(Down)) - int(hit(Up))

  # the session and the menu: it comes up again when a session ends, or a room is not made
  case screen
  of Hidden:
    if inSession(): inRoom = true
    elif hosting and hostWaiting():
      go Waiting
    elif inRoom and sessionOff():
      inRoom = false
      hosting = false
      go Main
    else:
      return false
  of Waiting, Joining:
    if inSession():
      inRoom = true
      screen = Hidden
      return false
    if sessionOff() and mp_now_ms() - since > Patience:
      hosting = false
      say(if screen == Waiting: "Nao foi possivel criar a sala" else: "Nao foi possivel entrar na sala")
  else: discard

  case screen
  of Hidden: return false
  of Main:
    cursor = clamp(cursor + step, 0, 2)
    if confirm:
      case cursor
      of 0: screen = Hidden
      of 1: go Create
      else:
        fetched = false
        failed = false
        rooms.setLen 0
        var json: cstring
        var size: csize_t
        discard lobby_list(true, json, size)
        go Rooms
    show("Street Chaves - Online", @["Jogo local", "Criar sala", "Lista de salas"], cursor,
      "Cima/Baixo escolhem   A confirma")
  of Create:
    let rows = if lobby_browser(): 2 else: 3
    cursor = clamp(cursor + step, 0, rows - 1)
    let row = if lobby_browser() and cursor == 1: 2 else: cursor   # no relay row in the browser
    let side = int(hit(Right)) - int(hit(Left))
    if row == 0 and (side != 0 or confirm): listed = not listed
    if row == 1 and side != 0: relay = (relay + side + Handles.len) mod Handles.len
    if row == 1 and confirm: relay = (relay + 1) mod Handles.len
    if row == 2 and confirm:
      hosting = true
      lobby_host(gamba_net_game_name(), listed, cstring(Handles[relay]), cuint(max(2, gamba_net_players())))
      go Waiting
    if back: go Main
    var lines = @["Sala publica: " & (if listed: "sim" else: "nao")]
    if not lobby_browser(): lines.add "Relay: " & Names[relay]
    lines.add "Criar sala"
    show("Criar sala", lines, cursor, "Esq/Dir mudam   A confirma   X volta")
  of Rooms:
    var json: cstring
    var size: csize_t
    let state = lobby_list(false, json, size)
    if not fetched and state == LobbyReady and json != nil:
      read(newString(0) & $json)
      fetched = true
    elif state == LobbyFailed:
      failed = true
    cursor = clamp(cursor + step, 0, max(0, rooms.len - 1))
    if hit(Start):
      fetched = false
      failed = false
      discard lobby_list(true, json, size)
    if back: go Main
    elif confirm and rooms.len > 0 and rooms[cursor].status == Ok:
      let r = rooms[cursor]
      lobby_join(cstring(r.host), r.port, cstring(r.session))
      go Joining
    var lines: seq[string]
    let first = max(0, min(cursor - Visible + 1, rooms.len - Visible))
    for k in first ..< min(rooms.len, first + Visible): lines.add roomLine(rooms[k])
    if failed: lines = @["Nao foi possivel ler a lista"]
    elif not fetched: lines = @["Carregando..."]
    elif rooms.len == 0: lines = @["Nenhuma sala"]
    show("Salas", lines, if rooms.len > 0 and fetched: cursor - first else: -1,
      "A entra   START atualiza   X volta")
  of Joining:
    if back:
      lobby_leave()
      go Rooms
    show("Entrando na sala", @["Conectando..."], -1, "X cancela")
  of Waiting:
    if back:
      lobby_leave()
      hosting = false
      go Main
    show("Sala criada", @["Aguardando o outro jogador..."], -1, "X cancela")
  of Notice:
    if confirm or back or mp_now_ms() - since > 2500: go Main
    show("Aviso", @[notice], -1, "")
  true

proc lobby_frame(pad: uint16): bool {.exportc, cdecl.} =
  if not enabled: return false
  menu(pad)

## Street Chaves (Cybergamba, 2004): its units and DXTimer1Timer's screens ported by hand from the
## exe, the fight lifted from it, and what the core calls (include/gamba/streetchaves.h).

import ../../platform/emu/pascal, ../../platform/delphix/delphix
import unit/[chavestexto, chavesvar, chavescentrox], event/[dxtimer1timer, formkeydown], assembly/lifted
export pascal, delphix, chavestexto, chavesvar, chavescentrox, dxtimer1timer, formkeydown, lifted

proc streetchaves_create() {.exportc, cdecl.} =
  mapear()
  FormCreate()
  criar()

proc streetchaves_nivel(nivel: cint) {.exportc, cdecl.} =
  niveljogo := Byte(clamp(nivel, 1, 8))

## the screen: 0 the resolution, 7 the fight, out of which the screens read
## only the first button
proc streetchaves_tela(): cint {.exportc, cdecl.} =
  cint(tela)

## the key that goes back where the game has one: F1 out of the settings,
## F2 out of the keys
proc streetchaves_back(): cint {.exportc, cdecl.} =
  case Integer(tela)
  of 2: 0x70
  of 3: 0x71
  else: 0

## a frame of the frontend: the keys pressed since the last, then OnTimer
## if DXTimer1 is on; its interval, the ms the frame lasts
proc streetchaves_frame(keys: ptr UncheckedArray[uint16], count: cint): cint {.exportc, cdecl.} =
  for i in 0 ..< count:
    let antes = tela
    FormKeyDown(Word(keys[i]))
    if tela != antes: desviar()
  if TimerEnabled: DXTimer1Timer()
  TimerInterval

## the keys of the frontend's pad that put a coin in and start: only on the
## screens where 1 or 2 enter (FormKeyDown) and for a player not in the game,
## the coin only when there is no credit
proc streetchaves_start(p: cint, keys: ptr UncheckedArray[uint16]): cint {.exportc, cdecl.} =
  let aberta = tela == 1 or (tela == 4 and at(Byte, 0x4b44e0) == 0) or
    (tela == 7 and at(Byte, 0x4b44e0) == 0) or (tela == 9 and tempo > 0 and quadros > 0)
  if jogador[p].jogando != 0 or not aberta: return 0
  if creditos == 0:
    keys[result] = uint16('5')
    inc result
  keys[result] = uint16(if p == 1: '1' else: '2')
  inc result

proc state_saving(s: pointer): bool {.importc, cdecl.}

## a string of the state: its length, then its characters
proc state(s: pointer, v: var string) =
  var n = uint32(v.len)
  state(s, n)
  if n > 1024: n = 0
  if not state_saving(s): v = newString(int(n))
  if n > 0: stateRaw(s, addr v[0], int(n))

## what the game keeps in Nim: the fighters and the stage it loaded, which are
## loaded again if this session has others (the sprites come from their files, so
## the state need not hold them), and the language its texts are read in
proc streetchaves_state(s: pointer) {.exportc, cdecl.} =
  var lutadores = lutadorCarregado
  var cenario = cenarioCarregado
  for p in 1 .. 2:
    state(s, lutadores[p].nome)
    state(s, lutadores[p].personagem)
  state(s, cenario)
  if not state_saving(s):
    for p in 1 .. 2:
      if lutadores[p].nome != "" and lutadores[p] != lutadorCarregado[p]:
        carregarlutador(lutadores[p].nome, lutadores[p].personagem, Byte(p))
    if cenario != "" and cenario != cenarioCarregado:
      carregarcenario(cenario)
  state(s, idiomaCarregado)

var luta: bool    ## the fight of the netgame has begun

## the fight of the netgame is over: its screen is left, for the ladder's next, the ending or the continue
proc streetchaves_netover(): bool {.exportc, cdecl.} =
  if tela == 7: luta = true
  luta and tela != 7

## a netgame: the game at the fighter selection with both people in, their coins put in
proc streetchaves_netgame() {.exportc, cdecl.} =
  luta = false
  jogador[1].jogando := 0
  jogador[2].jogando := 0
  tela := 1
  creditos := 2
  contador := 0
  at(Byte, 0x4b44e0) := 0        ## a second player may come in at the selection (FormCreate leaves it shut)
  FormKeyDown(Word(ord('1')))
  FormKeyDown(Word(ord('2')))


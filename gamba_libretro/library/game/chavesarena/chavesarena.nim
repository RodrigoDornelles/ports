## Chaves Arena (Cybergamba, 2006): every unit of the game lifted from the
## exe (assembly/dump.tar.xz, scripts/lift.nim), run on the form vcl.c lays
## out (form.c), drawing with the OpenGL of platform/opengl; its units'
## variables in the BSS they had, the code and DATA as the exe has them
## (it reads tables between its functions).

import ../../platform/emu/x86
import x86ca

const
  name* = "Chaves Arena"
  form = 0x50000000'u32
  form1 = 0x7a5d58'u32  ## the program's Form1
  dificuldade = 0x4c0bfe'u32  ## its DIFICULDADE, 1 (muito facil) to 5
  top = 0x10f000'u32    ## the stack the events start on
  key = 0x10f800'u32    ## FormKeyDown's Key

var
  bss: array[0x7a6000 - 0x4bf000, byte]
  interval: cint = 25
  clock: uint32

proc chavesarena_vcl() {.importc, cdecl.}
proc randomize_seed(): uint32 {.importc, cdecl.}
proc x86_clock(ms: uint32) {.importc, cdecl.}

## an event of the form as Delphi called it: Self in eax, then edx and
## ecx, the stack's arguments pushed in order, a return address
proc evento(fn: proc () {.cdecl.}, d, c: uint32, pilha: varargs[uint32]) =
  ebp[] = top
  esp[] = top
  for v in pilha: push(v)
  push(0)
  eax[] = form
  edx[] = d
  ecx[] = c
  discard call(fn)

proc chavesarena_create() {.exportc, cdecl.} =
  map(0x4bf000, addr bss, bss.len)
  zeroMem(addr bss, bss.len)
  copySections()
  interval = 25
  clock = randomize_seed() mod 86400000'u32
  chavesarena_vcl()
  x86ca_lifted()
  wr32(form1, form)
  x86_heap_reset()
  x86_clock(clock)
  evento(FormCreate, form, 0)

## a frame of the frontend: the keys pressed since the last to FormKeyDown,
## then OnTimer (Interval 0: every frame), from the time the frame starts
proc chavesarena_frame(keys: ptr UncheckedArray[uint16], count: cint): cint {.exportc, cdecl.} =
  x86_heap_reset()
  clock += uint32(interval)
  x86_clock(clock)
  for i in 0 ..< count:
    wr32(key, uint32(keys[i]))
    evento(FormKeyDown, form, key, 0)
  evento(DXTimer1Timer, 0, 0)
  interval

proc chavesarena_level(level: cint) {.exportc, cdecl.} =
  wr8(dificuldade, uint32(clamp(level, 1, 5)))

## what the game keeps in Nim: the frame's interval and the clock its time is read from
proc chavesarena_state(s: pointer) {.exportc, cdecl.} =
  state(s, interval)
  state(s, clock)

const
  tela = 0x4c0c30'u32      ## the name of the screen it is on, a string: DEBUG-PERSONAGEM, DEBUG-CENARIO, ..., BATALHA

var luta: bool    ## the fight of the netgame has begun


## the match of the netgame is over: its fight left (the pause menu's way out)
proc chavesarena_netover(): bool {.exportc, cdecl.} =
  let agora = str(rd32(tela))
  if agora == "BATALHA": luta = true
  luta and agora != "BATALHA"

proc tecla(k: char) =
  wr32(key, uint32(ord(k)))
  evento(FormKeyDown, form, key, 0)

## a netgame: the selections of its debug screens made with their keys, the fighters
## (1 Chaves, 2 Seu Madruga) of player 1 and then 2, the stage (1 the village, 2 Seu
## Madruga's house, the host's place 0 being any), both people, the difficulty and the size
proc chavesarena_netgame(picks: ptr UncheckedArray[uint8], place: cuint) {.exportc, cdecl.} =
  luta = false
  x86_heap_reset()
  tecla(char(ord('1') + int(picks[0])))
  tecla(char(ord('1') + int(picks[1])))
  tecla(if place == 0: char(ord('1') + int(randomize_seed() and 1)) else: char(ord('0') + int(place)))
  tecla('2')
  tecla('3')
  tecla('1')

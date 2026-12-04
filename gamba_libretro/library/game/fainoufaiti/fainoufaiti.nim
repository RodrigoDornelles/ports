## Fainou Faiti (Cybergamba, 2003): every method of its TForm1 lifted from
## the exe (assembly/dump.tar.xz, scripts/lift.nim), run on the form vcl.c
## lays out (form.c), its unit's variables in the BSS they had.

import ../../platform/emu/x86
import x86ff

const
  name* = "Fainou Faiti"
  form = 0x50000000'u32
  form1 = 0x46d484'u32      ## the unit's Form1
  credits = 0x46fcc4'u32    ## the coins put in
  top = 0x10f000'u32        ## the stack the events start on
  key = 0x10f800'u32        ## FormKeyDown's Key

var bss: array[0x5000, byte]

proc fainoufaiti_vcl() {.importc, cdecl.}
proc vcl_timer(interval: var cint): bool {.importc, cdecl.}

## DXTimer1.Interval, as the code sets it (0x33 ms in FormCreate)
var interval: cint = 51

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

proc tecla(k: uint32) =
  wr32(key, k)
  evento(FormKeyDown, form, key, 0)

proc fainoufaiti_create() {.exportc, cdecl.} =
  map(0x46b000, addr bss, bss.len)
  zeroMem(addr bss, bss.len)
  copySections()
  interval = 51
  fainoufaiti_vcl()
  x86ff_lifted()
  wr32(form1, form)
  x86_heap_reset()
  evento(FormCreate, form, 0)

## a frame of the frontend: the keys pressed since the last to FormKeyDown
## (a start with no coin in puts one in first unless arcade), then OnTimer
## if DXTimer1 runs; its interval, the ms the frame lasts
proc fainoufaiti_frame(keys: ptr UncheckedArray[uint16], count: cint, arcade: bool): cint {.exportc, cdecl.} =
  x86_heap_reset()
  for i in 0 ..< count:
    if not arcade and keys[i] in 0x31'u16 .. 0x33'u16 and rd8(credits) == 0: tecla(0x35)
    tecla(uint32(keys[i]))
  if vcl_timer(interval): evento(DXTimer1Timer, 0, 0)
  interval

## what the game keeps in Nim: the frame's interval
proc fainoufaiti_state(s: pointer) {.exportc, cdecl.} =
  state(s, interval)

const fase = 0x46d498'u32    ## the screen: 1 the opening, 2 the selection, 3 the fight, 4 to 6 between its stages and its end

var luta: bool    ## the fight of the netgame has begun

## the match of the netgame is over: its fight over and the opening again
proc fainoufaiti_netover(): bool {.exportc, cdecl.} =
  if rd8(fase) == 3: luta = true
  luta and rd8(fase) == 1

## a netgame: a coin for each who plays and their starts, at the opening, which takes them to the selection
proc fainoufaiti_netgame(players: cuint) {.exportc, cdecl.} =
  luta = false
  x86_heap_reset()
  for p in 0 .. 2:
    if (players shr p and 1) == 1: tecla(0x35)
  for p in 0 .. 2:
    if (players shr p and 1) == 1: tecla(uint32(0x31 + p))

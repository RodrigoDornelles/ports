## Madruga World (Cybergamba, 2003): every method of its TForm1 lifted from
## the exe (assembly/dump.tar.xz, scripts/lift.nim), run on the form vcl.c
## lays out (form.c), its unit's variables in the BSS they had.

import ../../platform/emu/x86
import x86mw

const
  name* = "Madruga World"
  form = 0x50000000'u32
  form1 = 0x46e488'u32  ## the unit's Form1
  top = 0x10f000'u32    ## the stack the events start on
  key = 0x10f800'u32    ## FormKeyDown's Key

var bss: array[0xe000, byte]

proc madrugaworld_vcl() {.importc, cdecl.}
proc vcl_timer(interval: var cint): bool {.importc, cdecl.}
proc media_advance(ms: uint32) {.importc, cdecl.}

## DXTimer1.Interval, as the DFM has it until the code sets one
var interval: cint = 80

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

proc madrugaworld_create() {.exportc, cdecl.} =
  map(0x46c000, addr bss, bss.len)
  zeroMem(addr bss, bss.len)
  interval = 80
  madrugaworld_vcl()
  x86mw_lifted()
  wr32(form1, form)
  x86_heap_reset()
  evento(FormCreate, form, 0)

## a frame of the frontend: the keys pressed since the last to FormKeyDown,
## then OnTimer if DXTimer1 runs; its interval, the ms the frame lasts
proc madrugaworld_frame(keys: ptr UncheckedArray[uint16], count: cint): cint {.exportc, cdecl.} =
  x86_heap_reset()
  for i in 0 ..< count:
    wr32(key, uint32(keys[i]))
    evento(FormKeyDown, form, key, 0)
  if vcl_timer(interval): evento(DXTimer1Timer, 0, 0)
  media_advance(uint32(interval))
  interval

## what the game keeps in Nim: the frame's interval
proc madrugaworld_state(s: pointer) {.exportc, cdecl.} =
  state(s, interval)

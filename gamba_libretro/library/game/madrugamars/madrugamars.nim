## Madruga from Mars (Cybergamba, 2003): every method of its TForm1 lifted
## from the exe (assembly/dump.tar.xz, scripts/lift.nim), run on the form
## vcl.c lays out (form.c), its unit's variables in the BSS they had.

import ../../platform/emu/x86
import x86mm

const
  name* = "Madruga from Mars"
  form = 0x50000000'u32
  form1 = 0x466484'u32  ## the unit's Form1
  top = 0x10f000'u32    ## the stack the events start on

var bss: array[0x8000, byte]

proc madrugamars_vcl() {.importc, cdecl.}
proc vcl_timer(interval: var cint): bool {.importc, cdecl.}

## DXTimer1.Interval is 1 in the DFM: OnTimer ran on every idle of the message loop, as fast as the machine
## drew the frame, so the pace is ours to pick: 40 Hz, about what 800x600 of GDI drawing gave in 2003
var interval: cint = 25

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

proc madrugamars_create() {.exportc, cdecl.} =
  map(0x464000, addr bss, bss.len)
  zeroMem(addr bss, bss.len)
  copySections()
  interval = 25
  madrugamars_vcl()
  x86mm_lifted()
  wr32(form1, form)
  x86_heap_reset()
  evento(FormCreate, form, 0)

## a frame of the frontend: OnTimer if DXTimer1 runs (the only key of FormKeyDown is Escape);
## its interval, the ms the frame lasts
proc madrugamars_frame(): cint {.exportc, cdecl.} =
  x86_heap_reset()
  if vcl_timer(interval): evento(DXTimer1Timer, 0, 0)
  interval

## what the game keeps in Nim: the frame's interval
proc madrugamars_state(s: pointer) {.exportc, cdecl.} =
  state(s, interval)

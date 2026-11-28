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
  sections: array[2, seq[byte]]
  interval: cint = 25
  clock: uint32
map(0x4bf000, addr bss, bss.len)

proc chavesarena_vcl() {.importc, cdecl.}
proc gamba_exe(size: var csize_t): ptr UncheckedArray[byte] {.importc, cdecl.}
proc clock_day_ms(): uint32 {.importc, cdecl.}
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

## CODE and DATA as the exe has them, as large as they are in memory
proc copySections() =
  var size: csize_t
  let exe = gamba_exe(size)
  proc u32(o: int): uint32 = cast[ptr uint32](addr exe[o])[]
  let nt = int(u32(0x3c))
  let first = nt + 24 + int(cast[ptr uint16](addr exe[nt + 20])[])
  for s in 0 .. 1:
    let h = first + 40 * s
    let vsize = int(u32(h + 8))
    let raw = int(u32(h + 20))
    let len = min(int(u32(h + 16)), vsize)
    sections[s] = newSeq[byte]((vsize + 0xfff) and not 0xfff)
    if raw + len <= int(size): copyMem(addr sections[s][0], addr exe[raw], len)
    map(0x400000'u32 + u32(h + 12), addr sections[s][0], sections[s].len)

proc chavesarena_create() {.exportc, cdecl.} =
  zeroMem(addr bss, bss.len)
  copySections()
  interval = 25
  clock = clock_day_ms()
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

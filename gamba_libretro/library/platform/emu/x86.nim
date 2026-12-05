## The Nim side of include/gamba/x86.h, the machine the lifted code runs on:
## its registers, its stack and its memory map.

import state
export state

type X86 {.importc: "x86_t", header: "gamba/x86.h".} = object
  r: array[8, uint32]

var x86 {.importc: "x86", header: "gamba/x86.h".}: X86

type Reg* = enum
  eax, ecx, edx, ebx, esp, ebp, esi, edi

proc `[]`*(r: Reg): uint32 = x86.r[ord(r)]
proc `[]=`*(r: Reg, v: uint32) = x86.r[ord(r)] = v

proc push*(v: uint32) {.importc: "push32", header: "gamba/x86.h".}
proc pop*(): uint32 {.importc: "pop32", header: "gamba/x86.h".}
proc x86_map(base: uint32, mem: pointer, size: uint32) {.importc, header: "gamba/x86.h".}
proc x86_map_rom(base: uint32, mem: pointer, size: uint32) {.importc, header: "gamba/x86.h".}

## the bytes of the code's address base..base+size are mem's
proc map*(base: uint32, mem: pointer, size: int) = x86_map(base, mem, uint32(size))

var sections: array[2, seq[byte]]

proc gamba_exe(size: var csize_t): ptr UncheckedArray[byte] {.importc, cdecl.}

## CODE and DATA as the exe has them, as large as they are in memory (the
## code reads tables Delphi left between its functions)
proc copySections*() =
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
    if s == 0:
      x86_map_rom(0x400000'u32 + u32(h + 12), addr sections[s][0], uint32(sections[s].len))
    else:
      map(0x400000'u32 + u32(h + 12), addr sections[s][0], sections[s].len)

proc rd32*(a: uint32): uint32 {.importc, header: "gamba/x86.h".}
proc wr32*(a, v: uint32) {.importc, header: "gamba/x86.h".}
proc rd8*(a: uint32): uint32 {.importc, header: "gamba/x86.h".}
proc wr8*(a, v: uint32) {.importc, header: "gamba/x86.h".}
proc x86_heap_reset*() {.importc, header: "gamba/x86.h".}
proc x86_string(at: uint32, len: var uint32): cstring {.importc, header: "gamba/x86.h".}
proc x86_call(fn: proc () {.cdecl.}): bool {.importc, header: "gamba/x86.h".}
proc x86_hook(target: uint32, fn: proc () {.cdecl.}) {.importc, header: "gamba/x86.h".}
proc vcl_input*() {.importc, header: "gamba/x86.h".}
proc vcl_language*(language: cint) {.importc, header: "gamba/x86.h".}

## the AnsiString at at, whether the lifted code made it or the exe has it
proc str*(at: uint32): string =
  var n: uint32
  let p = x86_string(at, n)
  result = newString(n)
  if n > 0: copyMem(addr result[0], p, n)

## the i-th argument on the stack, the callee being Nim's
proc arg*(i: int): uint32 = rd32(esp[] + uint32(4 * i))
proc drop*(bytes: int) = esp[] = esp[] + uint32(bytes)

## a call of the lifted code to target goes to fn instead
proc hook*(target: uint32, fn: proc () {.cdecl.}) = x86_hook(target, fn)

## runs the lifted fn; false if it failed, said in the log and on screen
proc call*(fn: proc () {.cdecl.}): bool = x86_call(fn)

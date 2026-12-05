## The screens, lifted from the exe (game/streetchaves/assembly/dump.tar.xz, scripts/lift.nim): the
## screens of DXTimer1Timer (tela 0 to 12) and the methods they call, run on the form vcl.c lays
## out, with the methods already ported taking their calls back.

import ../../../platform/emu/[pascal, x86], ../../../platform/delphix/delphix
import ../unit/[chavesvar, chavestexto, chavescentrox], x86sc

proc int32(v: uint32): Integer = Integer(cast[int32](v))

proc hookBarra() {.cdecl.} =
  barra(int32(edx[]), int32(ecx[]), int32(arg(2)), int32(arg(1)), TColor(arg(0)))
  drop(12)

proc hookRetangulo() {.cdecl.} =
  retangulo(int32(edx[]), int32(ecx[]), int32(arg(2)), int32(arg(1)), TColor(arg(0)))
  drop(12)

proc hookBarraredonda() {.cdecl.} =
  barraredonda(int32(edx[]), int32(ecx[]), int32(arg(4)), int32(arg(3)), int32(arg(2)),
    TColor(arg(1)), TColor(arg(0)))
  drop(20)

proc mp_active(): bool {.importc, cdecl.}
proc mp_name(slot: cint): cstring {.importc, cdecl.}

proc nome(texto: string, tamanho, cor: uint32): string =
  let p = if cor == 0xff7878'u32: 0 elif cor == 0x6e6effu32: 1 else: return texto
  if tamanho != 12 or tela != 7 or not mp_active() or $mp_name(cint(p)) == "": return texto
  $mp_name(cint(p))

## the settings' Mostrar Creditos, which the core's option gives and nobody sets: all of it grey,
## the value it has a lighter one (the original paints it blue)
proc creditos(x: int32, cor: uint32): uint32 =
  if cor == 0xff8282'u32 and x > 100: uint32(RGB(170, 170, 170)) else: uint32(RGB(100, 100, 100))

proc hookTexto() {.cdecl.} =
  let cor = if tela == 2 and int32(ecx[]) == 225: creditos(int32(edx[]), arg(0)) else: arg(0)
  texto(int32(edx[]), int32(ecx[]), nome(str(arg(3)), arg(1), cor), char(arg(2) and 0xff), int32(arg(1)), TColor(cor))
  drop(16)

proc hookZerardados() {.cdecl.} =
  zerardados(Byte(edx[] and 0xff))

proc hookCarregarlutador() {.cdecl.} =
  carregarlutador(str(edx[]), Byte(ecx[] and 0xff), Byte(arg(0) and 0xff))
  drop(4)

proc hookCarregarcenario() {.cdecl.} =
  carregarcenario(str(edx[]))

proc hookCarregarmusica() {.cdecl.} =
  carregarmusica(Byte(edx[] and 0xff))

proc hookCriaadversario() {.cdecl.} =
  criaadversario(Byte(edx[] and 0xff), Byte(ecx[] and 0xff))

proc hookCriarecorde() {.cdecl.} =
  criarecorde(Byte(edx[] and 0xff), str(ecx[]), Byte(arg(1) and 0xff), Integer(cast[int32](arg(0))))
  drop(8)

proc hookOrdenarecordista() {.cdecl.} =
  ordenarecordista()

## ChavesTexto's procedure: the language the memos are filled in, which the
## lifted code reads them in too
proc hookCarregarTexto() {.cdecl.} =
  CarregarTexto(Byte(eax[] and 0xff))
  vcl_language(cint(eax[] and 0xff))
  drop(20)

const
  form = 0x50000000'u32
  frame = 0x10f000'u32  ## DXTimer1Timer's ebp; its locals down to ebp-520h

proc streetchaves_vcl() {.importc, cdecl.}

proc criar*() =
  copySections()
  streetchaves_vcl()
  hook(0x48e444, hookBarra)
  hook(0x48e4c0, hookRetangulo)
  hook(0x48e570, hookBarraredonda)
  hook(0x48e720, hookTexto)
  hook(0x49a218, hookZerardados)
  hook(0x48ea84, hookCarregarlutador)
  hook(0x4908a8, hookCarregarcenario)
  hook(0x491820, hookCarregarmusica)
  hook(0x499ea4, hookCriaadversario)
  hook(0x4914bc, hookCriarecorde)
  hook(0x491550, hookOrdenarecordista)
  hook(0x4625a8, hookCarregarTexto)
  x86sc_lifted()

## a path of the lifted code not done yet: back to the opening, records and
## settings kept
proc falhou() =
  tela := 1
  piscar := 0
  contador := 0
  cameray := 0
  jogador[1].jogando := 0
  jogador[2].jogando := 0

## the frame's start for the lifted code: the strings of the last gone, the
## language and input of this one, DXTimer1Timer's locals zeroed as its
## prologue left them
proc quadro*() =
  x86_heap_reset()
  vcl_language(cint(linguagem))
  vcl_input()
  ebp[] = frame
  esp[] = frame - 0x520
  esi[] = form
  for a in countup(esp[], frame - 4, 4): wr32(a, 0)

## the screen n of DXTimer1Timer, if tela is n: it sets tela for the next
## one, which may run in the same frame
proc levantada*(n: int) =
  const telas = [x86sc.tela0, x86sc.tela1, x86sc.tela2, x86sc.tela3, x86sc.tela4, x86sc.tela5, x86sc.tela6,
    x86sc.tela7, x86sc.tela8, x86sc.tela9, x86sc.tela10, x86sc.tela11, x86sc.tela12]
  esp[] = frame - 0x520
  esi[] = form
  if not call(telas[n]): falhou()

## a lifted routine called from Nim as DXTimer1Timer called it: eax, edx and
## ecx, then the stack's arguments pushed in order, then a return address
proc chamar(fn: proc () {.cdecl.}, a, d, c: uint32, pilha: varargs[uint32]) =
  esp[] = frame - 0x520
  for v in pilha: push(v)
  push(0)
  eax[] = a
  edx[] = d
  ecx[] = c
  esi[] = form
  if not call(fn): falhou()

proc alto(v: Real): uint32 = uint32(cast[uint64](float64(v)) shr 32)
proc baixo(v: Real): uint32 = uint32(cast[uint64](float64(v)) and 0xffffffff'u64)

## TForm1.desenhalutador(p, x, y, estado, quadro): the fighter p at x on the
## floor y, in the state (6Bh) and frame (74h) given
proc desenhalutador*(p, x, y, estado, quadro: int) =
  chamar(x86sc.desenhalutador, form, uint32(p), uint32(x) and 0xffff,
    uint32(y), uint32(estado), uint32(quadro))

proc desenhaefeitos*() =
  chamar(x86sc.desenhaefeitos, form, 0, 0)

## ChavesGolpes' effect of the type at x, y (476A04h)
proc criaefeito*(tipo: int, x, y: Real) =
  chamar(x86sc.f476a04, uint32(tipo), 0, 0, alto(x), baixo(x), alto(y), baixo(y))

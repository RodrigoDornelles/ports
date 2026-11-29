## DXTimer1Timer, the game's frame: each screen is an if on tela, one after
## the other, lifted from the exe (assembly/lifted.nim), so a screen that hands
## over to the next lets it run in the same frame; then what is drawn over every
## screen, and the input of the frame kept for the next. The settings (tela 2
## and 3) are not done yet.
##
## Screens of ours go among them (novatela): each has a number from 13 on, what
## tela holds while it runs, and the original screen it goes in front of.

import ../../../platform/emu/pascal, ../../../platform/delphix/delphix
import ../unit/[chavesvar, chavestexto, chavescentrox], ../assembly/lifted

proc linha(i: Integer): string = $Lines(MemoTexto, i)

proc naoportada() =
  barra(0, 0, 400, 300, RGB(0, 0, 0))
  texto(200, 140, "tela " & $tela & " ainda nao portada", 'c', 10, RGB(255, 255, 255))

## over every screen but the settings
proc sobreposicao() =
  if tela == 2 or tela == 3: return
  if mostravelocidade > 0:
    texto(200, 260, lit(0x4af4c8), 'c', 8, RGB(255, 255, 255))
    let k = 238 - Integer(Round(velocidade / 1.05))
    barra(160, 278, 240, 280, RGB(255, 255, 255))
    barra(k, 275, k + 2, 283, RGB(255, 50, 50))
    dec mostravelocidade
  if mostrarnivel == 1:
    texto(200, 285, linha(18) & IntToStr(niveljogo), 'c', 10, RGB(255, 255, 255))
  if mostrarcreditos == 1:
    texto(300, 285, linha(19), '-', 10, RGB(255, 255, 255))
    texto(395, 285, IntToStr(creditos), 'e', 10, RGB(255, 255, 255))
  if desafiante > 0 and tela == 7:
    barraredonda(80, 100, 320, 170, 10, RGB(255, 255, 255), RGB(0, 0, 0))
    texto(200, 100, linha(10), 'c', 15, RGB(250, 140, 140))
    texto(200, 120, linha(11), 'c', 15, RGB(250, 140, 140))
    texto(200, 140, linha(12), 'c', 15, RGB(250, 140, 140))
    at(Byte, 0x4b44e0) := 1
    dec desafiante
    if desafiante == 0:
      tela := 4
      fase := 1
      tempo := 20
      quadros := 25

## a punch or kick pressed now adds 6 to its repeat count, which falls by
## one a frame out of a blow and stays up to 15
proc repeticoes() =
  for (p, d) in [(1, Keyboard), (2, Joystick)]:
    let s = d.States
    let j = jogador[p]
    if (isButton1 in s and j.antes(isButton1) == 0) or (isButton3 in s and j.antes(isButton3) == 0):
      j.repetesoco := j.repetesoco + 6
    if (isButton2 in s and j.antes(isButton2) == 0) or (isButton4 in s and j.antes(isButton4) == 0):
      j.repetechute := j.repetechute + 6
  for p in 1 .. 2:
    let j = jogador[p]
    if j.repetesoco > 0 and at(Byte, 0x4b57f8) == 0 and at(Byte, 0x4b57f9) == 0: dec j.repetesoco
    if j.repetechute > 0 and at(Byte, 0x4b57f8) == 0 and at(Byte, 0x4b57f9) == 0: dec j.repetechute
    if j.repetesoco > 15: j.repetesoco := 15
    if j.repetechute > 15: j.repetechute := 15

proc lembrar() =
  for (p, d) in [(1, Keyboard), (2, Joystick)]:
    let s = d.States
    for k in [isUp, isDown, isLeft, isRight, isButton1, isButton2, isButton3, isButton4]:
      jogador[p].antes(k) := (if k in s: 1 else: 0)

type Nova = object
  numero, antes: Byte
  corre: proc ()

var
  novas: seq[Nova]
  atual: Nova

## A screen of ours, `corre` running a frame at a time while tela is numero (13 to
## 255). It goes in front of the screen `antes`: when an original screen hands
## over to that one, this runs first, and hands over to it with seguinte().
## Its drawing and input are the original's (barra, texto, lifted.chamar...).
proc novatela*(numero, antes: int, corre: proc ()) =
  novas.add Nova(numero: Byte(numero), antes: Byte(antes), corre: corre)

proc seguinte*() =
  tela := atual.antes

## an original screen (or a key) that handed over to one with a screen of ours
## in front of it hands over to ours
proc desviar*() =
  for t in novas:
    if tela == t.antes:
      tela := t.numero
      return

proc DXTimer1Timer*() =
  if mentecapto == 1:
    at(SmallInt, 0x4b44d2) := -90
    at(SmallInt, 0x4b44d4) := 40
  TimerInterval = velocidade
  quadro()
  for n in 0 .. 12:
    if tela == n:
      let antes = tela
      if n in [2, 3]: naoportada() else: lifted.levantada(n)
      if tela != antes: desviar()
  for t in novas:
    if tela == t.numero:
      atual = t
      t.corre()
  sobreposicao()
  if pausa == 1: TimerEnabled = false
  repeticoes()
  lembrar()

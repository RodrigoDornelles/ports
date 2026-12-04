# CyberGamba core for Libretro

> The Delphi games of Cybergamba brought back as one libretro core: their logic redone as the originals wrote it, on the files of the game you already have. Street Chaves (2004), Madruga World (2003), Madruga Goes Home (2004), Highway Crossing Madruga (2004), Madruga from Mars (2003), Codename Madruga (2004), Fainou Faiti (2003) and Chaves Arena (2006) play; Madruga World without its MIDI music yet, Chaves Arena only with a frontend that gives OpenGL ES 2.0.

Load the game's exe (`Chaves.exe`, `Madrugaworld.exe`, `MadrugaHome.exe`, `HighwayMadruga.exe`, `MadrugaMars.exe`, `CodenameMadruga.exe`, `FAINOUF.exe`, `ChavesArena.exe`) from its folder, or a `.zip` or `.rar` (RAR 1.5 to 5, through [dmc_unrar](https://github.com/DrMcCoy/dmc_unrar), GPL-2.0-or-later) holding that folder. The core reads the pictures and waves of the folders and of the exe itself; nothing of the game is in this repository.

## Layout

- `library/platform/core/`: libretro, which knows a game only by its descriptor (`include/gamba/game.h`: the unit that detects it, its display, options, pads and frames), the games' list (`games.c`), the game's files (folder, zip or rar, names without case), the exe's resources and form, BMP and WAV.
- `library/game/<game>/game.c`: a game's descriptor, its unit, controls and options; `form.c` what its form's fields are.
- Input: every game's players are RetroPads (`GAMBA_PADS`, 3), never a keyboard: each game's `form.c` says where a player's pad is in DXInput (`players`: the keyboard or the joystick device and how many states, the players of a device one after another; none given, the first on the keyboard and the second on the joystick), `gamba_states` turns a pad into the states (isUp, isDown, isLeft, isRight, then B A X Y L R L2 START) and `dx_input_player` puts them there; the keys of FormKeyDown (coin, start, pause, menus) are a table of buttons (`gamba_key_t`, `gamba_keys`) in the game's `game.c`; the core names every pad's buttons as the keys of the originals' keyboard (B Z, A X, X C, Y V, L A, R S, L2 D) for all games.
- `library/multiplayer/`: machines playing one game over the frontend's netpacket interface (`netpacket.c`, which only carries packets; `session.nim`, the rules): the host (client id 0) and up to as many clients as the game takes (3 for Fainou Faiti, 2 for Street Chaves; a client talks to the host only, which gives the pads on). Lockstep, a pad sampled 3 frames before it runs; the host puts the game where the players are in (the fighter selection), with its levels and coins, and gives its whole state (so the seed too) in chunks of 60 KB; all run from there on the same frames and pads, each client every 60 frames saying a hash of the memory the game writes, and the host gives its state again to all if one differs (a resync, shown as "Resincronizando..."). What the frontend does is only connect them: with the interface set it stops keeping the pads together and disables pausing, rewinding and loading states while they play. A game says how many may play and how it starts one (`players` and `netgame(players, picks, place)` of its descriptor, the players a bit each; `netover` says when the match is over; `picks` and `places` are what the room lets each player pick and the host choose, as labels): Street Chaves, Fainou Faiti and Chaves Arena, where each picks Chaves or Seu Madruga and the host the stage (any, the village or Seu Madruga's house) and the match is put together with the keys of the game's own debug screens (`chavesarena_netgame`).
- `library/platform/delphix/`: what the game got from DelphiX and Windows: 16-bit surfaces, GDI canvas and text, DirectSound mixing.
- `library/platform/opengl/`: what the games got from opengl32.dll and glu32.dll: OpenGL 1.1's fixed pipeline, immediate mode and display lists (`opengl32.c`) drawn through the frontend's OpenGL ES 2 context (`context.c`) with the game's shaders (`library/game/<game>/shaders/`), GDI's text over it, and GLTexture's LoadTexture (`texture.c`, the exe's JPEG and TGA resources).
- `library/platform/emu/`: what runs Delphi's code: `pascal.nim` gives its integer and RTL semantics to the Nim ports, `x86.c` and `vcl.c` its RTL, VCL and DelphiX to the lifted x86 (`include/gamba/x86.h`), `math.c` its Sin and Cos (FreeBSD's, on + - * only, so the same bits on every architecture).
- `library/game/streetchaves/`: its texts read from the code that filled its memos (`texts.c`), its settings (`config.c`), and the original in Nim: `unit/` the Delphi units (ChavesVar, ChavesTexto, ChavesCentroX, whose loaders the lifted code calls), `event/` TForm1's handlers (DXTimer1Timer's frame, FormKeyDown); `library/gamba.nim` builds every game into one static library linked into the core.

The screens (tela 0 to 12 of DXTimer1Timer, each a fragment the dump cuts at its `if tela = n`), the fight (tela 7, the methods it calls and ChavesGolpes' tables of moves, thousands of plain ifs) are not ported by hand: `library/game/streetchaves/assembly/dump.tar.xz` holds its x86 as `scripts/dump.nim` took it from the exe, one `.s` a function, and the build unpacks it and turns it into C with `scripts/lift.nim` (`x86sc_<function>.c`), over the machine of `include/gamba/x86.h` whose memory is ChavesVar's bytes. Its calls out go to Delphi's RTL (`library/platform/emu/x86.c`), to the VCL and DelphiX over a form laid out as objects (`library/platform/emu/vcl.c`), or back to the methods ported in Nim (`library/game/streetchaves/assembly/lifted.nim`). Those routines are named in `include/gamba/x86.h` (`RTL_Random`, `VCL_ItemDraw`...) and each game's `assembly/symbols` says where they are in its exe, a line each (`402a1c RTL_Random`), so the lifted C reads `x86_rtl(RTL_Random)`; a call left as an address is to a routine not done yet. To dump again:

```
dump Chaves.exe library/game/streetchaves/assembly/dump.tar.xz 473728-48dd98 48edfc-4905a8=desenhaefeitos 4905a8-4908a8=seta \
  490bb8-4914bc=desenhalutador 491b5c-491edc=mostrasequencia 491edc-4931ac=mostragolpe 4931ac-494bd8=cpu \
  494bd8-4951b8=defendergolpe 4951b8-4951ec=sequencia 4951ec-4968b0=golpe 4968b0-499ea4=sequenciagolpe \
  49a3f4-49cd34=desenhaanimacoes 48e5fc-48e69c=circulo 48e69c-48e720=circulopintado \
  ~49edb9-49f25b=tela0 ~49f25b-4a0178=tela1 ~4a0178-4a1b55=tela2 ~4a1b55-4a22f0=tela3 ~4a22f0-4a342f=tela4 \
  ~4a342f-4a3f9f=tela5 ~4a3f9f-4a44b3=tela6 ~4a44b3-4ab259=tela7 ~4ab259-4ab647=tela8 ~4ab647-4ab8fe=tela9 \
  ~4ab8fe-4adafc=tela10 ~4adafc-4adca3=tela11 ~4adca3-4ae1a1=tela12
```

DXTimer1Timer's frame is `event/dxtimer1timer.nim`: the screens run in order (`lifted.levantada`), each as the exe has it, but for its loaders (`carregarlutador`, `criaadversario`, `criarecorde`, `CarregarTexto`...), which the lifted code hands back to `unit/chavescentrox.nim` (`assembly/lifted.nim`). A screen of ours goes among them with `novatela(numero, antes, corre)`: a number from 13, the original screen it goes in front of, and a proc run a frame at a time that hands over with `seguinte()`; whatever hands over to that one (a screen or a key) gets there through it, so a new menu can be put anywhere in the flow.

Madruga World (`library/game/madrugaworld/`, lifted as `x86mw_<function>.c`) is small enough to be dumped whole, every method of its TForm1, and runs lifted from FormCreate on: `madrugaworld.nim` maps its unit's BSS and calls FormCreate, FormKeyDown and DXTimer1Timer, `form.c` says what its form's fields are (the 18 TImages whose pixels are the stages' maps, the lists, the four TMediaPlayers). B on Z runs, A on X jumps, START pauses:

```
dump Madrugaworld.exe library/game/madrugaworld/assembly/dump.tar.xz \
  463488-463538=retangulo 463538-4635b4=barra 4635b4-463640=barraredonda 463640-4636c4=circulopintado \
  4636c4-46389c=texto 46389c-463930=copiabmp 463930-463bc4=definedesenho 463bc4-46479c=criacenario \
  46479c-464920=desenhacenario 464920-46497c=definearea 46497c-464a68=colisao 464a68-464a9c=mover \
  464a9c-464d14=criaefeito 464d14-46536c=desenhaefeitos 46536c-465680=som 465680-465798=carregarmusica \
  465798-465838=criainimigo 465838-465e8c=desenhainimigo 465e8c-465ec8=defineareainimigo \
  465ec8-466400=FormCreate 466400-469684=DXTimer1Timer 469684-4697c8=FormKeyDown 4697c8-4697e0=DXDraw1MouseMove
```

In the browser (the `wasm` preset), the core is linked into RetroArch's web player: `dist/cybergamba/` has the launcher (`www/index.html`: the games as cards, with their tags, Play with the player name and the options of the game picked, Download) and a page per game (`www/game.html` rendered by `scripts/games.nim`, `streetchaves.html`, `chavesarena.html`...: the id is the archive's name up to its first `_` or `.`), which plays the game as hosted. The games, their banners and tags are a `games.json` published with them (`GAMBA_GAMES_URL`, `abandonwares/games.json` of RodrigoDornelles/RodrigoDornelles: `[{"title", "url", "banner", "tags"}]`, url and banner relative to it), read at configure time like PrBoomTV's.

The settings live in `streetchaves.ini` of the frontend's save folder; without it, a `Chaves.dat` of the original beside the exe is read, as are the unlock files (`Churros.dat`, `Satanas.dat`, `SC01.dat`...).

The font is [Comic Relief](https://github.com/loudifier/Comic-Relief) (OFL), metric-compatible with the Comic Sans MS the game took from Windows.

## State

The game runs its resolution screen, its opening, the fighter selection and the one player ladder, then stops at the screens not ported yet. The pads play as the 2004 keyboard did: B light punch, A light kick, X strong punch, Y strong kick; out of the fight A or B confirm and X or Y go back; on the opening L opens the settings (the original's F1) and R the keys (F2), and again to leave; in the fight L shows the moves and powers (G, pausing) and R pauses (P), again to go on. SELECT puts a coin in and START starts its player, which needs one. The core has no options for now.

Chaves Arena draws at its original 640x480 (4:3); the 2D games stay at theirs.

Chaves Arena (`library/game/chavesarena/`, lifted as `x86ca_<function>.c`) is dumped whole, its seventeen game units, the import thunks it calls named by the exe's import table (`.import` in the dumps, `opengl32!glBegin OPENGL_glBegin` in its `symbols`):

```
dump ChavesArena.exe library/game/chavesarena/assembly/dump.tar.xz 464328-4bc70c \
  4b9a84-4b9b00=GLInit 4b9b00-4b9b80=Draw 4bad7c-4badd0=FormCreate 4bb144-4bb190=FormKeyDown 4bc4cc-4bc520=DXTimer1Timer \
  468bcc-468bcd=init468bcc 46f488-46f489=init46f488 ... (every game unit's initialization, from the exe's init table)
```

Madruga Goes Home (`library/game/madrugahome/`, lifted as `x86mh_<function>.c`) is the same kind: every method of its TForm1 dumped, its routines' addresses found in the exe by matching the bytes of the ones the other games name (`symbols`), its CODE and DATA mapped as the exe has them (`copySections` in `x86.nim`, for the tables Delphi left between functions):

```
dump MadrugaHome.exe library/game/madrugahome/assembly/dump.tar.xz \
  458d44-458dc0=linha 458dc0-458e70=retangulo 458e70-458eec=barra 458eec-458f78=barraredonda \
  458f78-458ffc=circulopintado 458ffc-4591b0=texto 4591b0-4591dc=madrugacontato 4591dc-4599e4=mover \
  4599e4-459c44=criaobjeto 459c44-459c80=objetocontato 459c80-45b08c=desenhaobjetos 45b08c-45b248=criaefeito \
  45b248-45b648=desenhaefeito 45b648-45c5bc=criacenario 45c5bc-45c83c=carregamusica 45c83c-45cb24=FormCreate \
  45cb24-461524=DXTimer1Timer 461524-461800=FormKeyDown
```

Building with `-DX86_TRACE` makes the lifted code keep where it is, for `x86: ...` failures to say at which original instruction.

Highway Crossing Madruga (`library/game/highwaymadruga/`, lifted as `x86hw_<function>.c`) is the same kind: every method of its TForm1 dumped, the routines' addresses found by matching the bytes of the ones the other games name, all its pictures and waves in the exe (a `Cheat.dat` beside it, if any, is read as it did). One player: the arrows, B starts (the original's Z), START pauses (P) and SELECT is F1, an extra life with the `Cheat.dat`:

```
dump HighwayMadruga.exe library/game/highwaymadruga/assembly/dump.tar.xz \
  45ee94-45ef10=barra 45ef10-45f0b8=texto 45f0b8-45f224=desenhacenario 45f224-45f450=desenhaplacar \
  45f450-45f870=desenhamadruga 45f870-45f8c0=mover 45f8c0-45f914=criaefeito 45f914-45fa24=desenhaefeito \
  45fa24-45fc0c=colisao 45fc0c-45fcdc=pegaritem 45fcdc-45fe78=criainimigo 45fe78-4607ec=desenhainimigo \
  4607ec-460834=zerardadosjogador 460834-460968=FormCreate 460968-4609cc=FormKeyDown 4609cc-461784=DXTimer1Timer
```

Madruga from Mars (`library/game/madrugamars/`, lifted as `x86mm_<function>.c`) is the same kind, its pictures and waves in the exe. A shooter on the arrows and the four buttons (B A X Y, the original's Z X C V; the three together are the game's hidden key); its only key is Escape, so there is none to map. Its DXTimer1 has an Interval of 1, which in the original meant a frame as fast as the machine drew it, so the pace is ours: 25 ms a frame (40 Hz):

```
dump MadrugaMars.exe library/game/madrugamars/assembly/dump.tar.xz \
  45f1d0-45f280=retangulo 45f280-45f2fc=barra 45f2fc-45f388=barraredonda 45f388-45f40c=circulopintado \
  45f40c-45f5dc=texto 45f5dc-45f6e0=criaestrela 45f6e0-45f7e4=desenhaestrela 45f7e4-45fb04=criaefeito \
  45fb04-45fb74=definearea 45fb74-4604ec=desenhaefeitos 4604ec-4605f4=criafase 4605f4-4606ac=FormCreate \
  4606ac-461b6c=DXTimer1Timer 461b6c-461b88=FormKeyDown
```

Codename Madruga (`library/game/codenamemadruga/`, lifted as `x86cm_<function>.c`) is the same kind, its pictures and the sound effects in the exe, a portrait 600x700 shooter. `Musica01.wav` and `Musica02.wav` beside the exe are the stages' music, loaded as the original did (`Items.Clear`, `Items.Add` and `LoadFromFile` on `DXWaveListMusica`); without them it plays in silence. The arrows and B A X Y are its Z X C V, START pauses (P), L and R are its speed (- and = move DXTimer1's Interval, 10 ms at the start). Its keys 1 to 5, the weapons of its `CHEAT.DAT`, are not mapped:

```
dump CodenameMadruga.exe library/game/codenamemadruga/assembly/dump.tar.xz \
  45722c-4572a8=linha 4572a8-457358=retangulo 457358-4573d4=barra 4573d4-4575a8=texto \
  4575a8-4575c4=definedesenhocorpo 4575c4-4575e0=definedesenhoperna 4575e0-457e54=desenhamadruga \
  457e54-4580ec=desloc 4580ec-458378=verificaitem 458378-4583ac=efeitoareacontato 4583ac-45874c=criaefeito \
  45874c-459398=desenhaefeitos 459398-4593d4=objetoareacontato 4593d4-45a8a0=constroicenario \
  45a8a0-45b098=desenhacenario 45b098-45b0cc=inimigoareacontato 45b0cc-45b268=criainimigo \
  45b268-45c4b0=desenhainimigo 45c4b0-45c528=dadosiniciaismadruga 45c528-45c644=FormCreate \
  45c644-460278=DXTimer1Timer 460278-4603a0=FormKeyDown
```

Fainou Faiti (`library/game/fainoufaiti/`, lifted as `x86ff_<function>.c`) is every method of its TForm1 dumped, the pictures and waves all in the exe's form, so it needs no file beside it. Three players, as DXInput had them (the first the keyboard's arrows and Z X C, the second the joystick, the third the numpad, its buttons 4 to 10), each now a RetroPad: B punches, A jumps, X is the special, SELECT puts a coin in and START starts its player (with a coin put in if there is none):

```
dump FAINOUF.exe library/game/fainoufaiti/assembly/dump.tar.xz \
  45a38c-45a408=retangulo 45a408-45a484=barra 45a484-45a6b8=texto 45a6b8-45ae08=copiabmp 45ae08-45b100=mover \
  45b100-45b4bc=barrahp 45b4bc-45c2b0=status 45c2b0-45df48=criaestagio 45df48-45ec20=desenhacenario \
  45ec20-45f3b4=criainimigo 45f3b4-460620=moveinimigo 460620-460660=correcaoheroi 460660-4606a4=correcaoinimigo \
  4606a4-4631ec=desenhaobjetos 4631ec-4633f8=criaefeito 4633f8-463430=defineinimigo 463430-46456c=FormCreate \
  46456c-4647e8=FormKeyDown 4647e8-468ad0=DXTimer1Timer 468ad0-468c18=FormClose
```

Every game's random draws from one seed (`randomize_seed`, what `Randomize` took): the time of the day, as in 2004, unless `randomize_seed_set` gave one before the game loaded, which is where netplay's handshake will agree it between the peers; with the same seed and the same pads a game plays the same. The floats are built with `-ffp-contract=off` (no fused multiply-add where only some architectures have it) and Sin and Cos are the core's own.

A game's state (about 0.1 MB packed) is saved and loaded as the frontend asks (`retro_serialize`, `library/platform/core/state.c`): what the machine holds (registers, the x87, every region of memory the game writes, the random seed), the VCL's canvases and timer, the pictures the game made over since it loaded (the rest of its lists is the exe's, which a hash of them, in the state, checks is the same) and the waves it loaded from files; a game whose pictures come from files by name says which instead (Street Chaves: the two fighters' and the stage's files, which its state loads again if the session has others: `form_derive`), the mixer and the MIDI players, the pads, and what the game keeps in Nim (`state` of its descriptor), packed with a small LZ77. The code, the stack and the heap, the screen (drawn again each frame) and the form's TImages (read to make the lists' pictures) are left out. A state loaded into a game just started, even with another seed, plays on as the one that saved it did; one of another game, version or layout, or cut or damaged, is refused. Chaves Arena's OpenGL is in it as far as the CPU holds it: the current values and matrices, the display lists it compiled and the textures it loaded, by key and in the order they came (so the atlas packs them as it did); the GPU's own copies are drawn again by the next frame.

Two cores in one process, joined by a fake network of any latency, play the same fight frame for frame (1,500 frames compared at latencies from 0 to 30 ticks, none different; a state thrown back in time on one side is found by the next hash and made right by the resync); and two RetroArch processes, one hosting and one joining (`retroarch -H` and `-C 127.0.0.1`), start the fight with the host's and the client's names. What the frontend drops without a word: whatever is sent before it counts a client as playing, so the host sends its state from the frame (`mp_step`) after the client has been let in, and the client says hello again until answered.

When the frontend is one of ours (it answers `DOPO_ENVIRONMENT_NETPLAY_GET_LOBBY`, dopo/netplay.h, as the dopo frontend and the browser's RetroArch do; RetroArch's own does not, and there the core's menu is never up), the game opens on the lobby's menu (`library/multiplayer/lobby.nim`, laid out there and drawn with `lobby.c`'s few calls, in the look of the game's own screens): Jogo local, Criar partida, which asks the frontend for a public room at once (through the libretro lobby's Sao Paulo relay, none in the browser, where players meet over WebRTC), and Buscar partida, the rooms of this core read from the lobby's JSON, those of another game or version or with a password listed but not to be joined. Both then wait in the room (`session.nim`): a card for each player of the game, the clients mark themselves ready (Pronto), the host starts the match (Começar) when all are, or sends one away (up to its card, A: Expulsar), who cannot come back to that room. When the fight is over (`netover` of the game: for Street Chaves its fight screen left, for Fainou Faiti the opening again) the host says so and all are in the room again to be ready for the next, as when a player leaves the match. The menu is laid out for 400x300 and drawn on the game's canvas at its size (`lobby.c`), so any game has it, an OpenGL one with the canvas over its frame. Without a lobby (RetroArch's own Netplay menu) the match starts as the guest arrives, and goes on. Pad: Up/Down or Left/Right choose, A or B confirm, X goes back, START refreshes the list. Tried against a frontend that answers those calls with a list of rooms (creating asks for a room of this game, public, through Sao Paulo, for 2; joining asks for the room's host and port; a room of another game is refused).


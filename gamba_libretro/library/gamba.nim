## The games the core runs: one Nim program, so they share one runtime,
## built into one static library (dopo_nim_library) and called from C
## through include/gamba/<game>.h.

import game/streetchaves/streetchaves, game/madrugaworld/madrugaworld, game/chavesarena/chavesarena,
  game/madrugahome/madrugahome, game/fainoufaiti/fainoufaiti, game/highwaymadruga/highwaymadruga, game/madrugamars/madrugamars, game/codenamemadruga/codenamemadruga, multiplayer/session, multiplayer/lobby

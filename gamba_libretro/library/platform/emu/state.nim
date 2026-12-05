## A variable of the game in its state (gamba/state.h): written when the state
## is saved, read back when it is loaded.

proc state_bytes(s: pointer, data: pointer, n: csize_t) {.importc, cdecl.}

proc state*[T](s: pointer, v: var T) = state_bytes(s, addr v, csize_t(sizeof(T)))

## n bytes at data, as they are
proc stateRaw*(s: pointer, data: pointer, n: int) = state_bytes(s, data, csize_t(n))

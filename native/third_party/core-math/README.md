# CORE-MATH (subset)

Correctly rounded double-precision maths from INRIA's CORE-MATH project, MIT license (see LICENSE).

- Source: https://gitlab.inria.fr/core-math/core-math, commit 441f0ee772d5643ff21b223ebdaf320505302694 (2026-12-22)
- `sin`, `cos`, `tan`, `atan2`, `log2` and `exp2` are unchanged. `cm_config.h` and `det_fma.c` are ours.

Why: online play is lockstep, so every PC must compute the game bit for bit the same, and each system's C library
rounds these functions a little differently. `src/exact_math.h` sends the recompiled game's x87 maths here.
The files need clang (`__int128`); on Windows `cmake/core_math.cmake` builds them with Visual Studio's clang-cl.

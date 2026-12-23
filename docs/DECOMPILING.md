# How the decompilation works

The goal is C++ source that does the same thing as `SpideyPC.exe`, and where
possible compiles to the same machine code with the original compiler
(Microsoft Visual C++ 6).

## Function tags

Every function in `src/` has exactly one of these tags in a comment above it.
`tools/dunno.py` checks this and CI runs it.

| Tag | Meaning |
| --- | --- |
| `@Ok` | Decompiled, believed to be equivalent to the original |
| `@NotOk` | Decompiled, but known to differ from the original |
| `@SMALLTODO`, `@MEDIUMTODO`, `@BIGTODO` | Still a stub |
| `@Bogus` | Our own helper, not part of the original game |

`@Matching` can stand next to `@Ok`. It means the function compiles to the same
instructions as the original. `@AlmostMatching` names the small difference that
is left. Put a tag alone on its line and write details on the next line.

Change a tag only after you compared the new build with the original.

## Compare a function

Build the DLL with MSVC6 first, see [the build guide](BUILDING.md). Then:

```sh
pip install -r tools/requirements.txt
python tools/compare.py Utils_VblankProcessing
```

This prints the original and our version side by side.
[tools/README.md](../tools/README.md) explains the output. Different addresses
are fine, because our DLL puts strings, globals and functions in other places.

A run in the game does not prove that a function matches, and a match does not
prove that the game runs well. Both checks are needed.

## Rules for the code

- Files in `src/` must compile with MSVC6, so use C++98 and the types from
  `my_types.h`.
- If our code differs from the original, fix it for every build.
- If the original game has the bug, keep it in the normal build and put the fix
  inside `#ifdef SPIDEY_STANDALONE`.
- Give new globals a descriptive name and keep the original address in the
  code.
- Check struct sizes and offsets with the `VALIDATE` and `VALIDATE_SIZE`
  macros.

## Notes

- [tips.txt](decompilation/tips.txt): how MSVC6 turns source into machine code
- [defects.txt](decompilation/defects.txt): functions that resist matching
- [known_sizes.txt](decompilation/known_sizes.txt): struct sizes read from the
  original
- [krystalgamer's blog](https://krystalgamer.github.io/): articles about the
  game's files, formats and copy protection

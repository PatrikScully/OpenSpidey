# The cut level "zart"

The PC version of Spider-Man (2000) has a level that nobody can play. Its files
`zart_t.trg`, `zart_g.psx`, `zart_o.psx`, `zart_l.psx` and `zart.sfx` are in
`data.pkr`. It is a corridor with ten panels that move when the player walks by.

The panels have the shape of a comic cover, so it was maybe a gallery of comic
covers. This is a guess, nothing in the files says it.

## Play it

```sh
SPIDEY_LEVEL=zart_t SPIDEY_SKIP_MOVIES=1 ./spider /path/to/game-dir
```

It is not in the menus. It has no enemies and no exit. The far end is open: the
player falls there, and after some seconds the level starts again.

## What was broken

`platform/cut_level.cpp` repairs two files in memory when the game opens them.
The files of the player do not change.

| Problem | Repair |
| --- | --- |
| The script asks for the files of `dem1`, the first demo level. It has other models now | The names are changed to `zart` |
| The three textures of the corridor are not in `zart_l` | They come from `l8a2_l`, with the same checksums |
| The ten pictures are in no file of the game | Covers of the comic collection (`cb00.bmp` to `cb31.bmp`) |

The corridor, the panels and their movement are original. Which covers are shown
is our choice.

The script of `l1a1` still has a command that loads `zArt_T`, in node 46. We found
no node that starts it.

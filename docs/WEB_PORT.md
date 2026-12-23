# Web port plan

Goal: play OpenSpidey in the browser on openspidey.com. The player brings
their own copy of the PC game, like in the desktop app.

## The stack

| Part | Choice | Why |
| --- | --- | --- |
| Compiler | Emscripten, wasm32 | The game needs 32 bit pointers and data at fixed low addresses. wasm32 has both. |
| Main loop | pthreads with `PROXY_TO_PTHREAD` | The game blocks in its own loops. In a worker it can keep doing that. No Asyncify or JSPI needed. |
| Window, input, sound | SDL3 | We already use it. isle-portable (LEGO Island) ships the same setup. |
| Graphics | WebGL 2 on an OffscreenCanvas | Closest to our OpenGL code and works in all current browsers. |
| Game files and saves | WasmFS with OPFS | Files stay on the player's computer. The import is needed only once. |
| Movies and voices | libavcodec in wasm, only the Bink decoders | Browsers cannot play Bink, and there is no ffmpeg program to start. |
| Page | Vite and TypeScript, no framework | One setup screen and one canvas. |
| Hosting | Static files behind HTTPS | No game server. The host must be able to set response headers. |

Threads need these two headers on the page, or the game does not start:

    Cross-Origin-Opener-Policy: same-origin
    Cross-Origin-Embedder-Policy: require-corp

GitHub Pages cannot set them. Cloudflare Pages, Caddy and nginx can.

## What we do not use

- **Static recompilation**, like nfsu2-web. It translates x86 code because
  that project has no source. We have the source.
- **An x86 emulator** with the original exe. Slower, and none of our fixes.
- **WebGPU.** It would be a full new renderer for a game from 2000. It can
  come later behind `platform/plat.h`.
- **Streaming video from a server.** It costs money for every player.

## Game files

The site must not host `data.pkr`, `media.pkr`, `texture.dat` or
`SpideyPC.exe`. The player picks an ISO or the installed files, the page copies
the four files (about 460 MB) to OPFS, and nothing is uploaded.

## What works now

The headless build (`SPIDEY_BACKEND=null`) runs the real game in Node:

    source <emsdk>/emsdk_env.sh
    emcmake cmake -B out-web -DSPIDEY_STANDALONE=ON -DSPIDEY_BACKEND=null
    cmake --build out-web -j8
    cd <game folder> && SPIDEY_SKIP_MOVIES=1 node <repo>/out-web/spider.js

Six levels (l1a1, l2a1, l3a1, l5a1, l6a1, l8a1) ran with random input and no
crash. There is no picture or sound in this build, and it has not run in a
browser yet.

How the fixed addresses work: `-sGLOBAL_BASE` puts our own data above
`EXEMEM_END`, so the original address range is free memory.
`platform/web/gen_exemem_obj.py` pins the variables of `exemem_syms.ld`,
because wasm-ld has no linker scripts. A wrong address stops the game at start.

wasm does not trap when code reads address 0. A null pointer bug that crashes on
desktop can stay silent here. Use `-sSAFE_HEAP=1` to look for them.

## Steps

1. **Done:** the game logic runs in WebAssembly.
2. **First picture.** Port the base renderer in `plat_sdl3.cpp` from fixed
   function OpenGL to shaders that work on GLES 3 and desktop. Effects off.
3. **Playable.** Page with file import, OPFS, saves, sound, pointer lock,
   gamepad, fullscreen.
4. **Movies and voices** with the Bink decoders. Until then they are skipped.
5. **Effects.** Move the `#version 120` shaders in `effects.cpp` to GLES 3.
6. **Release.** Size and speed work, browser tests, deploy.

Steps 2 and 5 change the same files as the graphics and 60 FPS work. Merge
those first, or agree who owns `platform/sdl3/`.

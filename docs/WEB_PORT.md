# Browser version

OpenSpidey also runs in the browser, as WebAssembly. One Docker image has the
page, the game and your game files, and serves all of it. It can have only
Spider-Man (2000), or Enter Electro too.

## Build and run

You need Docker and your own copy of the PC game: a folder with
`SpideyPC.exe`, `data.pkr`, `media.pkr` and `texture.dat`, or a folder with
one ISO image of the disc. From the root of the repository:

    VERSION=$(git describe --tags) GAME_DIR=/path/to/game \
      docker compose -f platform/web/compose.yml up -d --build

Then open http://localhost:8080. `PORT=9000` in front changes the port. `VERSION`
is shown at the bottom of the page. `CONTACT=mailto:name@example.com` sets who
rights holders write to, without it the page links to the GitHub issues.

The same without compose:

    docker build -f platform/web/Dockerfile --build-context game=/path/to/game -t openspidey-web .
    docker run --rm -p 8080:8080 openspidey-web

### With Enter Electro

The second game is optional and experimental. It needs a folder with the BIN/CUE
image of your own European PlayStation disc (SLES-03623), and the files of the
first game, because it uses parts of them. The installed `games/sm2` folder of
the desktop app works too.

    VERSION=$(git describe --tags) GAME_DIR=/path/to/game SM2_DIR=/path/to/enter-electro \
      docker compose -f platform/web/compose.yml up -d --build

Without compose, add `--build-context sm2=/path/to/enter-electro` to
`docker build`. It makes the image about 150 MB bigger to download.

For the Thor ending, put its `.mov` file into the same folder. The page then has a
setting for it under Controls, and asks once when a player starts a new game
without a save. The answer is in the downloaded save. [ENTER_ELECTRO.md](ENTER_ELECTRO.md) says which
file it is.

Without this folder the page shows only the first game, with no choice.

### With the PlayStation version of the first game

This is optional too. It needs a folder with the BIN/CUE image of your own
European PlayStation disc of Spider-Man (SLES-02886). Set `PS1_DIR` to it, or add
`--build-context ps1=/path/to/disc` to `docker build`. The installed
`games/sm1-ps1` folder of the desktop app works too.

The page then asks for the version when a player starts without a save. The answer
is the setting Version under Graphics, and the save keeps it. Without this folder
there is no question and no setting. [PLAYSTATION_VERSION.md](PLAYSTATION_VERSION.md)
says what is different in this version.

### With other languages

The first game can also be in French, German, Italian and Spanish. This needs a
folder with the BIN/CUE images of those PlayStation discs, one or more of them, in
subfolders if you like. Set `LANG_DIR` to it, or add
`--build-context lang=/path/to/discs` to `docker build`. The installed `languages`
folder of the desktop app works too.

The page then asks for the language when a player starts without a save, before the
question about the version. The French and German discs of Enter Electro can be in
the same folder, they are only used for that game. It only offers the languages of these discs. The answer
is the setting Language under Graphics, and the save keeps it. The page itself
changes to that language too, also after an upload. A language is about
6 MB more to download. French and German also have their own voices and movies on
the server. [LANGUAGES.md](LANGUAGES.md) says what comes from the discs.

**The image contains the game. Do not push it to a public registry.** The game
still belongs to its owners. The page says so under "About and legal", but that is
not a permission. A public server shares the game with everybody, and the owners
can have it taken down.

## Other computers need HTTPS

Browsers only allow threads on `localhost` or over HTTPS. With a domain that
points to your server, the container gets a certificate by itself:

    docker run -d --restart unless-stopped -p 80:80 -p 443:443 \
      -e SITE_ADDRESS=game.example.com -v openspidey-certificates:/data openspidey-web

[DEPLOYING.md](DEPLOYING.md) has the whole way to a public server, with updates
from GitHub.

Behind your own HTTPS proxy, keep port 8080. The proxy must not remove these
two headers, or the game does not start:

    Cross-Origin-Opener-Policy: same-origin
    Cross-Origin-Embedder-Policy: require-corp

## Choose a game

With both games the page starts with a choice. "Change game" in the menu goes
back to it. A link can open one game directly:

- `/?game=spider-man`
- `/?game=enter-electro`

The page only loads the files of the game that is played. Enter Electro also
loads `data.pkr` of the first game.

## Saves and settings

Nothing about a player is stored, not on the server and not in the browser.
After playing, the player downloads one file (`openspidey-<date>.json`, for the
second game `openspidey-enter-electro-<date>.json`) and uploads it the next time. It has:

- the save of the game, all 8 slots
- the options of the game itself (keys, volumes, brightness)
- the settings of the page, the same ones as in the desktop setup app

The game loads the slot of the last save at the start, so Continue works right
after an upload. A save from the original game does not say which slot was last,
then it is the slot with the most levels done. The other slots are in Options, File
System. In Enter Electro it is Memory Card in the main menu. The page also takes `SPIDRMAN.DAT` or
`SPIDRMN2.DAT` from the `save` folder of the desktop version.

The two games have separate saves and settings. The file names its game, and the
page opens that game when you upload it. Files without a name are from before
Enter Electro was added, so they belong to the first game.

The menu and the game choice show a drawing of Spider-Man for each game,
`site/spider-man.webp` and `site/enter-electro.webp`. The other menu entries
have a picture with the name of their button, such as `site/icon-sound.webp`.
None of them are from the game files.

The browser does keep a copy of `data.pkr` (159 MB) and, for Enter Electro, of
`CD.WAD` (64 MB), so the second start is fast. The PlayStation version of the
first game keeps its own `CD.WAD` (63 MB). That is only game data.

## How it works

| Part | Choice |
| --- | --- |
| Compiler | Emscripten, wasm32. The game needs 32 bit pointers and data at fixed low addresses. |
| Main loop | The game blocks in its own loops, so it runs in a worker thread (`PROXY_TO_PTHREAD`). After each picture it goes back to the event loop once (`ASYNCIFY`), because Chrome frees the shown pictures only there. |
| Graphics | The desktop renderer (`platform/sdl3/`) unchanged, on `gl_compat.cpp`, a small OpenGL 1 layer for WebGL 2. Each picture goes to the page as an ImageBitmap. |
| Drawing | `gl_compat.cpp` keeps the calls of one picture in a list and sends all vertices together. A phone gets very slow with one buffer write for each draw. |
| Window, input, sound | `web_sdl.cpp` has the SDL3 functions that the renderer uses. Input and sound go through shared memory. |
| Touch | `site/touch.js` acts as a gamepad, so the game does not know about touch. Moving the camera uses the mouse input. |
| Game files | `data.pkr` and `CD.WAD` in the private storage of the browser (OPFS), the small files in memory. |
| Movies and voices | Browsers cannot play Bink or the movies and XA sound of the PlayStation. `prepare_assets.py` makes WebM and MP3 files when the image is built. |
| Server | Caddy, only static files. `index.html` is a Caddy template that looks for `assets/sm2/version.txt` to know if the second game is there. So do not compress this file in advance. |

How the fixed addresses work: `-sGLOBAL_BASE` puts our own data above
`EXEMEM_END`, so the original address range is free memory.
`platform/web/gen_exemem_obj.py` pins the variables of `exemem_syms.ld`,
because wasm-ld has no linker scripts. A wrong address stops the game at start.

wasm does not trap when code reads address 0. A null pointer bug that crashes on
desktop can stay silent here. Use `-sSAFE_HEAP=1` to look for them.

## Work on it

    source <emsdk>/emsdk_env.sh
    emcmake cmake -B out-browser -DCMAKE_BUILD_TYPE=Release -DSPIDEY_STANDALONE=ON -DSPIDEY_BACKEND=web
    cmake --build out-browser -j8
    python3 platform/web/prepare_assets.py /path/to/game <folder>/assets [/path/to/enter-electro]

Put `openspidey.js`, `openspidey.wasm` and the files of `platform/web/site/`
next to `assets`, and serve the folder with `platform/web/Caddyfile`.

The test variables of the desktop version work in the address, for example
`http://localhost:8080/?SPIDEY_SKIP_MOVIES=1&SPIDEY_TRACE_FPS=1`. Add
`game=enter-electro` for the second game. The output is
in the console of the browser.

There is also a build without picture and sound that runs in Node:

    emcmake cmake -B out-web -DSPIDEY_STANDALONE=ON -DSPIDEY_BACKEND=null
    cmake --build out-web -j8
    cd <game folder> && SPIDEY_SKIP_MOVIES=1 node <repo>/out-web/spider.js

This test uses SDL3 and OpenGL. It does not need game assets.

Build it from the repository root with 32-bit SDL3 and OpenGL libraries:

```sh
PKG_CONFIG_LIBDIR=/usr/lib/i386-linux-gnu/pkgconfig:/usr/share/pkgconfig \
g++ -m32 -std=c++11 -w -fpermissive -DSPIDEY_STANDALONE \
  -ffunction-sections -fdata-sections tests/platform/setup_sdl.cpp \
  platform/sdl3/audio_settings.cpp platform/sdl3/music_audio.cpp \
  platform/sdl3/movie_audio.cpp platform/sdl3/effects.cpp -Wl,--gc-sections \
  -Wl,--wrap=SDL_SetAudioStreamGain -Wl,--wrap=_Z12Plat_GfxFlipv \
  -o setup_sdl $(PKG_CONFIG_LIBDIR=/usr/lib/i386-linux-gnu/pkgconfig:/usr/share/pkgconfig pkg-config --cflags --libs sdl3) \
  -lGL -lpthread
```

Run on a test X11 display with a window manager. For example, start Xvfb
with a 1920x1080 screen and Openbox, then run:

```sh
DISPLAY=:108 SDL_VIDEO_DRIVER=x11 SDL_AUDIO_DRIVER=dummy \
  SPIDEY_WINDOW_MODE=windowed SPIDEY_WIDTH=1280 SPIDEY_HEIGHT=720 \
  SPIDEY_VSYNC=0 ./setup_sdl windowed
```

Use `borderless` or `fullscreen` for both the window mode and the last
argument to check those modes. For exclusive fullscreen, choose a mode
the test display supports. On a 1920x1080 test display, set both output
dimensions to 1920 and 1080. A request for an unsupported exclusive mode
must pass the `borderless` check. A request for unsupported MSAA must still
open a working window.

The test checks viewport size, black bars, framebuffer pixels, resized
captures, movie drawing, and the gains SDL applies to all three audio
streams. The test reads movie pixels before swapping buffers. It also
checks master mute and invalid volume input. Xvfb may not support vsync;
the backend reports the actual setting in its log.

The rectangle raster test needs no game assets. Build it with the same
32-bit SDL3 and OpenGL libraries:

```sh
PKG_CONFIG_LIBDIR=/usr/lib/i386-linux-gnu/pkgconfig:/usr/share/pkgconfig \
g++ -m32 -std=c++11 -w -fpermissive -DSPIDEY_STANDALONE \
  -ffunction-sections -fdata-sections tests/platform/video_raster.cpp platform/sdl3/effects.cpp \
  -Wl,--gc-sections -o video_raster \
  $(PKG_CONFIG_LIBDIR=/usr/lib/i386-linux-gnu/pkgconfig:/usr/share/pkgconfig pkg-config --cflags --libs sdl3) \
  -lGL -lpthread
```

Run it at 640x480 and 1280x960 with `SPIDEY_MSAA=0` and `4`. It draws
opaque rectangles over a colored world and checks every framebuffer pixel,
including all four outer edges. A bare private Xvfb display is enough for
these windowed cases. If Xvfb and Mesa run in different containers, disable
the test X server's MIT-SHM extension or share their IPC namespace.

Run `video_raster borderless` with a test window manager, or a headless
Wayland compositor. Set `SPIDEY_WINDOW_MODE=borderless` and a saved size
smaller than that desktop. It checks the fullscreen state and compares
physical output dimensions with the desktop mode and its pixel density.
A 2x Wayland desktop also checks real HiDPI output. The four-edge raster
check must pass there with MSAA both off and at 4x.

Keyboard polling also needs to refresh SDL events when the game displays a
comic cover without a frame loop. SDL documents that `SDL_GetKeyboardState`
uses cached state, updated by `SDL_PumpEvents` or `SDL_PollEvent`:
https://wiki.libsdl.org/SDL3/SDL_GetKeyboardState
https://wiki.libsdl.org/SDL3/SDL_PumpEvents

Build the keyboard fixture with the same libraries:

```sh
PKG_CONFIG_LIBDIR=/usr/lib/i386-linux-gnu/pkgconfig:/usr/share/pkgconfig \
g++ -m32 -std=c++11 -w -fpermissive -DSPIDEY_STANDALONE \
  -ffunction-sections -fdata-sections tests/platform/input_sdl.cpp platform/sdl3/effects.cpp \
  -Wl,--gc-sections -o input_sdl \
  $(PKG_CONFIG_LIBDIR=/usr/lib/i386-linux-gnu/pkgconfig:/usr/share/pkgconfig pkg-config --cflags --libs sdl3) \
  -lGL -lpthread
```

On a private Xvfb display with XTEST enabled and a window manager (Openbox
is enough, Alt+Enter needs one), run the driver with `python-xlib`
installed:

```sh
DISPLAY=:108 python3 tests/platform/input_sdl.py ./input_sdl
```

The driver injects real X11 key presses and releases through XTEST and a
`WM_DELETE_WINDOW` close message. The fixture only polls platform keyboard
state; it does not render or call a separate event pump. It checks A and
Escape down/up, Alt+Enter to fullscreen and back (the game must not see the
Enter, the window must get its old size back), F12 down/up with quit state,
and window close in a fresh process. Injecting only `SDL_PushEvent` keyboard events would miss the
cached keyboard-state regression. Game timing and cover duration are not
part of this platform fixture.

The gamepad fixture attaches an SDL virtual gamepad, so it needs no real
device. It checks the button numbers the game receives against its default
controller mapping, both triggers, the left stick and the d-pad, then
unplugs the pad with a button held and plugs it back in. It also sends a
focus lost event and checks that Escape is pressed until the pause menu is
there. It knows the names of the buttons on each make of gamepad, and that the
texts follow the device that was used last.

```sh
PKG_CONFIG_LIBDIR=/usr/lib/i386-linux-gnu/pkgconfig:/usr/share/pkgconfig \
g++ -m32 -std=c++11 -w -fpermissive -DSPIDEY_STANDALONE \
  -ffunction-sections -fdata-sections tests/platform/gamepad_sdl.cpp platform/sdl3/effects.cpp \
  -Wl,--wrap=SDL_GetGamepadType -Wl,--wrap=SDL_GetGamepadName -Wl,--wrap=SDL_GetGamepadButtonLabel \
  -Wl,--gc-sections -o gamepad_sdl \
  $(PKG_CONFIG_LIBDIR=/usr/lib/i386-linux-gnu/pkgconfig:/usr/share/pkgconfig pkg-config --cflags --libs sdl3) \
  -lGL -lpthread
```

Run it on a test X11 display. The game itself accepts
`SPIDEY_PAD="ms:start,ms:a"` for scripted gamepad runs, with the same
timing as `SPIDEY_KEYS`. Button names are `a b x y back start l1 r1 l2 r2
up down left right r3 rright rdown`, plus `unplug` and `plug`, which take the
virtual pad away and back without waiting for the button before them.

Alt+Enter toggles between a window and borderless fullscreen.

The mixer fixture calls the SDL sound mixer directly and compares the
output of each channel with the DirectSound volume and pan rules. It needs
no audio device or game assets and exits with 1 on a mismatch.

```sh
PKG_CONFIG_LIBDIR=/usr/lib/i386-linux-gnu/pkgconfig:/usr/share/pkgconfig \
g++ -m32 -std=c++11 -w -fpermissive -DSPIDEY_STANDALONE \
  -ffunction-sections -fdata-sections tests/platform/mixer_sdl.cpp platform/sdl3/effects.cpp \
  -Wl,--gc-sections -o mixer_sdl \
  $(PKG_CONFIG_LIBDIR=/usr/lib/i386-linux-gnu/pkgconfig:/usr/share/pkgconfig pkg-config --cflags --libs sdl3) \
  -lGL -lpthread
./mixer_sdl
```

`SPIDEY_TRACE_FPS=1` prints presented frames and game vblanks every second.
Expect about 62 flips on the title screen (`SPIDEY_MAX_FPS`, 0 removes the
limit), 30 in the menus and in gameplay, and about 60 vblanks.

The game opens its pause menu when the window loses the focus during
gameplay (`SPIDEY_PAUSE_ON_FOCUS_LOSS=0` turns this off).

The Enter Electro sound test makes its own VAB, XA and program files. It
needs no game assets, no SDL and no audio device:

```sh
g++ -m32 -std=c++98 -w -fpermissive -ffunction-sections -fdata-sections \
  -DSPIDEY_STANDALONE tests/platform/sm2_audio.cpp -Wl,--gc-sections -no-pie \
  -o sm2_audio && ./sm2_audio
```

`sm2_audio_disc.cpp` runs the same code over a real import. Build it the same
way and run it inside `games/sm2` with the `.vab` names as arguments. It
prints length, peak and noise numbers for every sound and XA track.
`-d <folder>` also writes the decoded samples and their source, to compare
them with another decoder. Keep that folder out of the repository.

`SPIDEY_TRACE_SFX=1` prints every Enter Electro bank and sound the game
starts, `SPIDEY_TRACE_MUSIC=1` the state of the music stream.

The language test needs no game files, SDL3 or display. It makes a small disc
folder and checks the texts, the choice, the voices and damaged files:

```sh
g++ -m32 -g -fsanitize=address,undefined -w -DSPIDEY_STANDALONE \
  tests/platform/language.cpp -o language && ./language
```

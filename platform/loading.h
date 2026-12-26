#pragma once

#include "../src/my_types.h"

// The picture between two levels. The PlayStation versions turn the last
// picture of a level blue and fade it out while the disc loads. The PC version
// has the wait, but shows nothing. Here a spider also spins a web until the
// level is ready, so the player sees that the game still runs.
//
// SPIDEY_TRACE_LOADING=1     print how long everything takes, for tests

// Waits until G_GAME_FADE is over and fades the last picture of the level.
// web: something is loaded next.
void Loading_FadeOut(bool web);
// The same in half a second, for the way back to the menu.
void Loading_FadeQuick(void);
// Everything up to Loading_End is loading. A normal picture of the game or a
// movie ends it too.
void Loading_Start(void);
void Loading_End(void);
// Called where files are read. Draws the next picture when it is time.
void Loading_Step(void);

void Loading_MovieStarts(void);
// For DXPOLY_Flip: a picture of the game is ready.
void Loading_BeforeFlip(void);

// --------------------------------------------------- the backend draws these

// Keeps a copy of the picture that is ready now.
void Plat_LoadingKeepPicture(void);
// Makes the kept picture small and blue for Plat_LoadingDraw.
void Plat_LoadingUsePicture(void);
// The middle of the picture that is ready now has the word "loading".
void Plat_LoadingKeepText(void);
// picture and web: brightness from 0 to 1. ms: time of the animation.
void Plat_LoadingDraw(f32 picture, f32 web, u32 ms);

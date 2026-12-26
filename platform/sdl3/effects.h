#pragma once

#ifndef PLAT_SDL3_EFFECTS_H
#define PLAT_SDL3_EFFECTS_H

#include "../../src/my_types.h"
#include "../plat.h"

// Load the shaders. Without OpenGL 3.0 the effects stay off.
void Effects_Init(i32 glMajor);

// The picture inside the window, in real pixels.
void Effects_SetViewport(i32 x, i32 y, i32 width, i32 height);

// The color behind everything, r g b from 0 to 1.
extern f32 gEffectsSkyColor[3];

// Solid polys, three points for every triangle. The characters throw shadows
// on all the others. The game moves the depth of many world polys to sort
// them, so the shadows work with the real distance from rhw.
struct SShadowPoint
{
	f32 x, y, depth, rhw;	// as the game gave them
	f32 viewX, viewY;		// 0 in the middle of the picture, 0.5 right and top
	bool player;			// Spider-Man, whose feet do not reach the ground
	f32 shine;				// how much the surface mirrors, 0 for most
};
// Some effect needs the solid polys.
bool Effects_WantPoints(void);
// A bright see-through poly that lights the things near it. color is the average
// color it adds to the picture.
void Effects_AddLight(const SShadowPoint* points, i32 count, const f32* color, f32 rhwScale, f32 focal);
void Effects_AddWorldFace(u32 texture, const SPlatWorldPoint* corners);
void Effects_TexturesChanged(void);
void Effects_AddShadowPoint(const SShadowPoint& point, bool caster);
f32 Effects_HazeClear(const SShadowPoint& point);
// true for a layer of mist that has nothing around it and must not be drawn
bool Effects_LooseMist(const SShadowPoint* points, i32 count);

// Draws the polys that wait in the batch of plat_sdl3.cpp. Call it before any
// change of the OpenGL state.
void Plat_GfxFlushPolys(void);

// Soft smoke: the fans drawn after this fade close to surfaces.
// modulate: the texture alpha is multiplied with the vertex alpha.
bool Effects_BeginSmoke(bool textured, bool modulate);

// Smoother light from gPlatSmooth. Begin returns false when there is none. End
// puts the normal drawing back after smoke or smooth light.
bool Effects_BeginSmooth(bool textured, bool modulate);
void Effects_EndSmooth(void);

#endif

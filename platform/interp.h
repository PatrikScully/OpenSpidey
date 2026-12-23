#pragma once
#ifndef INTERP_H
#define INTERP_H

// 60 pictures per second. The game logic still runs 30 times per second. After
// each logic step PlayAway draws two pictures: first one halfway between the
// last step and this one (the half picture), then the normal one. The half
// picture must not change anything that the logic reads.
//
//   SPIDEY_FPS=30         turns it off (60 is the default)
//   SPIDEY_FIXED_STEP=1   test mode: levels run by counted steps and not by
//                         the clock, so the same keys give the same game
//   SPIDEY_TRACE_STATE=f  one line of game state per step in file f
//   SPIDEY_SHOT_STEPS=n,m save the pictures of these steps
//   SPIDEY_DUMP_STATE=n:f all game memory after step n in file f

#include "../src/my_types.h"

struct DXPOLY;
class CVector;
class CCamera;
struct SCamera;

enum EInterpPass
{
	INTERP_NORMAL = 0,	// draws and keeps the positions for the next step
	INTERP_HALF = 1		// draws between the last step and this one
};
extern i32 gInterpPass;
// for SPIDEY_TRACE_FPS: half pictures, camera cuts, items that jumped
extern u32 gInterpCount[3];
inline bool Interp_Half(void) { return gInterpPass == INTERP_HALF; }

// Level start, and after anything that must not be blended over.
void Interp_Reset(void);
bool Interp_ShotWanted(void);	// SPIDEY_SHOT_STEPS
bool Interp_FixedStep(void);	// test mode is on and a level runs
void Interp_LevelEnd(void);
// Milliseconds for scripted keys.
u32 Interp_InputTicks(u32 now);

// PlayAway: start of a step, whether a half picture may be drawn now, and the
// end of the step.
void Interp_BeginStep(void);
bool Interp_WantHalf(u32 frameStart);
void Interp_BeginHalf(void);
void Interp_EndHalf(void);
void Interp_BeginFull(void);
void Interp_EndStep(u32 frameStart);
// Share of a change per 1/30 second that one picture has to do.
f32 Interp_PerPicture(f32 perStep);

// Models. Item is the whole object, Part a body part of the last item.
void Interp_Item(const void* item, f32* matrix, bool apply);
void Interp_Part(const void* item, i32 part, f32* matrix);
// A new object can get the address of an old one.
void Interp_Forget(const void* object);

// The blank counter that moves the textures: in the half picture the value
// between the last step and this one.
i32 Interp_Blanks(i32 drawn, i32 now);

// The camera in fractions, only for the picture. FollowCamera runs once per step
// after CCamera moved, offset is what it adds to the place that it looks at.
// CameraView puts the result in the camera matrix, position is the whole one.
void Interp_FollowCamera(CCamera* camera, const CVector& offset);
void Interp_CameraView(f32* matrix, const i32* position);

// Points of an object. They are halfway while this is alive.
struct InterpPoints
{
	enum { MAX = 66 };
	CVector* mPoints;
	i32 mCount;
	i32 mOld[MAX][3];
	InterpPoints(CVector* points, i32 count);
	~InterpPoints();
};
// Effects, around Bit_Display.
void Interp_BeginEffects(void);
void Interp_EndEffects(void);

// Flat polys: the panel, text, fades. The normal picture keeps them and the
// half picture shows them again. What the logic draws goes in both pictures.
enum EInterpFlat
{
	INTERP_FLAT_LOGIC = 0,
	INTERP_FLAT_BEFORE = 1,	// before the world
	INTERP_FLAT_AFTER = 2,	// after the world
	INTERP_FLAT_COUNT
};
void Interp_KeepFlat(i32 list);	// -1 stops
void Interp_NotePoly(const DXPOLY* poly, i32 slot, i32 bias, f32 depth);
void Interp_ShowFlat(i32 list);
void Interp_TexturesChanged(void);

#endif

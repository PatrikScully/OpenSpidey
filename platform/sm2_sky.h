#pragma once

#include "../src/my_types.h"

struct SPlatSkyFoot;

// What the outdoor levels of Enter Electro need for the far background.
struct SSm2Sky
{
	const char* name;
	// height of the mist at the foot of the buildings, y points down. 0 for the
	// levels with a real street.
	f32 mist;
	// color below the painted sky, and the one on the side of the sun
	u32 foot, sun;
	// where the sun is, degrees from +z to +x
	f32 sunAt;
	// degrees below the horizon where the color starts and where it is full
	f32 from, to;
};

// 0 for an indoor level and in the first game.
const SSm2Sky* Sm2_Sky(void);
// axes: world to camera matrix, 3 rows of 4
void Sm2_SkyFoot(const SSm2Sky* sky, const f32* axes, SPlatSkyFoot* foot);

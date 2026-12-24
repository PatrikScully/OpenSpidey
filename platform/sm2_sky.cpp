// The painted sky of Enter Electro ends a little below the horizon. The PS1
// program clears the picture to black (SetSkyColor 0 in nearly every level,
// Db_UpdateSky 0x8006BE10), so from a roof everything below that edge is black.
// The first game clears to the color of the haze instead. Here the color of the
// sky goes on below the edge. This look is ours, it is not in the original.

#include "sm2_sky.h"
#include "game_id.h"
#include "plat.h"
#include "../src/front.h"
#include <math.h>
#include <string.h>

// The angles and colors follow the lowest rings of the sky model of each level
// (<level>_o.psx). The mist is where the walls turn black in <level>_g.psx.
// dem2 and dem3 are parts of e3m0 and e2m1. e4m2 has its own sky color, and
// from the rooms of e4m1 only the backdrop itself can be seen.
// No level shadows in this game (M3d_OutdoorLevel): the shadows are painted
// into the roofs and walls already, and fall another way.
static const SSm2Sky gSkies[] = {
	{ "e1m0", -1000.0f, 0x43384C, 0xB0621F, 50.0f, 3.0f, 14.0f },
	{ "e1m1", 0.0f, 0x1C1129, 0x1C1129, 0.0f, -3.0f, 6.0f },
	{ "e1m2", -2800.0f, 0x292248, 0x292248, 0.0f, -3.0f, 6.0f },
	{ "e2m1", 0.0f, 0x6B4340, 0x6B4340, 0.0f, -3.0f, 6.0f },
	{ "e2m2", 0.0f, 0x0C1C30, 0x0C1C30, 0.0f, 5.0f, 14.0f },
	{ "e3m0", -2200.0f, 0x2B3A36, 0x2B3A36, 0.0f, 3.0f, 12.0f },
	{ "e3m1", 0.0f, 0x1C1129, 0x1C1129, 0.0f, -3.0f, 6.0f },
	{ "e3m2", 0.0f, 0x06303E, 0x06303E, 0.0f, -4.0f, 2.0f },
	{ "e3m3", 0.0f, 0x0A1420, 0x0A1420, 0.0f, -3.0f, 6.0f },
	{ "e5m5", -200.0f, 0x2C1E2E, 0x2C1E2E, 0.0f, -3.0f, 8.0f },
	{ "e5m6", 0.0f, 0x17110A, 0x17110A, 0.0f, -3.0f, 6.0f },
	{ "e6m4", 3000.0f, 0x1E2529, 0x1E2529, 0.0f, 3.0f, 14.0f },
	{ "dem2", -2200.0f, 0x2B3A36, 0x2B3A36, 0.0f, 3.0f, 12.0f },
	{ "dem3", 0.0f, 0x6B4340, 0x6B4340, 0.0f, -3.0f, 6.0f },
};

// Buildings whose walls end above the mist of their level, measured in
// <level>_g.psx and <level>_o.psx. On the PS1 their black foot was in front of a black background.
static const struct
{
	const char* name;
	f32 fromX, toX, fromZ, toZ, foot;
} gHighFeet[] = {
	{ "e1m0", 1561.0f, 4392.0f, 17121.0f, 19879.0f, -2700.0f },
	{ "e1m0", 7979.0f, 11757.0f, 20304.0f, 24082.0f, -1850.0f },
	{ "e1m2", 33670.0f, 35554.0f, 9542.0f, 13042.0f, -3350.0f },
	{ "e1m2", 325.0f, 3125.0f, 4094.0f, 6088.0f, -3130.0f },
	// the second copy of the brick tower, placed by node 11 of the script
	{ "e1m2", 38072.0f, 40597.0f, 11075.0f, 13047.0f, -3307.0f },
	// one side of this building has no lower part
	{ "e1m2", 29089.0f, 30625.0f, 10173.0f, 11291.0f, -3950.0f },
	{ "e3m0", -38141.0f, -34601.0f, 16485.0f, 20354.0f, -2550.0f },
};

// @Bogus
const SSm2Sky* Sm2_Sky(void)
{
	if (!PLAT_IS_SM2)
		return 0;
	// a level that another level or a restart loads has its name in capitals
	char name[5] = "";
	for (u32 c = 0; c < 4 && G_SAVE_GAME.field_4[c]; c++)
		name[c] = static_cast<char>(G_SAVE_GAME.field_4[c] | 0x20);
	for (u32 i = 0; i < sizeof(gSkies) / sizeof(gSkies[0]); i++)
		if (strcmp(name, gSkies[i].name) == 0)
			return &gSkies[i];
	return 0;
}

// @Bogus
void Sm2_SkyFoot(const SSm2Sky* sky, const f32* axes, SPlatSkyFoot* foot)
{
	const f32 degree = 3.14159265f / 180.0f;
	for (i32 i = 0; i < 3; i++)
	{
		foot->color[0][i] = ((sky->foot >> (16 - 8 * i)) & 0xFF) / 255.0f;
		foot->color[1][i] = ((sky->sun >> (16 - 8 * i)) & 0xFF) / 255.0f;
	}
	const f32 x = (f32)sin(sky->sunAt * degree), z = (f32)cos(sky->sunAt * degree);
	f32 length = 0.0f;
	for (i32 i = 0; i < 3; i++)
	{
		foot->sun[i] = x * axes[i] + z * axes[8 + i];
		length += foot->sun[i] * foot->sun[i];
	}
	length = length > 0.0f ? (f32)sqrt(length) : 1.0f;
	for (i32 i = 0; i < 3; i++)
		foot->sun[i] /= length;
	// the camera matrix has y down
	foot->sun[1] = -foot->sun[1];
	foot->from = (f32)sin(sky->from * degree);
	foot->to = (f32)sin(sky->to * degree);

	// Row 3 is the origin of the world seen from the camera. x and z have the
	// same length in the matrix.
	const f32 size = axes[0] * axes[0] + axes[1] * axes[1] + axes[2] * axes[2];
	foot->numRaised = 0;
	if (!(size > 0.0f))
		return;
	const f32 scale = (f32)sqrt(size);
	for (i32 i = 0; i < 2; i++)
	{
		const f32* axis = axes + 8 * i;
		f32* to = i ? foot->axisZ : foot->axisX;
		to[0] = axis[0] / scale;
		to[1] = -axis[1] / scale;
		to[2] = axis[2] / scale;
		to[3] = -(axes[12] * axis[0] + axes[13] * axis[1] + axes[14] * axis[2]) / size;
	}
	for (u32 i = 0; i < sizeof(gHighFeet) / sizeof(gHighFeet[0]) && foot->numRaised < SPlatSkyFoot::MAX_RAISED; i++)
	{
		if (strcmp(sky->name, gHighFeet[i].name) != 0)
			continue;
		f32* box = foot->raised[foot->numRaised];
		box[0] = gHighFeet[i].fromX;
		box[1] = gHighFeet[i].toX;
		box[2] = gHighFeet[i].fromZ;
		box[3] = gHighFeet[i].toZ;
		// the mist is full 200 below its height
		foot->raisedBy[foot->numRaised++] = sky->mist - gHighFeet[i].foot + 200.0f;
	}
}

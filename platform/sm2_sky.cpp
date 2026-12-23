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
	{ "e1m2", -2600.0f, 0x292248, 0x292248, 0.0f, -3.0f, 6.0f },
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
}

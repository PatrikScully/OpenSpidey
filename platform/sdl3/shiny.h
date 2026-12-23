#pragma once

#ifndef PLAT_SDL3_SHINY_H
#define PLAT_SDL3_SHINY_H

#include "../../src/my_types.h"

// Textures of surfaces that mirror the room, picked by hand. The number is the
// checksum of the texture in the level file.
struct SShiny
{
	u32 checksum;
	f32 shine;	// 0..1
};

// How strong all the reflections are together.
static const f32 SHINY_STRENGTH = 0.65f;

static const SShiny SHINY[] = {
	// polished wood and stone tiles, offices
	{ 0xe0b9c462, 0.55f }, { 0x1f13a6fb, 0.55f }, { 0xdda47cfb, 0.55f }, { 0x3ac188c6, 0.55f },
	{ 0x6d2d492b, 0.55f }, { 0x389b59c4, 0.55f },
	// water
	{ 0xd5cfccf0, 0.80f }, { 0xfc4ca1a8, 0.80f }, { 0x71f19afa, 0.80f }, { 0x9fde0b89, 0.80f },
	{ 0x9fdd7c37, 0.80f },
	// puddles
	{ 0x7a644504, 0.40f }, { 0x16ec0873, 0.40f }, { 0xcf473953, 0.40f }, { 0x7485ad0d, 0.40f },
	// polished metal, labs and the base
	{ 0x7ecc073b, 0.45f }, { 0x23172bfe, 0.45f }, { 0x2317cffe, 0.45f },
	{ 0xc4075664, 0.45f }, { 0xc406b264, 0.45f }, { 0xa05cddea, 0.45f }, { 0x05513b2d, 0.45f },
	{ 0xb8cbca03, 0.45f }, { 0xce68df66, 0.45f }, { 0xdfc42a56, 0.45f }, { 0xdfc4269e, 0.45f },
	{ 0x5eae9d9f, 0.45f }, { 0x11ae723b, 0.45f }, { 0x6fb6b89b, 0.45f }, { 0x4af82a2b, 0.45f },
	{ 0x0a5c07b1, 0.45f }, { 0x6f454d15, 0.45f }, { 0xc4fd1e36, 0.45f },
	// dull metal
	{ 0xc496858d, 0.25f }, { 0x0aaa5d8b, 0.25f }, { 0x66438ef6, 0.25f }, { 0x32a7e4a8, 0.25f },
	{ 0x26a39444, 0.25f }, { 0x24201e6b, 0.25f }, { 0x6fd52361, 0.25f },
};

static f32 Shiny_Find(u32 checksum)
{
	for (u32 i = 0; i < sizeof(SHINY) / sizeof(SHINY[0]); i++)
		if (SHINY[i].checksum == checksum)
			return SHINY[i].shine * SHINY_STRENGTH;
	return 0.0f;
}

#endif

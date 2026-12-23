#include "sm2_panel.h"
#include "sm2_e3m0hud.h"
#include "sm2_sandman.h"

#include <cstdio>
#include <cstring>

#include "../src/bit.h"
#include "../src/panel.h"
#include "../src/ps2funcs.h"
#include "../src/spidey.h"
#include "../src/texture.h"

// @Ok
void Sm2_PanelDisplay(void)
{
	CPlayer* player = G_MECHLIST_PLAYER;
	if (!player || player->field_E18 || player->field_1AC)
		return;
	Sm2_DrawSignalBar();
	Sm2_DrawSandmanPanel();
}

// @Ok
void Sm2_DrawPanelFrame(i32 index, i32 x, i32 y, f32 depth)
{
	SAnimFrame* frame = &(*reinterpret_cast<SAnimFrame**>(0x0060F758))[index];
	POLY_FT4* poly = reinterpret_cast<POLY_FT4*>(Panel_DrawTexturedPoly(frame->pTexture, 0));
	if (!poly)
		return;
	// the pictures are the PC ones, twice the size of those on the disc
	Panel_SetStretchedScreenCoords(x - ((6554 * frame->OffX) >> 13), y - frame->OffY / 2,
			poly, frame, frame->Width / 2, frame->Height / 2);
	Panel_DrawIcon(poly, frame->pTexture, depth);
}

const u32 EXE_START = 0x80010000;
const u32 EXE_HEADER_SIZE = 0x800;

// @Bogus
static i32 readExe(FILE* file, u32 address, void* out, i32 size)
{
	return address >= EXE_START
			&& fseek(file, address - EXE_START + EXE_HEADER_SIZE, SEEK_SET) == 0
			&& fread(out, 1, size, file) == static_cast<size_t>(size);
}

// @Bogus
const char* Sm2_ExeText(u32 address, char* out, i32 size)
{
	out[0] = 0;
	FILE* file = fopen("SLES_036.23", "rb");
	if (!file)
		return out;
	u32 text;
	if (readExe(file, address, &text, sizeof(text)) && readExe(file, text, out, size - 1))
		out[size - 1] = 0;
	else
		out[0] = 0;
	fclose(file);
	return out;
}

// The bridge of e1m2 has towers, cables and hangers, but no road. The disc has
// none: on the PS1 everything below the cables is dark. This road is our own
// addition. SPIDEY_BRIDGE_ROAD=0 leaves it out.
//
// It is only a picture. Nothing can stand on it or hit it, and a player who
// falls goes through it to the planes that end the level: y -2836 for nodes 199
// to 202 of the script, y -1937 for node 246 further east.

#include "sm2_bridge.h"
#include "game_id.h"
#include "sm2_sky.h"
#include "../src/dcmodel.h"
#include "../src/ps2m3d.h"
#include "../src/spool.h"
#include "../src/texture.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

// Measured in e1m2_o.psx and e1m2_t.trg. u is the way from the middle of the
// bridge along x, d from the middle line along z. y points down.
static const f32 MIDDLE_X = 22277.0f, MIDDLE_Z = 8401.0f;
static const f32 HANGER_STEP = 973.33f;		// between two hangers
static const f32 TOWER_FROM = 3050.0f, TOWER_TO = 4051.0f;
static const f32 BEND_END = 6750.0f, ROAD_END = 11351.0f;

// Textures of the level that the roofs, walls and railings use too.
enum { ROOF, CONCRETE, STEEL, SHEET, RAILING, TEXTURES };
static const u32 gChecksums[TEXTURES] = { 0x10AD99DB, 0x0F5E8617, 0x217F4747, 0x291E4301, 0x86ABE6EC };

struct SRoadPoint
{
	f32 x, y, z, u, v;
	u8 light;
};

struct SRoadPiece
{
	SModel model;
	DCModelData data;
	i32 texture;
	std::vector<DCVert> verts;
	std::vector<DCFace> faces;
};

static std::vector<SRoadPiece> gPieces;
static u32 gLight[256];

static f32 ease(f32 from, f32 to, f32 x)
{
	x = (x - from) / (to - from);
	x = x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x;
	return x * x * (3.0f - 2.0f * x);
}

// The road is level between the towers. The hangers end at -3447 beside a tower
// and at -3251 in the middle, always inside the beam at the side of the road.
static f32 roadHeight(f32 u)
{
	// behind the towers it goes down into the mist, which is full at -2400
	const f32 down = u > TOWER_TO ? 1300.0f * powf((u - TOWER_TO) / (ROAD_END - TOWER_TO), 1.6f) : 0.0f;
	return -3435.0f + down;
}

static void addQuad(i32 texture, const SRoadPoint* p, f32 outY, f32 outZ)
{
	SRoadPiece* piece = 0;
	for (u32 i = 0; i < gPieces.size(); i++)
		if (gPieces[i].texture == texture && gPieces[i].faces.size() < 60)
			piece = &gPieces[i];
	if (!piece)
	{
		gPieces.push_back(SRoadPiece());
		piece = &gPieces.back();
		piece->texture = texture;
	}
	// the renderer wants the corners in rows, and the front where the product
	// of the two edges points away from the viewer
	const f32 a[3] = { p[1].x - p[0].x, p[1].y - p[0].y, p[1].z - p[0].z };
	const f32 b[3] = { p[2].x - p[0].x, p[2].y - p[0].y, p[2].z - p[0].z };
	const bool turn = (a[2] * b[0] - a[0] * b[2]) * outY + (a[0] * b[1] - a[1] * b[0]) * outZ > 0.0f;
	DCFace face;
	memset(&face, 0, sizeof(face));
	face.mFlags = 0x883;
	for (i32 i = 0; i < 4; i++)
	{
		const SRoadPoint& from = p[turn ? (i & 1) * 2 + (i >> 1) : i];
		DCVert vert;
		vert.x = from.x;
		vert.y = from.y;
		vert.z = from.z;
		vert.mFlags = 0;
		face.mVertIndex[i] = static_cast<u8>(piece->verts.size());
		face.mVertSlot[i] = static_cast<u16>(piece->verts.size());
		(i < 3 ? face.mColor[i] : face.mColorExtra) = from.light;
		face.mU[i] = from.u;
		face.mV[i] = from.v;
		piece->verts.push_back(vert);
	}
	piece->faces.push_back(face);
}

// One long strip of the profile. d is the way from the middle line at the bridge
// and on the narrow road far behind the towers, y is from the road down.
struct SStrip
{
	i32 texture;
	f32 d0, far0, y0, d1, far1, y1;
	f32 outY, outZ;
	f32 tile;		// size of the texture in the level
	u8 light0, light1;
	u8 dash;		// light of the marks of a lane, 0 for none
};

static const SStrip gStrips[] = {
	// between the two roads, with the middle row of hangers
	{ CONCRETE, 0, 0, -45, 480, 110, -45, -1, 0, 256, 44, 52, 0 },
	{ CONCRETE, 480, 110, -45, 480, 110, 0, 0, 1, 256, 40, 26, 0 },
	{ ROOF, 480, 110, 0, 510, 130, 0, -1, 0, 256, 26, 30, 0 },
	{ ROOF, 510, 130, 0, 538, 156, 0, -1, 0, 256, 190, 190, 0 },
	{ ROOF, 538, 156, 0, 1008, 610, 0, -1, 0, 256, 34, 26, 0 },
	{ ROOF, 1008, 610, 0, 1034, 634, 0, -1, 0, 256, 26, 26, 170 },
	{ ROOF, 1034, 634, 0, 1482, 1088, 0, -1, 0, 256, 26, 26, 0 },
	{ ROOF, 1482, 1088, 0, 1508, 1112, 0, -1, 0, 256, 26, 26, 170 },
	{ ROOF, 1508, 1112, 0, 1962, 1560, 0, -1, 0, 256, 26, 34, 0 },
	{ ROOF, 1962, 1560, 0, 1990, 1584, 0, -1, 0, 256, 190, 190, 0 },
	{ ROOF, 1990, 1584, 0, 2020, 1600, 0, -1, 0, 256, 30, 26, 0 },
	// the walk at the side
	{ CONCRETE, 2020, 1600, 0, 2020, 1600, -30, 0, -1, 256, 30, 40, 0 },
	{ CONCRETE, 2020, 1600, -30, 2420, 1610, -30, -1, 0, 256, 48, 48, 0 },
	// the beam that carries the road, the outer hangers end in it
	{ STEEL, 2420, 1610, -30, 2420, 1610, -75, 0, -1, 256, 36, 48, 0 },
	{ STEEL, 2420, 1610, -75, 2590, 1745, -75, -1, 0, 256, 60, 60, 0 },
	{ STEEL, 2590, 1745, -75, 2590, 1745, 200, 0, 1, 256, 64, 30, 0 },
	// The depth inside a face is only right at its corners. One wide face from
	// side to side lets the edge of the middle strip shine through.
	{ SHEET, 2590, 1745, 200, 2072, 1396, 200, 1, 0, 256, 16, 15, 0 },
	{ SHEET, 2072, 1396, 200, 1554, 1047, 200, 1, 0, 256, 15, 14, 0 },
	{ SHEET, 1554, 1047, 200, 1036, 698, 200, 1, 0, 256, 14, 12, 0 },
	{ SHEET, 1036, 698, 200, 518, 349, 200, 1, 0, 256, 12, 11, 0 },
	{ SHEET, 518, 349, 200, 0, 0, 200, 1, 0, 256, 11, 10, 0 },
	{ RAILING, 2432, 1622, -75, 2432, 1622, -195, 0, -1, 120, 60, 80, 0 },
	{ RAILING, 2432, 1622, -75, 2432, 1622, -195, 0, 1, 120, 60, 80, 0 },
};

// The buildings in the east leave less room than the bridge needs, so the two
// roads come together behind the towers. The walk and the beam end inside the
// tower and come out nearer to the road.
static f32 stripAt(f32 u, f32 d, f32 far)
{
	const f32 out = d > 2020.0f ? 2020.0f + (d - 2020.0f) * 0.35f : d;
	const f32 inTower = ease(TOWER_FROM + 100.0f, TOWER_TO - 100.0f, u);
	d += (out - d) * inTower;
	return d + (far - d) * ease(TOWER_TO, BEND_END, u);
}

static void build(void)
{
	std::vector<f32> ends;
	const f32 step = HANGER_STEP * 0.5f;
	for (i32 i = 0; i <= 6; i++)
		ends.push_back(step * i);
	ends.push_back(TOWER_FROM);
	ends.push_back(3600.0f);
	ends.push_back(TOWER_TO);
	while (ends.back() < ROAD_END - 1.0f)
		ends.push_back(ends.back() + step);

	// every second length has the marks of the lanes. The bend behind the
	// towers is cut finer, or its lines have corners.
	std::vector<f32> cuts;
	std::vector<bool> marks;
	for (u32 e = 0; e + 1 < ends.size(); e++)
	{
		const i32 parts = ends[e] >= TOWER_TO && ends[e] < BEND_END ? 4 : 1;
		for (i32 i = 0; i < parts; i++)
		{
			cuts.push_back(ends[e] + (ends[e + 1] - ends[e]) * i / parts);
			marks.push_back(e % 2 == 0);
		}
	}
	cuts.push_back(ends.back());

	for (u32 s = 0; s < sizeof(gStrips) / sizeof(gStrips[0]); s++)
	{
		const SStrip& strip = gStrips[s];
		for (u32 c = 0; c + 1 < cuts.size(); c++)
			for (i32 part = 0; part < 4; part++)
			{
				const f32 sideX = part & 1 ? 1.0f : -1.0f, sideZ = part & 2 ? 1.0f : -1.0f;
				SRoadPoint p[4];
				for (i32 i = 0; i < 4; i++)
				{
					const f32 u = cuts[c + (i >> 1)];
					const f32 d = i & 1 ? stripAt(u, strip.d1, strip.far1) : stripAt(u, strip.d0, strip.far0);
					const f32 down = i & 1 ? strip.y1 : strip.y0;
					p[i].x = sideX * u;
					p[i].y = roadHeight(u) + down;
					p[i].z = sideZ * d;
					// steel and railing are made of whole panels
					const f32 length = strip.tile == 256.0f ? HANGER_STEP * 0.25f : HANGER_STEP * 0.125f;
					p[i].u = u / length;
					p[i].v = strip.outZ != 0.0f ? (i & 1 ? 0.02f : 0.98f) : d / strip.tile;
					if (strip.texture == STEEL && strip.outZ > 0.0f)
						p[i].v = 1.0f - p[i].v;
					i32 light = i & 1 ? strip.light1 : strip.light0;
					if (strip.dash && marks[c])
						light = strip.dash;
					// the arches of the towers keep the light away
					if (u >= TOWER_FROM && u <= TOWER_TO)
						light = light * 6 / 10;
					p[i].light = static_cast<u8>(light);
				}
				addQuad(strip.texture, p, strip.outY, strip.outZ * sideZ);
			}
	}

	// the cold light of the towers, r is the low byte
	for (i32 i = 0; i < 256; i++)
		gLight[i] = (i * 72 / 100) | (i * 86 / 100) << 8 | i << 16;

	for (u32 i = 0; i < gPieces.size(); i++)
	{
		SRoadPiece& piece = gPieces[i];
		memset(&piece.model, 0, sizeof(piece.model));
		memset(&piece.data, 0, sizeof(piece.data));
		piece.model.NumVertices = static_cast<u16>(piece.verts.size());
		piece.model.NumFaces = static_cast<u16>(piece.faces.size());
		piece.data.pVertices = &piece.verts[0];
		piece.data.pFaces = &piece.faces[0];
		piece.data.mVertexCount = piece.data.mNumVertices = piece.model.NumVertices;
		piece.data.mNumFaces = piece.model.NumFaces;
	}
}

// @Bogus
void Sm2_DrawBridgeRoad(void)
{
	static i32 on = -1;
	if (on < 0)
	{
		const char* road = getenv("SPIDEY_BRIDGE_ROAD");
		const char* fullMap = getenv("SPIDEY_FULL_MAP");
		on = (!road || atoi(road) != 0) && (!fullMap || atoi(fullMap) != 0);
	}
	const SSm2Sky* sky = on ? Sm2_Sky() : 0;
	if (!sky || strcmp(sky->name, "e1m2") != 0)
		return;
	if (gPieces.empty())
		build();

	// the level is loaded again after a fall, so look the textures up each time
	u16 textures[TEXTURES];
	for (i32 i = 0; i < TEXTURES; i++)
	{
		const Texture* texture = Spool_FindTextureEntry(gChecksums[i]);
		if (!texture)
			return;
		textures[i] = texture->clut;
	}
	for (u32 i = 0; i < gPieces.size(); i++)
	{
		SRoadPiece& piece = gPieces[i];
		for (u32 f = 0; f < piece.faces.size(); f++)
			piece.faces[f].mTexIndex = textures[piece.texture];
		M3d_RenderScenery(&piece.model, &piece.data, gLight, MIDDLE_X, 0.0f, MIDDLE_Z);
	}
}

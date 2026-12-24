// The bridge of e1m2 has towers, cables and hangers, but no road. The disc has
// none: on the PS1 everything below the cables is dark. This road is our own
// addition. SPIDEY_BRIDGE_ROAD=0 leaves it out.
//
// It is solid: Sm2_BridgeLine answers the line tests of the game with the same
// shape. Behind the towers the road goes down into the mist, and there it meets
// the planes that end the level: y -2836 for nodes 199 to 202 of the script,
// y -1937 for node 246 further east.

#include "sm2_bridge.h"
#include "game_id.h"
#include "sm2_sky.h"
#include "../src/dcmodel.h"
#include "../src/m3dcolij.h"
#include "../src/ps2m3d.h"
#include "../src/spool.h"
#include "../src/texture.h"
#include <math.h>
#include <new>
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

// Two triangles for every quad, sorted by the length of road they belong to.
struct SRoadTriangle
{
	f32 corner[3], a[3], b[3];	// one corner and the two edges from it
	SVECTOR normal;
};

struct SRoadCell
{
	f32 fromX, toX, fromY, toY;
	std::vector<SRoadTriangle> triangles;
};

static std::vector<SRoadCell> gCells;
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

static void addTriangle(SRoadCell& cell, const SRoadPoint& p0, const SRoadPoint& p1, const SRoadPoint& p2, f32 outY, f32 outZ)
{
	const SRoadPoint* p[3] = { &p0, &p1, &p2 };
	for (i32 i = 0; i < 3; i++)
	{
		cell.fromX = fminf(cell.fromX, p[i]->x);
		cell.toX = fmaxf(cell.toX, p[i]->x);
		cell.fromY = fminf(cell.fromY, p[i]->y);
		cell.toY = fmaxf(cell.toY, p[i]->y);
	}
	SRoadTriangle t;
	t.corner[0] = p0.x; t.corner[1] = p0.y; t.corner[2] = p0.z;
	t.a[0] = p1.x - p0.x; t.a[1] = p1.y - p0.y; t.a[2] = p1.z - p0.z;
	t.b[0] = p2.x - p0.x; t.b[1] = p2.y - p0.y; t.b[2] = p2.z - p0.z;
	f32 n[3] = { t.a[1] * t.b[2] - t.a[2] * t.b[1], t.a[2] * t.b[0] - t.a[0] * t.b[2], t.a[0] * t.b[1] - t.a[1] * t.b[0] };
	f32 length = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
	if (length < 1.0f)
		return;
	if (n[1] * outY + n[2] * outZ < 0.0f)
		length = -length;
	t.normal.vx = static_cast<i16>(n[0] / length * 4096.0f);
	t.normal.vy = static_cast<i16>(n[1] / length * 4096.0f);
	t.normal.vz = static_cast<i16>(n[2] / length * 4096.0f);
	t.normal.pad = 0;
	cell.triangles.push_back(t);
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

	SRoadCell empty;
	empty.fromX = empty.fromY = 1.0e9f;
	empty.toX = empty.toY = -1.0e9f;
	gCells.assign((cuts.size() - 1) * 2, empty);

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
				SRoadCell& cell = gCells[c * 2 + (part & 1)];
				addTriangle(cell, p[0], p[1], p[2], strip.outY, strip.outZ * sideZ);
				addTriangle(cell, p[1], p[3], p[2], strip.outY, strip.outZ * sideZ);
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

static bool hasRoad(void)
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
		return false;
	if (gPieces.empty())
		build();
	return true;
}

// @Bogus
void Sm2_BridgeLine(SLineInfo* line)
{
	// what the roofs of the level have: no trigger, and the camera stops at it
	static u32 face[16] = { 0, 0, 0, 0x100000 };
	static CItem* item = 0;
	static SVECTOR normal;

	if (!line->Length || (face[3] & G_M3DCOLIJ_ONE_MASK) || (face[3] | G_M3DCOLIJ_ZERO_MASK) != 0xFFFFFFFF)
		return;
	if (!G_ENVIRO_LIST || !hasRoad())
		return;

	const f32 from[3] = { line->StartCoords.vx / 4096.0f - MIDDLE_X, line->StartCoords.vy / 4096.0f, line->StartCoords.vz / 4096.0f - MIDDLE_Z };
	const f32 way[3] = { (line->EndCoords.vx - line->StartCoords.vx) / 4096.0f, (line->EndCoords.vy - line->StartCoords.vy) / 4096.0f,
		(line->EndCoords.vz - line->StartCoords.vz) / 4096.0f };
	const f32 lowX = fminf(from[0], from[0] + way[0]), highX = fmaxf(from[0], from[0] + way[0]);
	const f32 lowY = fminf(from[1], from[1] + way[1]), highY = fmaxf(from[1], from[1] + way[1]);

	const SRoadTriangle* hit = 0;
	f32 best = 1.0f;
	for (u32 c = 0; c < gCells.size(); c++)
	{
		const SRoadCell& cell = gCells[c];
		if (highX < cell.fromX || lowX > cell.toX || highY < cell.fromY || lowY > cell.toY)
			continue;
		for (u32 i = 0; i < cell.triangles.size(); i++)
		{
			const SRoadTriangle& t = cell.triangles[i];
			// only from the front, like the faces of the level
			if (way[0] * t.normal.vx + way[1] * t.normal.vy + way[2] * t.normal.vz >= 0.0f)
				continue;
			const f32 p[3] = { way[1] * t.b[2] - way[2] * t.b[1], way[2] * t.b[0] - way[0] * t.b[2], way[0] * t.b[1] - way[1] * t.b[0] };
			const f32 det = t.a[0] * p[0] + t.a[1] * p[1] + t.a[2] * p[2];
			if (det == 0.0f)
				continue;
			const f32 s[3] = { from[0] - t.corner[0], from[1] - t.corner[1], from[2] - t.corner[2] };
			const f32 u = (s[0] * p[0] + s[1] * p[1] + s[2] * p[2]) / det;
			const f32 q[3] = { s[1] * t.a[2] - s[2] * t.a[1], s[2] * t.a[0] - s[0] * t.a[2], s[0] * t.a[1] - s[1] * t.a[0] };
			const f32 v = (way[0] * q[0] + way[1] * q[1] + way[2] * q[2]) / det;
			const f32 at = (t.b[0] * q[0] + t.b[1] * q[1] + t.b[2] * q[2]) / det;
			// a bit over the edge, so that nothing slips between two triangles
			if (u < -0.0005f || v < -0.0005f || u + v > 1.0005f || at < 0.0f || at > best)
				continue;
			best = at;
			hit = &t;
		}
	}
	const i32 distance = static_cast<i32>(best * line->Length);
	if (!hit || distance >= line->Distance)
		return;

	// The game asks the item for its model and region, so it borrows those of
	// a part of the level.
	if (!item)	// not on the heap of the game, which is emptied between levels
		item = ::new (calloc(1, sizeof(CItem))) CItem;
	item->mFlags = 0;
	item->mRegion = G_ENVIRO_LIST->mRegion;
	item->mModel = G_ENVIRO_LIST->mModel;
	item->mPos.vx = static_cast<i32>(MIDDLE_X) << 12;
	item->mPos.vy = static_cast<i32>(roadHeight(0.0f)) << 12;
	item->mPos.vz = static_cast<i32>(MIDDLE_Z) << 12;
	normal = hit->normal;
	line->pItem = item;
	line->pFace = face;
	line->Model = item->mModel;
	line->Distance = distance;
	line->Position.vx = line->StartCoords.vx + static_cast<i32>(best * way[0] * 4096.0f);
	line->Position.vy = line->StartCoords.vy + static_cast<i32>(best * way[1] * 4096.0f);
	line->Position.vz = line->StartCoords.vz + static_cast<i32>(best * way[2] * 4096.0f);
	G_CURRENT_COLIJ_VECTOR = &normal;
}

// @Bogus
void Sm2_DrawBridgeRoad(void)
{
	if (!hasRoad())
		return;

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

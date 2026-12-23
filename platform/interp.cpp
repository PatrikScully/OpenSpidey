// See interp.h.

#include "interp.h"
#include "plat.h"
#include "exemem.h"

#include "../src/bit.h"
#include "../src/bit2.h"
#include "../src/weapons.h"
#include "../src/camera.h"
#include "../src/spidey.h"
#include "../src/baddy.h"
#include "../src/DXsound.h"
#include "../src/utils.h"
#include "../src/mem.h"
#include "../src/ob.h"
#include "../src/screen.h"
#include "../src/powerup.h"
#include "../src/bullet.h"
#include "../src/ps2m3d.h"

extern f32 gFlHudOffset;

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

i32 gInterpPass;
u32 gInterpCount[3];

static u32 gStep;			// logic steps in this level
static u32 gLastFull;		// step of the last normal picture, 0 for none
static i32 gHalfAllowed;	// steps to wait before the next half picture
static i32 gLate;
// steps until the next try, and the ones since the last late step
static i32 gPause = 60, gGoodSteps;

// SPIDEY_TRACE_FPS: when the parts of this step began, in milliseconds
static u32 gPartAt[3];
static bool tracing(void)
{
	static const bool on = getenv("SPIDEY_TRACE_FPS") != 0;
	return on;
}
static bool gDrewHalf;
static f32 gCameraFraction[3];
static bool gCameraBlends;

static bool wanted(void)
{
	static i32 on = -1;
	if (on < 0)
	{
		const char* fps = getenv("SPIDEY_FPS");
		on = !fps || atoi(fps) >= 60;
	}
	return on != 0;
}

static bool gInLevel;
bool Interp_FixedStep(void)
{
	static i32 on = -1;
	if (on < 0)
		on = getenv("SPIDEY_FIXED_STEP") ? 1 : 0;
	return on != 0 && gInLevel;
}

void Interp_LevelEnd(void)
{
	// the test mode counted without the timer, which must not wait for that
	extern f64 gTimerVblankRelated;
	if (Interp_FixedStep())
		gTimerVblankRelated = G_VBLANKS;
	gInLevel = false;
	gLastFull = 0;
}

u32 Interp_InputTicks(u32 now)
{
	return Interp_FixedStep() ? gStep * 100 / 3 : now;
}

bool Interp_ShotWanted(void)
{
	static const char* steps = getenv("SPIDEY_SHOT_STEPS");
	if (!steps || !gInLevel)
		return false;
	for (const char* s = steps; s; s = strchr(s, ','))
	{
		if (*s == ',')
			s++;
		if ((u32)atoi(s) == gStep)
			return true;
	}
	return false;
}

// ------------------------------------------------------------ kept matrices

struct SKept
{
	const void* object;
	i32 part;
	u32 step;
	f32 m[16];
};
enum { KEPT = 1 << 15 };
static SKept gKept[KEPT];
static i32 gKeptUsed;

static SKept* findKept(const void* object, i32 part, bool add)
{
	u32 at = ((u32)(size_t)object / 8 * 2654435761u + (u32)part * 40503u) >> 7;
	for (;; at++)
	{
		SKept* k = &gKept[at & (KEPT - 1)];
		if (k->object == object && k->part == part)
			return k;
		if (k->object)
			continue;
		if (!add)
			return 0;
		gKeptUsed++;
		k->object = object;
		k->part = part;
		k->step = 0;
		return k;
	}
}

static f32 rowDot(const f32* a, const f32* b)
{
	return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

// The sum of the cosines between the rows, 3 is no turn at all.
static f32 rowTrace(const f32* a, const f32* b)
{
	f32 trace = 0.0f;
	for (i32 r = 0; r < 3; r++)
	{
		f32 len = sqrtf(rowDot(a + 4 * r, a + 4 * r) * rowDot(b + 4 * r, b + 4 * r));
		if (len > 0.0f)
			trace += rowDot(a + 4 * r, b + 4 * r) / len;
	}
	return trace;
}

// More than this in one step is a jump to another place, not a movement.
static const f32 FAR_MOVE = 500.0f;

static bool sameMove(const f32* a, const f32* b)
{
	f32 d[3] = { b[12] - a[12], b[13] - a[13], b[14] - a[14] };
	if (rowDot(d, d) > FAR_MOVE * FAR_MOVE)
		return false;
	// a turn of more than about 100 degrees
	return rowTrace(a, b) > 0.65f;
}

// The rotation of three rows as a quaternion. False for a mirrored matrix.
static bool toTurn(f32* q, const f32* m)
{
	f32 r[3][3];
	for (i32 i = 0; i < 3; i++)
	{
		f32 len = sqrtf(rowDot(m + 4 * i, m + 4 * i));
		if (len < 0.0001f)
			return false;
		for (i32 n = 0; n < 3; n++)
			r[i][n] = m[4 * i + n] / len;
	}
	f32 size = r[0][0] * (r[1][1] * r[2][2] - r[1][2] * r[2][1]) - r[0][1] * (r[1][0] * r[2][2] - r[1][2] * r[2][0])
		+ r[0][2] * (r[1][0] * r[2][1] - r[1][1] * r[2][0]);
	if (size < 0.9f)
		return false;
	f32 trace = r[0][0] + r[1][1] + r[2][2];
	if (trace > 0.0f)
	{
		f32 s = 2.0f * sqrtf(trace + 1.0f);
		q[3] = 0.25f * s;
		q[0] = (r[1][2] - r[2][1]) / s;
		q[1] = (r[2][0] - r[0][2]) / s;
		q[2] = (r[0][1] - r[1][0]) / s;
		return true;
	}
	i32 i = r[1][1] > r[0][0] ? 1 : 0;
	if (r[2][2] > r[i][i])
		i = 2;
	i32 j = (i + 1) % 3, k = (i + 2) % 3;
	f32 s = 1.0f + r[i][i] - r[j][j] - r[k][k];
	if (s <= 0.0001f)
		return false;
	s = 2.0f * sqrtf(s);
	q[i] = 0.25f * s;
	q[3] = (r[j][k] - r[k][j]) / s;
	q[j] = (r[i][j] + r[j][i]) / s;
	q[k] = (r[i][k] + r[k][i]) / s;
	return true;
}

// Halfway of a big turn. The mean of the rows would make the thing flat.
static bool halfTurn(f32* m, const f32* old)
{
	f32 a[4], b[4], q[4], len = 0.0f, same = 0.0f;
	if (!toTurn(a, m) || !toTurn(b, old))
		return false;
	for (i32 n = 0; n < 4; n++)
		same += a[n] * b[n];
	for (i32 n = 0; n < 4; n++)
	{
		q[n] = same < 0.0f ? a[n] - b[n] : a[n] + b[n];
		len += q[n] * q[n];
	}
	len = sqrtf(len);
	for (i32 n = 0; n < 4; n++)
		q[n] /= len;
	const f32 x = q[0], y = q[1], z = q[2], w = q[3];
	const f32 r[3][3] = {
		{ 1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w) },
		{ 2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w) },
		{ 2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y) },
	};
	for (i32 i = 0; i < 3; i++)
	{
		f32 size = 0.5f * (sqrtf(rowDot(m + 4 * i, m + 4 * i)) + sqrtf(rowDot(old + 4 * i, old + 4 * i)));
		for (i32 n = 0; n < 3; n++)
			m[4 * i + n] = r[i][n] * size;
	}
	return true;
}

static void halfway(f32* m, const f32* old)
{
	// more than about 40 degrees
	bool turned = rowTrace(m, old) < 2.5f && halfTurn(m, old);
	for (i32 r = 0; r < 3 && !turned; r++)
	{
		f32 want = 0.5f * (sqrtf(rowDot(m + 4 * r, m + 4 * r)) + sqrtf(rowDot(old + 4 * r, old + 4 * r)));
		for (i32 n = 0; n < 3; n++)
			m[4 * r + n] = 0.5f * (m[4 * r + n] + old[4 * r + n]);
		// the middle of two turned rows is too short
		f32 got = sqrtf(rowDot(m + 4 * r, m + 4 * r));
		if (got > 0.0001f)
			for (i32 n = 0; n < 3; n++)
				m[4 * r + n] *= want / got;
	}
	for (i32 n = 12; n < 15; n++)
		m[n] = 0.5f * (m[n] + old[n]);
}

static bool gItemBlends;

void Interp_Item(const void* item, f32* m, bool apply)
{
	gItemBlends = false;
	if (!wanted())
		return;
	if (!Interp_Half())
	{
		SKept* k = findKept(item, -1, true);
		memcpy(k->m, m, sizeof(k->m));
		k->step = gStep;
		return;
	}
	if (!gCameraBlends)
		return;
	SKept* k = findKept(item, -1, false);
	if (!k || k->step != gLastFull)
		return;
	if (!sameMove(k->m, m))
	{
		gInterpCount[2]++;
		return;
	}
	gItemBlends = true;
	if (apply && memcmp(k->m, m, sizeof(k->m)) != 0)
		halfway(m, k->m);
}

void Interp_Part(const void* item, i32 part, f32* m)
{
	if (!wanted())
		return;
	if (!Interp_Half())
	{
		SKept* k = findKept(item, part, true);
		memcpy(k->m, m, sizeof(k->m));
		k->step = gStep;
		return;
	}
	SKept* k = gItemBlends ? findKept(item, part, false) : 0;
	if (k && k->step == gLastFull)
		halfway(m, k->m);
}

// ------------------------------------------------------------------- camera

// What the last normal picture used. The game writes a few more matrices after
// the camera, so the half picture puts all of this memory back.
struct SCameraMemory
{
	u8 bytes[2 * sizeof(SCamera) + 0x40];
};
static SCameraMemory gCameraNow;
static SCamera gCameraKept;
static u16 gZoomKept, gZoomNow;

// The game keeps the camera in whole units and its turn in steps of 1/4096. On
// a big display one such step is up to eight pixels, so the picture shook when
// the camera moved slowly. This keeps the same camera in fractions, only for
// the picture. The rows are like SCamera::Transform, the columns are the axes.
struct SView
{
	bool good;
	f32 r[3][3];
	f32 at[3];
};
static SView gViewNow, gViewKept;
static bool gViewFollows;

static void viewTurn(f32* q, const CQuat& in)
{
	f32 len = sqrtf((f32)in.x * in.x + (f32)in.y * in.y + (f32)in.z * in.z + (f32)in.w * in.w);
	if (len < 1.0f)
	{
		q[0] = q[1] = q[2] = 0.0f;
		q[3] = 1.0f;
		return;
	}
	q[0] = in.x / len;
	q[1] = in.y / len;
	q[2] = in.z / len;
	q[3] = in.w / len;
}

// same formula as QToM
static void viewRows(f32 r[3][3], const f32* q)
{
	const f32 x = q[0], y = q[1], z = q[2], w = q[3];
	r[0][0] = 1 - 2 * (y * y + z * z); r[0][1] = 2 * (x * y + z * w); r[0][2] = 2 * (x * z - y * w);
	r[1][0] = 2 * (x * y - z * w); r[1][1] = 1 - 2 * (x * x + z * z); r[1][2] = 2 * (y * z + x * w);
	r[2][0] = 2 * (x * z + y * w); r[2][1] = 2 * (y * z - x * w); r[2][2] = 1 - 2 * (x * x + y * y);
}

// The angle between two small turns, in radians.
static f32 viewAngle(const f32* a, const f32* b)
{
	f32 same = 0.0f, dist = 0.0f;
	for (i32 n = 0; n < 4; n++)
		same += a[n] * b[n];
	for (i32 n = 0; n < 4; n++)
	{
		f32 d = same < 0.0f ? a[n] + b[n] : a[n] - b[n];
		dist += d * d;
	}
	return 2.0f * sqrtf(dist);
}

// q goes the given part of the way to the other turn
static void viewToward(f32* q, const f32* to, f32 part)
{
	f32 same = 0.0f, len = 0.0f, a = 1.0f - part, b = part;
	for (i32 n = 0; n < 4; n++)
		same += q[n] * to[n];
	f32 side = same < 0.0f ? -1.0f : 1.0f;
	same *= side;
	if (same < 0.999f)
	{
		f32 angle = acosf(same);
		a = sinf(angle * a) / sinf(angle);
		b = sinf(angle * b) / sinf(angle);
	}
	for (i32 n = 0; n < 4; n++)
	{
		q[n] = a * q[n] + b * side * to[n];
		len += q[n] * q[n];
	}
	len = sqrtf(len);
	for (i32 n = 0; n < 4; n++)
		q[n] /= len;
}

// Where CCamera::CM_Normal wants to look, from the same values.
static bool viewWanted(f32* q, CCamera* cam)
{
	const f32 pitch = atan2f(-(f32)cam->GetCamYDistance(), (f32)cam->GetCamXZDistance());
	const f32 yaw = (cam->field_236 & 0xFFF) * (6.2831853f / 4096.0f);
	const f32 s = sinf(pitch), c = cosf(pitch), sy = sinf(yaw), cy = cosf(yaw);
	const f32 up[3] = { sy * s, c, cy * s }, back[3] = { -sy * c, s, -cy * c };
	f32 m[12] = { 0.0f };
	for (i32 n = 0; n < 3; n++)
	{
		i32 i = (n + 1) % 3, k = (n + 2) % 3;
		m[4 * n] = up[i] * back[k] - up[k] * back[i];
		m[4 * n + 1] = up[n];
		m[4 * n + 2] = back[n];
	}
	return toTurn(q, m);
}

void Interp_FollowCamera(CCamera* cam, const CVector& offset)
{
	static f32 turn[4], distance;
	f32 have[4];
	viewTurn(have, cam->field_1E4);
	const i32* pos = &cam->mPos.vx;
	SView* v = &gViewNow;
	for (i32 n = 0; n < 3; n++)
		v->at[n] = pos[n] / 4096.0f;

	bool follow = cam->mCameraMode == CAMERAMODE_DEMO && cam->field_100 && !cam->field_234 && !cam->field_238;
	if (follow && gViewFollows)
	{
		f32 want[4], whole[4];
		viewTurn(whole, cam->field_1F4);
		if (!viewWanted(want, cam) || viewAngle(want, whole) > 0.02f)
			memcpy(want, whole, sizeof(want));
		// like MoveToDesiredPos, but never far from what the game has
		viewToward(turn, want, 1023.0f / 4096.0f);
		f32 away = viewAngle(turn, have);
		const f32 AWAY = 0.02f;
		if (away > 0.2f)
			memcpy(turn, have, sizeof(turn));
		else if (away > AWAY)
			viewToward(turn, have, 1.0f - AWAY / away);
		distance += (cam->field_1D0 - distance) * 0.35f;
		if (distance > cam->field_1D0 + 3.0f)
			distance = cam->field_1D0 + 3.0f;
		if (distance < cam->field_1D0 - 3.0f)
			distance = cam->field_1D0 - 3.0f;
	}
	else
	{
		memcpy(turn, have, sizeof(turn));
		distance = (f32)cam->field_1D0;
	}
	gViewFollows = follow;

	f32 smooth[3][3], whole[3][3], shaken[3][3], q[4];
	viewRows(smooth, turn);
	if (follow)
	{
		const i32* tripod = &cam->field_104.vx;
		const i32* add = &offset.vx;
		f32 at[3], away = 0.0f;
		for (i32 n = 0; n < 3; n++)
		{
			at[n] = tripod[n] / 4096.0f + add[n] / 4096.0f - smooth[n][2] * distance;
			away += (at[n] - v->at[n]) * (at[n] - v->at[n]);
		}
		if (away < 24.0f * 24.0f)
			memcpy(v->at, at, sizeof(at));
		else
			gViewFollows = false;
	}
	// field_214 has the shake of an explosion on top of field_1E4
	viewRows(whole, have);
	viewTurn(q, cam->field_214);
	viewRows(shaken, q);
	for (i32 r = 0; r < 3; r++)
		for (i32 c = 0; c < 3; c++)
		{
			v->r[r][c] = 0.0f;
			for (i32 i = 0; i < 3; i++)
				for (i32 k = 0; k < 3; k++)
					v->r[r][c] += smooth[r][i] * whole[k][i] * shaken[k][c];
		}
	v->good = true;
}

// Columns of right angles and length 1.
static void straighten(f32 r[3][3])
{
	for (i32 c = 0; c < 3; c++)
	{
		for (i32 b = 0; b < c; b++)
		{
			f32 d = r[0][c] * r[0][b] + r[1][c] * r[1][b] + r[2][c] * r[2][b];
			for (i32 n = 0; n < 3; n++)
				r[n][c] -= d * r[n][b];
		}
		f32 len = sqrtf(r[0][c] * r[0][c] + r[1][c] * r[1][c] + r[2][c] * r[2][c]);
		for (i32 n = 0; n < 3; n++)
			r[n][c] /= len;
	}
}

// The turned camera must keep right angles.
static bool blendCamera(SCamera* cam, const SCamera* old)
{
	f32 now[3][3], was[3][3], trace = 0.0f, dist = 0.0f;
	for (i32 r = 0; r < 3; r++)
		for (i32 c = 0; c < 3; c++)
		{
			now[r][c] = cam->Transform.m[r][c] / 4096.0f;
			was[r][c] = old->Transform.m[r][c] / 4096.0f;
			trace += now[r][c] * was[r][c];
		}
	i32* p = reinterpret_cast<i32*>(&cam->Position.vx);
	const i32* q = reinterpret_cast<const i32*>(&old->Position.vx);
	for (i32 n = 0; n < 3; n++)
		dist += (f32)(p[n] - q[n]) * (f32)(p[n] - q[n]);
	// a cut to another view: more than 400 units or 40 degrees
	if (dist > 400.0f * 400.0f || trace < 2.53f)
		return false;

	for (i32 n = 0; n < 3; n++)
	{
		i32 sum = p[n] + q[n];
		p[n] = sum >> 1;
		gCameraFraction[n] = (sum & 1) * 0.5f;
	}
	f32 m[3][3];
	for (i32 r = 0; r < 3; r++)
		for (i32 c = 0; c < 3; c++)
			m[r][c] = 0.5f * (now[r][c] + was[r][c]);
	for (i32 r = 0; r < 3; r++)
	{
		for (i32 s = 0; s < r; s++)
		{
			f32 d = rowDot(m[r], m[s]);
			for (i32 c = 0; c < 3; c++)
				m[r][c] -= d * m[s][c];
		}
		f32 len = sqrtf(rowDot(m[r], m[r]));
		if (len < 0.5f)
			return false;
		for (i32 c = 0; c < 3; c++)
		{
			m[r][c] /= len;
			cam->Transform.m[r][c] = (i16)floorf(m[r][c] * 4096.0f + 0.5f);
		}
	}
	for (i32 n = 0; n < 3; n++)
		cam->Transform.t[n] = p[n];
	return true;
}

i32 Interp_Blanks(i32 drawn, i32 now)
{
	if (!Interp_Half() || now <= drawn)
		return drawn;
	// the next picture is two blanks after the last one, or more when late
	return drawn + (now - drawn < 4 ? 1 : (now - drawn) / 2);
}

void Interp_CameraView(f32* matrix, const i32* position)
{
	SView v = gViewNow;
	if (Interp_Half() && gCameraBlends)
	{
		v.good = v.good && gViewKept.good;
		for (i32 n = 0; n < 3 && v.good; n++)
		{
			v.at[n] = 0.5f * (v.at[n] + gViewKept.at[n]);
			for (i32 c = 0; c < 3; c++)
				v.r[n][c] = 0.5f * (v.r[n][c] + gViewKept.r[n][c]);
		}
		if (v.good)
			straighten(v.r);
	}
	// Some scenes and menus set the camera without CCamera. The game's turn gets
	// up to 5% too short when the camera swings fast, so the limit is not tight.
	for (i32 n = 0; n < 3 && v.good; n++)
	{
		v.good = fabsf(v.at[n] - position[n]) < 30.0f;
		for (i32 c = 0; c < 3; c++)
			v.good = v.good && fabsf(v.r[n][c] - matrix[4 * c + n]) < 0.1f;
	}
	for (i32 n = 0; n < 3; n++)
	{
		if (v.good)
		{
			// the matrix can have an extra offset
			matrix[12 + n] += v.at[n] - position[n];
			for (i32 c = 0; c < 3; c++)
				matrix[4 * c + n] = v.r[n][c];
		}
		else if (Interp_Half())
			matrix[12 + n] += gCameraFraction[n];
	}
}

// ------------------------------------------------------------------ effects

struct SSpan
{
	u8* first;
	i32 stride;
	i32 count;
};

// Position arrays of one effect.
static i32 effectSpans(CBit* bit, i32 list, SSpan* out)
{
	i32 n = 0;
#define SPAN(p, s, c) (out[n].first = (u8*)(p), out[n].stride = (s), out[n].count = (c), n++)
	SPAN(&bit->mPos, sizeof(CVector), 1);
	switch (list)
	{
		case 0:
			SPAN(&static_cast<CQuadBit*>(bit)->mPosB, sizeof(CVector), 3);
			break;
		case 1:
			SPAN(&static_cast<CLinked2EndedBit*>(bit)->field_58, sizeof(CVector), 2);
			break;
		case 2:
			SPAN(&static_cast<CGlassBit*>(bit)->mPosA, sizeof(CVector), 3);
			break;
		case 3:
			SPAN(&static_cast<CChunkBit*>(bit)->mWorldPosA, sizeof(CVector), 4);
			break;
		case 4:
			// two colors, then the two ends (SGLineBit in bit.cpp)
			SPAN((u8*)bit + sizeof(CBit) + 8, sizeof(CVector), 2);
			break;
		case 5:
		{
			CPolyLine* line = static_cast<CPolyLine*>(bit);
			SPAN(&line->mStart, sizeof(CVector), 1);
			if (line->mSegs)
				SPAN(line->mSegs, sizeof(SLineSeg), line->mNumSegs);
			break;
		}
		case 6:
		{
			CGPolyLine* line = static_cast<CGPolyLine*>(bit);
			SPAN(&line->mStart, sizeof(CVector), 1);
			if (line->mSegs)
				SPAN(line->mSegs, sizeof(SLineSeg), line->mNumSegs);
			break;
		}
		case 7:
			if (CSimpleTexturedRibbon* r = dynamic_cast<CSimpleTexturedRibbon*>(bit))
			{
				if (r->field_44)
					SPAN(r->field_44, sizeof(SSimpleRibbonParams), r->field_3C + 1);
			}
			else if (CGouraudRibbon* g = dynamic_cast<CGouraudRibbon*>(bit))
			{
				if (g->mpPoints)
					SPAN(g->mpPoints, sizeof(SRibbonPoint), g->mNumPoints);
			}
			else if (CTexturedRibbon* t = dynamic_cast<CTexturedRibbon*>(bit))
			{
				if (t->mpPoints)
					SPAN(t->mpPoints, sizeof(SRibbonPoint), t->mNumPoints);
			}
			else if (CSmokeRing* s = dynamic_cast<CSmokeRing*>(bit))
			{
				if (s->mpSectors)
					SPAN(&s->mpSectors[0].field_68, sizeof(SSmokeRingRelated), 3 * s->mNumSectors);
			}
			break;
	}
#undef SPAN
	return n;
}

// a smoke ring sector has three points next to each other
static i32* spanPoint(const SSpan* s, i32 i)
{
	if (s->stride == (i32)sizeof(SSmokeRingRelated))
		return (i32*)(s->first + i / 3 * s->stride + i % 3 * sizeof(CVector));
	return (i32*)(s->first + i * s->stride);
}

static CBit* effectList(i32 list)
{
	switch (list)
	{
		case 0: return G_QUADBIT_LIST;
		case 1: return G_LINKED2ENDEDBIT_LIST_LEFTOVER;
		case 2: return G_GLASS_LIST;
		case 3: return G_CHUNKBIT_LIST;
		case 4: return G_GLINE_LIST;
		case 5: return G_POLYLINE_LIST;
		case 6: return G_GPOLYLINE_LIST;
		case 7: return *reinterpret_cast<CBit**>(0x0056EB34);	// SpecialDisplayList
		case 8: return G_FLATBIT_LIST;
		case 9: return G_PIXEL_LIST;
		case 10: return G_GLOW_LIST;
	}
	return 0;
}
enum { EFFECT_LISTS = 11 };

struct SKeptEffect
{
	const void* object;
	u32 step;
	i32 first;	// in gPoints of that step
	i32 count;
};
enum { EFFECTS = 1 << 13, MAX_POINTS = 1 << 16 };
static SKeptEffect gEffects[EFFECTS];
static i32 gEffectsUsed;
static i32 gPoints[2][MAX_POINTS][3];
static i32 gPointCount[2];

static SKeptEffect* findEffect(const void* object, bool add)
{
	u32 at = ((u32)(size_t)object / 8 * 2654435761u) >> 9;
	for (;; at++)
	{
		SKeptEffect* k = &gEffects[at & (EFFECTS - 1)];
		if (k->object == object)
			return k;
		if (k->object)
			continue;
		if (!add || gEffectsUsed > EFFECTS / 2)
			return 0;
		gEffectsUsed++;
		k->object = object;
		k->step = 0;
		return k;
	}
}

// Points of the normal picture go in the store of this step, odd or even.
static i32 (*storePoints(const void* object, i32 count))[3]
{
	i32 side = gStep & 1;
	if (gPointCount[side] + count > MAX_POINTS)
		return 0;
	SKeptEffect* k = findEffect(object, true);
	if (!k)
		return 0;
	k->step = gStep;
	k->first = gPointCount[side];
	k->count = count;
	gPointCount[side] += count;
	return &gPoints[side][k->first];
}

static const i32 (*oldPoints(const void* object, i32 count))[3]
{
	if (!gCameraBlends)
		return 0;
	SKeptEffect* k = findEffect(object, false);
	if (!k || k->step != gLastFull || k->count != count)
		return 0;
	return &gPoints[gLastFull & 1][k->first];
}

static bool nearPoint(const i32* a, const i32* b)
{
	f32 sum = 0.0f;
	for (i32 n = 0; n < 3; n++)
	{
		f32 d = ((f32)a[n] - (f32)b[n]) / 4096.0f;
		sum += d * d;
	}
	return sum < FAR_MOVE * FAR_MOVE;
}

static i32 middle(i32 a, i32 b)
{
	return (i32)(((long long)a + b) >> 1);
}

InterpPoints::InterpPoints(CVector* points, i32 count)
	: mPoints(points), mCount(0)
{
	if (!wanted() || count > MAX)
		return;
	i32 (*p)[3] = reinterpret_cast<i32 (*)[3]>(points);
	if (!Interp_Half())
	{
		i32 (*to)[3] = storePoints(points, count);
		if (to)
			memcpy(to, p, count * sizeof(*to));
		return;
	}
	const i32 (*old)[3] = oldPoints(points, count);
	if (!old || !nearPoint(old[0], p[0]))
		return;
	memcpy(mOld, p, count * sizeof(mOld[0]));
	mCount = count;
	for (i32 i = 0; i < count; i++)
		for (i32 n = 0; n < 3; n++)
			p[i][n] = middle(p[i][n], old[i][n]);
}

InterpPoints::~InterpPoints()
{
	if (mCount)
		memcpy(mPoints, mOld, mCount * sizeof(mOld[0]));
}

// The display functions of some effects write to them (side vectors, trails),
// so the half picture saves every byte that they can reach.
static u8 gSaved[4 << 20];
static u32 gSavedUsed;

static bool save(void* p, u32 bytes)
{
	bytes = (bytes + 3) & ~3u;
	if (gSavedUsed + 8 + bytes > sizeof(gSaved))
		return false;
	*(void**)(gSaved + gSavedUsed) = p;
	*(u32*)(gSaved + gSavedUsed + 4) = bytes;
	memcpy(gSaved + gSavedUsed + 8, p, bytes);
	gSavedUsed += 8 + bytes;
	return true;
}

void Interp_BeginEffects(void)
{
	if (!wanted())
		return;
	gSavedUsed = 0;
	for (i32 list = 0; list < EFFECT_LISTS; list++)
		for (CBit* bit = effectList(list); bit; bit = bit->mNext)
		{
			SSpan spans[3];
			i32 numSpans = effectSpans(bit, list, spans), count = 0;
			for (i32 s = 0; s < numSpans; s++)
				count += spans[s].count;

			if (!Interp_Half())
			{
				i32 (*to)[3] = storePoints(bit, count);
				if (!to)
					continue;
				for (i32 s = 0; s < numSpans; s++)
					for (i32 i = 0; i < spans[s].count; i++, to++)
						memcpy(*to, spanPoint(&spans[s], i), sizeof(*to));
				continue;
			}

			const i32 (*old)[3] = oldPoints(bit, count);
			bool saved = save(&bit->mPos, sizeof(CVector));
			// the trail count of a ribbon is right behind the base class
			if (list == 7)
				saved = saved && save((u8*)bit + sizeof(CBit), 4);
			for (i32 s = 1; s < numSpans; s++)
			{
				i32 bytes = spans[s].count * spans[s].stride;
				if (spans[s].stride == (i32)sizeof(SSmokeRingRelated))
					bytes = (spans[s].count / 3 - 1) * spans[s].stride + 3 * (i32)sizeof(CVector);
				saved = saved && (bytes <= 0 || save(spans[s].first, bytes));
			}
			if (!old || !saved)
				continue;
			for (i32 s = 0; s < numSpans; s++)
				for (i32 i = 0; i < spans[s].count; i++, old++)
				{
					i32* p = spanPoint(&spans[s], i);
					if (nearPoint(p, *old))
						for (i32 n = 0; n < 3; n++)
							p[n] = middle(p[n], (*old)[n]);
				}
		}
}

void Interp_EndEffects(void)
{
	if (!Interp_Half())
		return;
	for (u32 at = 0; at < gSavedUsed; )
	{
		u32 bytes = *(u32*)(gSaved + at + 4);
		memcpy(*(void**)(gSaved + at), gSaved + at + 8, bytes);
		at += 8 + bytes;
	}
	gSavedUsed = 0;
}

void Interp_Forget(const void* object)
{
	if (!wanted() || !gLastFull)
		return;
	if (SKept* k = findKept(object, -1, false))
		k->step = 0;
	if (SKeptEffect* e = findEffect(object, false))
		e->step = 0;
}

// --------------------------------------------------------------- flat polys

struct SFlatPoly
{
	DXPOLY poly;
	i32 slot;
	i32 bias;
	f32 depth;
	f32 hudOffset;
};
enum { FLAT_POLYS = 3000 };
static SFlatPoly gFlat[INTERP_FLAT_COUNT][FLAT_POLYS];
static i32 gFlatCount[INTERP_FLAT_COUNT];
static i32 gFlatList = -1;
static bool gFlatLost;

void Interp_KeepFlat(i32 list)
{
	if (!wanted() || Interp_Half())
		return;
	gFlatList = list;
}

void Interp_NotePoly(const DXPOLY* poly, i32 slot, i32 bias, f32 depth)
{
	if (gFlatList < 0)
		return;
	if (gFlatCount[gFlatList] >= FLAT_POLYS)
	{
		gFlatLost = true;
		return;
	}
	SFlatPoly* p = &gFlat[gFlatList][gFlatCount[gFlatList]++];
	p->poly = *poly;
	p->poly.field_A = (u16)((poly->field_A & 0xFFF) | (gPlatPolyMark << 12));
	p->slot = slot;
	p->bias = bias;
	p->depth = depth;
	p->hudOffset = gFlHudOffset;
}

void Interp_ShowFlat(i32 list)
{
	// without a half picture the polys of the logic are in the picture already
	if (!wanted() || (list == INTERP_FLAT_LOGIC && !gDrewHalf))
		return;
	i32 keep = gFlatList;
	f32 hudOffset = gFlHudOffset;
	gFlatList = -1;
	for (i32 i = 0; i < gFlatCount[list]; i++)
	{
		SFlatPoly* p = &gFlat[list][i];
		PlatMarkPolys mark(p->poly.field_A >> 12);
		gFlHudOffset = p->hudOffset;
		DXPOLY_DrawPoly(&p->poly, p->slot, p->bias, p->depth);
	}
	gFlHudOffset = hudOffset;
	gFlatList = keep;
}

void Interp_TexturesChanged(void)
{
	// the kept polys may use a texture that is gone now
	if (gFlatCount[INTERP_FLAT_BEFORE] || gFlatCount[INTERP_FLAT_AFTER])
		gFlatLost = true;
}

// -------------------------------------------------------------------- steps

void Interp_Reset(void)
{
	gInterpPass = INTERP_NORMAL;
	gInLevel = true;
	gStep = 0;
	gLastFull = 0;
	gHalfAllowed = 2;
	gLate = 0;
	gFlatList = -1;
	gFlatLost = false;
	gViewNow.good = gViewKept.good = gViewFollows = false;
	memset(gFlatCount, 0, sizeof(gFlatCount));
	memset(gKept, 0, sizeof(gKept));
	memset(gEffects, 0, sizeof(gEffects));
	gKeptUsed = gEffectsUsed = 0;
	gPointCount[0] = gPointCount[1] = 0;
	if (Interp_FixedStep())
	{
		// the last call of the timer thread can still run
		Plat_Sleep(50);
		Utils_InitialRand(0x12A6CC58);
		G_TIMER_RELATED = 0;
		G_VBLANKS = 100;
	}
}

void Interp_BeginStep(void)
{
	gPartAt[0] = Plat_Ticks();
	gStep++;
	gDrewHalf = false;
	gFlatCount[INTERP_FLAT_LOGIC] = 0;
	Interp_KeepFlat(INTERP_FLAT_LOGIC);
}

bool Interp_WantHalf(u32 frameStart)
{
	Interp_KeepFlat(-1);
	bool ok = wanted() && gLastFull && gLastFull + 1 == gStep && !gFlatLost;
	if (gHalfAllowed > 0)
	{
		gHalfAllowed--;
		ok = false;
	}
	// No time left for two pictures. One blank can pass at any moment, so that
	// alone says nothing.
	if (G_VBLANKS - frameStart >= (Interp_FixedStep() ? 1u : 2u)
			|| (!Interp_FixedStep() && Plat_Ticks() - gPartAt[0] > 13))
		ok = false;
	// a display that waits longer than one blank would slow the game down
	static u32 rateStep;
	static bool slowDisplay;
	if (gStep == 1 || gStep - rateStep > 60)
	{
		f32 rate = Plat_GfxSyncRate();
		slowDisplay = rate > 1.0f && rate < 59.0f;
		rateStep = gStep;
	}
	return ok && !slowDisplay;
}

void Interp_BeginHalf(void)
{
	SCamera* cam = G_MIKE_CAMERA;
	gInterpPass = INTERP_HALF;
	gDrewHalf = true;
	gPartAt[1] = Plat_Ticks();
	memcpy(&gCameraNow, cam, sizeof(gCameraNow));
	gCameraFraction[0] = gCameraFraction[1] = gCameraFraction[2] = 0.0f;
	gCameraBlends = blendCamera(cam, &gCameraKept);
	gInterpCount[0]++;
	if (!gCameraBlends)
	{
		gInterpCount[1]++;
		memcpy(cam, &gCameraNow, sizeof(gCameraNow));
		gCameraFraction[0] = gCameraFraction[1] = gCameraFraction[2] = 0.0f;
	}
	gZoomNow = G_VIEWPORT.Zoom;
	if (gCameraBlends)
		G_VIEWPORT.Zoom = (u16)((static_cast<u32>(G_CAMERA_LIST->GetZoom()) + gZoomKept) / 2);
	else
		G_VIEWPORT.Zoom = static_cast<u16>(G_CAMERA_LIST->GetZoom());
}

void Interp_EndHalf(void)
{
	memcpy(G_MIKE_CAMERA, &gCameraNow, sizeof(gCameraNow));
	G_VIEWPORT.Zoom = gZoomNow;
	gInterpPass = INTERP_NORMAL;
}

static u32 hashBytes(u32 key, const void* data, u32 bytes)
{
	const u8* p = static_cast<const u8*>(data);
	for (u32 i = 0; i < bytes; i++)
		key = (key ^ p[i]) * 16777619u;
	return key;
}

// Without the words that look like an address from malloc, those are different
// in every run.
static u32 hashWords(u32 key, const void* data, u32 bytes)
{
	const u32* p = static_cast<const u32*>(data);
	for (u32 i = 0; i < bytes / 4; i++)
		if (p[i] < 0x10000000u || p[i] >= 0x20000000u)
			key = (key ^ p[i]) * 16777619u ^ key >> 15;
	return key;
}

static void traceStep(void)
{
	static FILE* out;
	static i32 on = -1;
	if (on < 0)
	{
		const char* name = getenv("SPIDEY_TRACE_STATE");
		on = name && (out = fopen(name, "w")) ? 1 : 0;
	}
	if (on)
	{
		u32 lists[6] = { 0 };
		i32 bodies = 0;
		void* heads[6] = { G_MECHLIST_PLAYER, G_BADDY_LIST, G_ENVIRONMENTAL_OBJECT_LIST,
			PowerUpList, BulletList, ControlBaddyList };
		for (i32 i = 0; i < 6; i++)
			for (CItem* p = static_cast<CItem*>(static_cast<CBody*>(heads[i])); p; p = p->mNextItem, bodies++)
				lists[i] = hashWords(lists[i] + 1, p, sizeof(CBody));
		u32 bits = 0;
		i32 numBits = 0;
		for (i32 i = 0; i < EFFECT_LISTS; i++)
			for (CBit* b = effectList(i); b; b = b->mNext, numBits++)
				bits = hashWords(bits + 1, &b->mAge, sizeof(CBit) - 12);
		CPlayer* player = G_MECHLIST_PLAYER;
		CCamera* cam = G_CAMERA_LIST;
		fprintf(out, "%u rnd=%08x,%08x,%08x time=%d player=%d,%d,%d hp=%d f80=%d anim=%d/%d cam=%08x "
				"bodies=%d %08x %08x %08x %08x %08x %08x bits=%d %08x play=%08x\n",
			gStep, *(u32*)0x006B4C7C, *(u32*)0x006B4B90, *(u32*)0x006B4B94, G_TIMER_RELATED,
			player->mPos.vx, player->mPos.vy, player->mPos.vz, player->mHealth, player->field_80,
			player->mAnim, player->mFrame, cam ? hashWords(1, cam, sizeof(CCamera)) : 0,
			bodies, lists[0], lists[1], lists[2], lists[3], lists[4], lists[5], numBits, bits,
			hashWords(1, player, sizeof(CPlayer)));
		fflush(out);
	}

	static i32 dumpAt = -1;
	static const char* dumpName;
	if (dumpAt < 0)
	{
		const char* s = getenv("SPIDEY_DUMP_STATE");
		dumpAt = s ? atoi(s) : 0;
		dumpName = s ? strchr(s, ':') : 0;
	}
	if (dumpName && gStep == (u32)dumpAt)
	{
		FILE* f = fopen(dumpName + 1, "wb");
		if (f)
		{
			u32 ranges[3][2] = { { EXEMEM_START, EXEMEM_END }, { HeapDefs[0][0], HeapDefs[0][1] },
				{ HeapDefs[1][0], HeapDefs[1][1] } };
			fwrite(ranges, sizeof(ranges), 1, f);
			for (i32 i = 0; i < 3; i++)
				fwrite((void*)ranges[i][0], 1, ranges[i][1] - ranges[i][0], f);
			fclose(f);
		}
	}
}

void Interp_EndStep(u32 frameStart)
{
	traceStep();
	if (!wanted())
		return;
	// Two pictures must fit in one step. If they do not, the game would slow
	// down, so draw one picture per step for a while.
	if (gDrewHalf && G_VBLANKS - frameStart > 2 && Plat_Ticks() - gPartAt[0] > 38)
	{
		gLate += 3;
		gGoodSteps = 0;
		if (tracing())
			fprintf(stderr, "FPS late step %u: logic %u, half %u, normal %u ms\n", gStep,
				gPartAt[1] - gPartAt[0], gPartAt[2] - gPartAt[1], Plat_Ticks() - gPartAt[2]);
	}
	else
	{
		if (gLate > 0)
			gLate--;
		if (gDrewHalf && ++gGoodSteps > 600)
			gPause = 60;
	}
	if (gLate > 12)
	{
		// each new try costs some slow steps, so try less and less often
		gLate = 0;
		gHalfAllowed = gPause;
		if (gPause < 1800)
			gPause *= 5;
		if (tracing())
			fprintf(stderr, "FPS too slow for two pictures, step %u\n", gStep);
	}
}

// called by the normal picture before it starts
void Interp_BeginFull(void)
{
	gPartAt[2] = Plat_Ticks();
	gInterpPass = INTERP_NORMAL;
	if (!wanted())
		return;
	// Dead objects fill the tables slowly. The half picture of this step is
	// done and this picture fills them again.
	if (gKeptUsed > KEPT / 2 || gEffectsUsed > EFFECTS / 3)
	{
		memset(gKept, 0, sizeof(gKept));
		memset(gEffects, 0, sizeof(gEffects));
		gKeptUsed = gEffectsUsed = 0;
	}
	gLastFull = gStep;
	gPointCount[gStep & 1] = 0;
	gFlatCount[INTERP_FLAT_BEFORE] = gFlatCount[INTERP_FLAT_AFTER] = 0;
	gFlatLost = false;
	gCameraKept = G_MIKE_CAMERA[0];
	gViewKept = gViewNow;
	gZoomKept = static_cast<u16>(G_CAMERA_LIST->GetZoom());
}

f32 Interp_PerPicture(f32 perStep)
{
	return gDrewHalf || Interp_Half() ? 1.0f - sqrtf(1.0f - perStep) : perStep;
}

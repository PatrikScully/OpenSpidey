// Draws the loading screen, see platform/loading.h. Also used in the browser.

#include "../plat.h"
#include "../loading.h"
#include "effects.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>

#include <cmath>
#include <cstdlib>
#include <vector>

struct SPicture
{
	GLuint id;
	i32 width, height;		// as copied
	i32 roomX, roomY;		// of the texture
	bool ready;
};
static SPicture gKept, gBlue, gText;
static i32 gTextFull;		// height of the picture the text is from

struct SPoint
{
	f32 x, y;
	u8 color[4];
};
static std::vector<SPoint> gPoints;

const f32 PI = 3.14159265f;

static void settings(void)
{
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

// Copies a part of the picture that is ready now.
static void copy(SPicture* p, i32 x, i32 y, i32 width, i32 height)
{
	p->ready = false;
	if (width <= 0 || height <= 0)
		return;
	Plat_GfxFlushPolys();
	Effects_EndSmooth();
	glPushAttrib(GL_ALL_ATTRIB_BITS);
	if (!p->id)
		glGenTextures(1, &p->id);
	glBindTexture(GL_TEXTURE_2D, p->id);
	if (p->roomX != width || p->roomY != height)
	{
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
		settings();
		p->roomX = width;
		p->roomY = height;
	}
	glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, x, y, width, height);
	glPopAttrib();
	p->width = width;
	p->height = height;
	p->ready = true;
}

static void viewport(GLint v[4])
{
	glGetIntegerv(GL_VIEWPORT, v);
}

// @Bogus
void Plat_LoadingKeepPicture(void)
{
	GLint v[4];
	viewport(v);
	copy(&gKept, v[0], v[1], v[2], v[3]);
}

// @Bogus
void Plat_LoadingKeepText(void)
{
	GLint v[4];
	viewport(v);
	i32 height = v[3] / 8;
	copy(&gText, v[0], v[1] + (v[3] - height) / 2, v[2], height);
	gTextFull = v[3];
}

// From here on in pixels of the picture, y goes down.
static void begin2D(const GLint v[4])
{
	Plat_GfxFlushPolys();
	Effects_EndSmooth();
	glPushAttrib(GL_ALL_ATTRIB_BITS);
	glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_BLEND);
	glDisable(GL_TEXTURE_2D);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	glOrtho(0, v[2], v[3], 0, -1, 1);
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();
}

static void end2D(void)
{
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glPopClientAttrib();
	glPopAttrib();
}

// A whole texture. Copies of the screen are upside down.
static void drawPicture(const SPicture* p, f32 x, f32 y, f32 width, f32 height, f32 bright, bool flip)
{
	struct { f32 x, y, u, v; u8 color[4]; } points[6];
	static const i32 corners[6] = { 0, 1, 2, 0, 2, 3 };
	u8 light = static_cast<u8>(bright * 255.0f + 0.5f);
	for (i32 i = 0; i < 6; i++)
	{
		bool right = corners[i] == 1 || corners[i] == 2, low = corners[i] >= 2;
		points[i].x = right ? x + width : x;
		points[i].y = low ? y + height : y;
		points[i].u = right ? 1.0f : 0.0f;
		points[i].v = low != flip ? 1.0f : 0.0f;
		points[i].color[0] = points[i].color[1] = points[i].color[2] = light;
		points[i].color[3] = 255;
	}
	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, p->id);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
	glEnableClientState(GL_VERTEX_ARRAY);
	glEnableClientState(GL_COLOR_ARRAY);
	glEnableClientState(GL_TEXTURE_COORD_ARRAY);
	glVertexPointer(2, GL_FLOAT, sizeof(points[0]), &points[0].x);
	glTexCoordPointer(2, GL_FLOAT, sizeof(points[0]), &points[0].u);
	glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(points[0]), points[0].color);
	glDrawArrays(GL_TRIANGLES, 0, 6);
	glPopClientAttrib();
	glDisable(GL_TEXTURE_2D);
}

// The colors of 0x8006B078 in Enter Electro: a third of the light goes to blue,
// a sixth to red and green.
// @Bogus
void Plat_LoadingUsePicture(void)
{
	gBlue.ready = false;
	if (!gKept.ready)
		return;
	gKept.ready = false;
	GLint v[4];
	viewport(v);
	i32 width = gKept.width, height = gKept.height;
	while (width > 960 || height > 540)
	{
		width /= 2;
		height /= 2;
	}
	if (width > v[2])
		width = v[2];
	if (height > v[3])
		height = v[3];
	if (width < 1 || height < 1)
		return;
	begin2D(v);
	drawPicture(&gKept, 0.0f, static_cast<f32>(v[3] - height), static_cast<f32>(width), static_cast<f32>(height), 1.0f, true);
	std::vector<u8> pixels(width * height * 3);
	std::vector<u32> blue(width * height);
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glReadPixels(v[0], v[1], width, height, GL_BGR, GL_UNSIGNED_BYTE, &pixels[0]);
	for (i32 i = 0; i < width * height; i++)
	{
		u32 light = pixels[i * 3] + pixels[i * 3 + 1] + pixels[i * 3 + 2];
		blue[i] = 0xFF000000u | (light / 6) << 16 | (light / 6) << 8 | light / 3;
	}
	if (!gBlue.id)
		glGenTextures(1, &gBlue.id);
	glBindTexture(GL_TEXTURE_2D, gBlue.id);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_BGRA, GL_UNSIGNED_BYTE, &blue[0]);
	settings();
	end2D();
	gBlue.width = width;
	gBlue.height = height;
	gBlue.ready = true;
}

// ----------------------------------------------------------------- the web

static u8 gColor[3];
static f32 gBright;

static void point(f32 x, f32 y, f32 alpha)
{
	SPoint p = { x, y, { gColor[0], gColor[1], gColor[2], static_cast<u8>(alpha * gBright * 255.0f + 0.5f) } };
	gPoints.push_back(p);
}

// A line with soft edges
static void line(f32 x0, f32 y0, f32 x1, f32 y1, f32 thick, f32 alpha)
{
	f32 dx = x1 - x0, dy = y1 - y0, length = sqrtf(dx * dx + dy * dy);
	if (length < 0.01f)
		return;
	f32 nx = -dy / length, ny = dx / length;
	f32 inside = thick * 0.5f, outside = inside + 1.0f;
	const f32 at[4] = { -outside, -inside, inside, outside };
	const f32 how[4] = { 0.0f, alpha, alpha, 0.0f };
	for (i32 i = 0; i < 3; i++)
	{
		f32 ax = nx * at[i], ay = ny * at[i], bx = nx * at[i + 1], by = ny * at[i + 1];
		point(x0 + ax, y0 + ay, how[i]);
		point(x0 + bx, y0 + by, how[i + 1]);
		point(x1 + bx, y1 + by, how[i + 1]);
		point(x0 + ax, y0 + ay, how[i]);
		point(x1 + bx, y1 + by, how[i + 1]);
		point(x1 + ax, y1 + ay, how[i]);
	}
}

// An oval that is turned by the direction (cx, cy)
static void oval(f32 x, f32 y, f32 cx, f32 cy, f32 along, f32 across)
{
	const i32 SIDES = 20;
	for (i32 ring = 0; ring < 2; ring++)
	{
		for (i32 i = 0; i < SIDES; i++)
		{
			f32 px[2], py[2], ox[2], oy[2];
			for (i32 k = 0; k < 2; k++)
			{
				f32 a = 2.0f * PI * (i + k) / SIDES, c = cosf(a), s = sinf(a);
				px[k] = x + c * along * cx - s * across * cy;
				py[k] = y + c * along * cy + s * across * cx;
				ox[k] = x + c * (along + 1.0f) * cx - s * (across + 1.0f) * cy;
				oy[k] = y + c * (along + 1.0f) * cy + s * (across + 1.0f) * cx;
			}
			if (!ring)
			{
				point(x, y, 1.0f);
				point(px[0], py[0], 1.0f);
				point(px[1], py[1], 1.0f);
				continue;
			}
			point(px[0], py[0], 1.0f);
			point(ox[0], oy[0], 0.0f);
			point(ox[1], oy[1], 0.0f);
			point(px[0], py[0], 1.0f);
			point(ox[1], oy[1], 0.0f);
			point(px[1], py[1], 1.0f);
		}
	}
}

static void color(u8 r, u8 g, u8 b)
{
	gColor[0] = r;
	gColor[1] = g;
	gColor[2] = b;
}

const i32 SPOKES = 11;
const i32 TURNS = 6;
const i32 PIECES = 5;		// of the thread between two spokes

// a real web is not even
static const f32 gSpokeTurn[SPOKES] = { 0.02f, -0.06f, 0.05f, 0.0f, -0.04f, 0.07f, -0.02f, 0.05f, -0.05f, 0.03f, -0.03f };
static const f32 gSpokeLong[SPOKES] = { 1.0f, 0.93f, 1.04f, 0.96f, 1.05f, 0.92f, 1.0f, 1.06f, 0.94f, 1.02f, 0.95f };

static f32 spokeAngle(i32 i)
{
	return 2.0f * PI * (i % SPOKES) / SPOKES + gSpokeTurn[i % SPOKES] - PI * 0.5f;
}

// Place on the thread. t: spokes passed since the middle.
static void onThread(f32 t, f32 radius, f32* x, f32* y)
{
	i32 i = static_cast<i32>(t);
	f32 part = t - i;
	f32 p[2][2];
	for (i32 k = 0; k < 2; k++)
	{
		f32 reach = radius * (0.1f + 0.82f * (i + k) / (SPOKES * TURNS)) * gSpokeLong[(i + k) % SPOKES];
		p[k][0] = cosf(spokeAngle(i + k)) * reach;
		p[k][1] = sinf(spokeAngle(i + k)) * reach;
	}
	// it hangs a little towards the middle
	f32 sag = 1.0f - 0.45f * part * (1.0f - part);
	*x = (p[0][0] + (p[1][0] - p[0][0]) * part) * sag;
	*y = (p[0][1] + (p[1][1] - p[0][1]) * part) * sag;
}

static void spider(f32 x, f32 y, f32 dx, f32 dy, f32 size, f32 steps)
{
	for (i32 pass = 0; pass < 2; pass++)
	{
		// a dark edge, so that it stands out from the web
		f32 more = pass ? 0.0f : size * 0.09f + 1.0f;
		color(pass ? 226 : 0, pass ? 34 : 0, pass ? 44 : 6);
		for (i32 leg = 0; leg < 8; leg++)
		{
			f32 side = leg & 1 ? 1.0f : -1.0f;
			i32 row = leg / 2;
			f32 swing = sinf(steps + (row + (leg & 1)) * PI) * 0.16f;
			f32 along = 0.95f - row * 0.62f + swing;
			f32 kneeX = along * 0.62f * size, kneeY = side * 0.72f * size;
			f32 footX = along * 1.35f * size, footY = side * 1.12f * size;
			f32 startX = (0.25f - row * 0.1f) * size;
			f32 wide = size * 0.13f + 2.0f * more;
			line(x + startX * dx, y + startX * dy, x + kneeX * dx - kneeY * dy, y + kneeX * dy + kneeY * dx, wide, 1.0f);
			line(x + kneeX * dx - kneeY * dy, y + kneeX * dy + kneeY * dx,
				x + footX * dx - footY * dy, y + footX * dy + footY * dx, wide * 0.8f, 1.0f);
		}
		oval(x - 0.42f * size * dx, y - 0.42f * size * dy, dx, dy, 0.52f * size + more, 0.38f * size + more);
		oval(x + 0.25f * size * dx, y + 0.25f * size * dy, dx, dy, 0.3f * size + more, 0.25f * size + more);
	}
}

static f32 smooth(f32 x)
{
	x = x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x;
	return x * x * (3.0f - 2.0f * x);
}

static void web(f32 x, f32 y, f32 radius, f32 thick, f32 bright, u32 ms)
{
	// first the spokes, then the thread from the middle, then it starts again
	const f32 SPOKE_MS = 400.0f, THREAD_MS = 1500.0f, STAY_MS = 350.0f, GO_MS = 300.0f;
	f32 now = fmodf(static_cast<f32>(ms), SPOKE_MS + THREAD_MS + STAY_MS + GO_MS);
	f32 going = 1.0f - smooth((now - SPOKE_MS - THREAD_MS - STAY_MS) / GO_MS);
	gBright = bright * going;

	color(205, 218, 255);
	for (i32 i = 0; i < SPOKES; i++)
	{
		f32 grown = smooth(now / SPOKE_MS * 1.6f - 0.6f * ((i * 5) % SPOKES) / SPOKES);
		f32 reach = radius * gSpokeLong[i] * grown, angle = spokeAngle(i);
		line(x, y, x + cosf(angle) * reach, y + sinf(angle) * reach, thick, 0.8f);
	}

	f32 all = SPOKES * TURNS - 0.01f;
	f32 done = (now - SPOKE_MS) / THREAD_MS;
	done = done < 0.0f ? 0.0f : done > 1.0f ? 1.0f : done;
	// the outer turns are longer, so it slows down
	f32 end = all * sqrtf(done);
	f32 oldX, oldY;
	onThread(0.0f, radius, &oldX, &oldY);
	for (i32 i = 1; done > 0.0f; i++)
	{
		f32 t = i / static_cast<f32>(PIECES);
		bool last = t >= end;
		f32 newX, newY;
		onThread(last ? end : t, radius, &newX, &newY);
		line(x + oldX, y + oldY, x + newX, y + newY, thick * 0.8f, 0.75f);
		oldX = newX;
		oldY = newY;
		if (last)
			break;
	}

	f32 headX, headY, nextX, nextY;
	onThread(end, radius, &headX, &headY);
	onThread(end > 0.3f ? end - 0.3f : 0.0f, radius, &nextX, &nextY);
	f32 dx = headX - nextX, dy = headY - nextY, length = sqrtf(dx * dx + dy * dy);
	if (length < 0.001f)
	{
		dx = 0.0f;
		dy = -1.0f;
		length = 1.0f;
	}
	spider(x + headX, y + headY, dx / length, dy / length, radius * 0.17f, done > 0.0f && done < 1.0f ? now * 0.04f : 0.0f);
}

// @Bogus
void Plat_LoadingDraw(f32 picture, f32 webBright, u32 ms)
{
	GLint v[4];
	viewport(v);
	if (v[2] <= 0 || v[3] <= 0)
		return;
	begin2D(v);
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
	if (gBlue.ready && picture > 0.0f)
	{
		// fills the picture in the shape it had in the level
		f32 scale = static_cast<f32>(v[2]) / gBlue.width;
		if (gBlue.height * scale > v[3])
			scale = static_cast<f32>(v[3]) / gBlue.height;
		f32 width = gBlue.width * scale, height = gBlue.height * scale;
		drawPicture(&gBlue, (v[2] - width) * 0.5f, (v[3] - height) * 0.5f, width, height, picture, true);
	}
	if (webBright > 0.0f)
	{
		f32 high = static_cast<f32>(v[3]);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		gPoints.clear();
		web(v[2] * 0.5f, high * 0.44f, high * 0.2f, high / 400.0f, webBright, ms);
		glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
		glEnableClientState(GL_VERTEX_ARRAY);
		glEnableClientState(GL_COLOR_ARRAY);
		glVertexPointer(2, GL_FLOAT, sizeof(SPoint), &gPoints[0].x);
		glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(SPoint), gPoints[0].color);
		glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(gPoints.size()));
		glPopClientAttrib();
		if (gText.ready)
		{
			// black adds nothing
			glBlendFunc(GL_ONE, GL_ONE);
			f32 scale = high / gTextFull, width = gText.width * scale, height = gText.height * scale;
			f32 pulse = 0.8f + 0.2f * cosf(ms * 0.004f);
			drawPicture(&gText, (v[2] - width) * 0.5f, high * 0.76f - height * 0.5f, width, height, webBright * pulse, true);
		}
	}
	end2D();
}

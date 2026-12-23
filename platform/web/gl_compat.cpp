// The part of OpenGL 1.x that platform/sdl3 uses, on top of WebGL 2. The same
// drawing code then works on the desktop and in the browser.
//
// The scene is drawn into our own framebuffer, because WebGL cannot copy the
// depth of the window, and the effects need it.

#include "web.h"

#include <GLES3/gl3.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#define GL_ALPHA_TEST 0x0BC0
#define GL_MODELVIEW 0x1700
#define GL_PROJECTION 0x1701
#define GL_MATRIX_MODE 0x0BA0
#define GL_TEXTURE_ENV_MODE 0x2200
#define GL_MODULATE 0x2100
#define GL_REPLACE_ENV 0x1E01
#define GL_COMBINE 0x8570
#define GL_COMBINE_ALPHA 0x8572
#define GL_VERTEX_ARRAY 0x8074
#define GL_COLOR_ARRAY 0x8076
#define GL_TEXTURE_COORD_ARRAY 0x8078
#define GL_QUADS 0x0007
#define GL_DEPTH_CLAMP 0x864F
#define GL_MULTISAMPLE 0x809D
#define GL_SAMPLE_BUFFERS_OLD 0x80A8
#define GL_SAMPLES_OLD 0x80A9
#define GL_BGR 0x80E0
#define GL_BGRA 0x80E1
#define GL_1555_REV 0x8366
#define GL_4444_REV 0x8365
#define GL_8888_REV 0x8367

enum { ATTRIB_POSITION, ATTRIB_COLOR, ATTRIB_TEX, UNITS = 5, STREAM_SIZE = 8 * 1024 * 1024 };

struct SMatrix
{
	f32 m[16];
};

// everything glPushAttrib keeps
struct SState
{
	bool texture2d, alphaTest, blend, depthTest, cull, scissorTest, polygonOffset, depthClamp;
	GLenum alphaFunc;
	f32 alphaRef;
	GLenum blendSource, blendTarget, depthFunc, cullFace, frontFace, activeTexture;
	GLboolean depthMask, colorMask[4];
	f32 depthNear, depthFar, clearDepth, clearColor[4], offsetFactor, offsetUnits;
	GLint viewport[4], scissor[4];
	GLuint textures[8];
	GLenum envMode, combineAlpha, matrixMode;
};

struct SArray
{
	bool on;
	i32 size, stride;
	GLenum type;
	const u8* data;
};

struct SArrays
{
	SArray position, color, tex[UNITS];
	i32 unit;
};

struct SProgram
{
	GLint matrix;
	u32 matrixVersion;
};

static SState gState;
static std::vector<SState> gStates;
static SArrays gArrays;
static std::vector<SArrays> gArrayStack;
static std::vector<SMatrix> gProjection, gModelView;
static u32 gMatrixVersion = 1;

static std::map<GLuint, SProgram> gPrograms;
static std::map<GLuint, bool> gIsDepth;		// textures with a depth format
static GLuint gProgram;						// the one of the effects, 0 = fixed function
static GLuint gUsed;						// the one WebGL has
static GLuint gFixed;
static GLint gFixedOptions, gFixedAlpha;

static GLuint gStream, gVertexArray;
static i32 gStreamAt;
static i32 gRowLength;

static i32 gWidth, gHeight, gSamples;
static GLuint gScene, gSceneColor, gSceneDepth;
static GLuint gFlat, gFlatColor;		// one sample per pixel
static GLuint gFlatDepth;
static GLuint gCopy;
static GLuint gBound;					// what the effects bound, 0 = the scene
static bool gHasClamp;

// --------------------------------------------------------------- matrices

static SMatrix identity(void)
{
	SMatrix r;
	memset(&r, 0, sizeof(r));
	r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
	return r;
}

static SMatrix multiply(const SMatrix& a, const SMatrix& b)
{
	SMatrix r;
	for (i32 column = 0; column < 4; column++)
		for (i32 row = 0; row < 4; row++)
		{
			f32 sum = 0.0f;
			for (i32 i = 0; i < 4; i++)
				sum += a.m[i * 4 + row] * b.m[column * 4 + i];
			r.m[column * 4 + row] = sum;
		}
	return r;
}

static std::vector<SMatrix>& stack(void)
{
	return gState.matrixMode == GL_PROJECTION ? gProjection : gModelView;
}

static void changeMatrix(const SMatrix& m)
{
	stack().back() = m;
	gMatrixVersion++;
}

extern "C" void compat_glMatrixMode(GLenum mode) { gState.matrixMode = mode; }
extern "C" void compat_glLoadIdentity(void) { changeMatrix(identity()); }
extern "C" void compat_glPushMatrix(void) { stack().push_back(SMatrix(stack().back())); }

extern "C" void compat_glPopMatrix(void)
{
	stack().pop_back();
	gMatrixVersion++;
}

extern "C" void compat_glLoadMatrixf(const GLfloat* m)
{
	SMatrix r;
	memcpy(r.m, m, sizeof(r.m));
	changeMatrix(r);
}

extern "C" void compat_glOrtho(double left, double right, double bottom, double top, double zNear, double zFar)
{
	SMatrix r = identity();
	r.m[0] = (f32)(2.0 / (right - left));
	r.m[5] = (f32)(2.0 / (top - bottom));
	r.m[10] = (f32)(-2.0 / (zFar - zNear));
	r.m[12] = (f32)(-(right + left) / (right - left));
	r.m[13] = (f32)(-(top + bottom) / (top - bottom));
	r.m[14] = (f32)(-(zFar + zNear) / (zFar - zNear));
	changeMatrix(multiply(stack().back(), r));
}

extern "C" void compat_glScalef(GLfloat x, GLfloat y, GLfloat z)
{
	SMatrix r = identity();
	r.m[0] = x;
	r.m[5] = y;
	r.m[10] = z;
	changeMatrix(multiply(stack().back(), r));
}

// ---------------------------------------------------------------- shaders

static void replaceAll(std::string& text, const char* from, const char* to)
{
	size_t length = strlen(from), put = strlen(to);
	for (size_t at = 0; (at = text.find(from, at)) != std::string::npos; at += put)
		text.replace(at, length, to);
}

// GLSL 1.20 to GLSL ES 3.00, as far as the shaders of effects.cpp need it.
static std::string translate(const char* source, bool vertex)
{
	std::string text = source;
	replaceAll(text, "#version 120\n", "");
	replaceAll(text, "gl_TexCoord[0]", "v_tex0");
	if (vertex)
	{
		replaceAll(text, "varying ", "out ");
		replaceAll(text, "gl_FrontColor = gl_BackColor = gl_Color", "v_color = a_color");
		for (char unit = '0'; unit < '0' + UNITS; unit++)
			replaceAll(text, (std::string("gl_MultiTexCoord") + unit).c_str(), (std::string("a_tex") + unit).c_str());
		replaceAll(text, "gl_Vertex", "vec4(a_position, 1.0)");
		replaceAll(text, "ftransform()", "place3d()");
	}
	else
	{
		replaceAll(text, "varying ", "in ");
		replaceAll(text, "gl_Color", "v_color");
		replaceAll(text, "gl_FragColor", "o_color");
		replaceAll(text, "texture2DProj", "textureProj");
		replaceAll(text, "texture2D", "texture");
	}
	std::string head = "#version 300 es\n"
		"precision highp float;\nprecision highp int;\nprecision highp sampler2D;\n";
	if (vertex)
	{
		// The passes that draw a poly again compare for the same depth, so
		// every program has to work it out in the same way.
		head += "invariant gl_Position;\n"
			"layout(location = 0) in vec3 a_position;\n"
			"layout(location = 1) in vec4 a_color;\n"
			"layout(location = 2) in vec4 a_tex0;\n"
			"layout(location = 3) in vec4 a_tex1;\n"
			"layout(location = 4) in vec4 a_tex2;\n"
			"layout(location = 5) in vec4 a_tex3;\n"
			"layout(location = 6) in vec4 a_tex4;\n"
			"uniform mat4 u_matrix;\n"
			"vec4 place3d() {\n"
			"	vec4 p = u_matrix * vec4(a_position, 1.0);\n";
		if (!gHasClamp)
			head += "	p.z = clamp(p.z, -p.w, p.w);\n";
		head += "	return p;\n}\n";
	}
	// only when the shader has them, the two sides have to fit
	if (text.find("v_color") != std::string::npos)
		head += vertex ? "out vec4 v_color;\n" : "in vec4 v_color;\n";
	if (text.find("v_tex0") != std::string::npos)
		head += vertex ? "out vec4 v_tex0;\n" : "in vec4 v_tex0;\n";
	if (!vertex)
		head += "out vec4 o_color;\n";
	return head + text;
}

static std::map<GLuint, bool> gIsVertexShader;

static GLuint createShader(GLenum type)
{
	GLuint shader = glCreateShader(type);
	gIsVertexShader[shader] = type == GL_VERTEX_SHADER;
	return shader;
}

static void shaderSource(GLuint shader, GLsizei count, const GLchar* const* sources, const GLint*)
{
	std::string all;
	for (i32 i = 0; i < count; i++)
		all += sources[i];
	std::string text = translate(all.c_str(), gIsVertexShader[shader]);
	const char* pointer = text.c_str();
	glShaderSource(shader, 1, &pointer, 0);
}

static void useProgram(GLuint program)
{
	// WebGL gets it at the next draw or uniform
	gProgram = program;
	if (program && gUsed != program)
	{
		glUseProgram(program);
		gUsed = program;
	}
}

// the matrix and the program for the next draw
static void prepareProgram(void)
{
	GLuint program = gProgram ? gProgram : gFixed;
	if (gUsed != program)
	{
		glUseProgram(program);
		gUsed = program;
	}
	SProgram& p = gPrograms[program];
	if (!p.matrixVersion)
		p.matrix = glGetUniformLocation(program, "u_matrix");
	if (p.matrixVersion != gMatrixVersion)
	{
		p.matrixVersion = gMatrixVersion;
		if (p.matrix >= 0)
			glUniformMatrix4fv(p.matrix, 1, GL_FALSE, multiply(gProjection.back(), gModelView.back()).m);
	}
	if (program != gFixed)
		return;
	// x textured, y the texture replaces the color, z it replaces alpha
	i32 replace = gState.envMode == GL_REPLACE_ENV;
	i32 replaceAlpha = replace || (gState.envMode == GL_COMBINE && gState.combineAlpha == GL_REPLACE_ENV);
	static i32 last = -1;
	i32 wanted = gState.texture2d + 2 * replace + 4 * replaceAlpha;
	if (last != wanted)
	{
		last = wanted;
		glUniform4f(gFixedOptions, gState.texture2d, (f32)replace, (f32)replaceAlpha, 0.0f);
	}
	// x the limit, y 1 for GREATER, 0 for GEQUAL
	static f32 lastAlpha[2] = { -5.0f, -5.0f };
	f32 limit = gState.alphaTest ? gState.alphaRef : -1.0f;
	f32 greater = gState.alphaFunc == GL_GREATER ? 1.0f : 0.0f;
	if (lastAlpha[0] != limit || lastAlpha[1] != greater)
	{
		lastAlpha[0] = limit;
		lastAlpha[1] = greater;
		glUniform4f(gFixedAlpha, limit, greater, 0.0f, 0.0f);
	}
}

static void buildFixed(void)
{
	static const char* const sources[2] = {
		"#version 120\n"
		"void main() {\n"
		"	gl_FrontColor = gl_BackColor = gl_Color;\n"
		"	gl_TexCoord[0] = gl_MultiTexCoord0;\n"
		"	gl_Position = ftransform();\n"
		"}\n",
		"#version 120\n"
		"uniform sampler2D tex;\n"
		"uniform vec4 options, alpha;\n"
		"void main() {\n"
		"	vec4 c = gl_Color;\n"
		"	if (options.x > 0.5) {\n"
		"		vec4 t = texture2DProj(tex, gl_TexCoord[0]);\n"
		"		c.rgb = options.y > 0.5 ? t.rgb : c.rgb * t.rgb;\n"
		"		c.a = options.z > 0.5 ? t.a : c.a * t.a;\n"
		"	}\n"
		"	if (alpha.y > 0.5 ? c.a <= alpha.x : c.a < alpha.x) discard;\n"
		"	gl_FragColor = c;\n"
		"}\n" };
	gFixed = glCreateProgram();
	for (i32 i = 0; i < 2; i++)
	{
		GLuint shader = createShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
		shaderSource(shader, 1, &sources[i], 0);
		glCompileShader(shader);
		GLint ok = 0;
		glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
		if (!ok)
		{
			char log[1024] = "";
			glGetShaderInfoLog(shader, sizeof(log), 0, log);
			printf("Plat(web): shader failed: %s\n", log);
		}
		glAttachShader(gFixed, shader);
		glDeleteShader(shader);
	}
	glLinkProgram(gFixed);
	glUseProgram(gFixed);
	gUsed = gFixed;
	glUniform1i(glGetUniformLocation(gFixed, "tex"), 0);
	gFixedOptions = glGetUniformLocation(gFixed, "options");
	gFixedAlpha = glGetUniformLocation(gFixed, "alpha");
}

// ------------------------------------------------------------------ state

static void toggle(GLenum what, bool on)
{
	if (on)
		glEnable(what);
	else
		glDisable(what);
}

static bool* flagOf(GLenum what)
{
	switch (what)
	{
		case GL_TEXTURE_2D: return &gState.texture2d;
		case GL_ALPHA_TEST: return &gState.alphaTest;
		case GL_BLEND: return &gState.blend;
		case GL_DEPTH_TEST: return &gState.depthTest;
		case GL_CULL_FACE: return &gState.cull;
		case GL_SCISSOR_TEST: return &gState.scissorTest;
		case GL_POLYGON_OFFSET_FILL: return &gState.polygonOffset;
		case GL_DEPTH_CLAMP: return &gState.depthClamp;
		default: return 0;	// lighting, fog and the like are always off
	}
}

static void set(GLenum what, bool on)
{
	bool* flag = flagOf(what);
	if (!flag || *flag == on)
		return;
	*flag = on;
	if (what == GL_TEXTURE_2D || what == GL_ALPHA_TEST || (what == GL_DEPTH_CLAMP && !gHasClamp))
		return;
	toggle(what, on);
}

extern "C" void compat_glEnable(GLenum what) { set(what, true); }
extern "C" void compat_glDisable(GLenum what) { set(what, false); }

extern "C" GLboolean compat_glIsEnabled(GLenum what)
{
	bool* flag = flagOf(what);
	return flag && *flag;
}

extern "C" void compat_glAlphaFunc(GLenum func, GLfloat ref)
{
	gState.alphaFunc = func;
	gState.alphaRef = ref;
}

extern "C" void compat_glBlendFunc(GLenum source, GLenum target)
{
	if (gState.blendSource == source && gState.blendTarget == target)
		return;
	gState.blendSource = source;
	gState.blendTarget = target;
	glBlendFunc(source, target);
}

extern "C" void compat_glDepthFunc(GLenum func)
{
	if (gState.depthFunc == func)
		return;
	gState.depthFunc = func;
	glDepthFunc(func);
}

extern "C" void compat_glDepthMask(GLboolean on)
{
	on = on != 0;
	if (gState.depthMask == on)
		return;
	gState.depthMask = on;
	glDepthMask(on);
}

extern "C" void compat_glDepthRange(double zNear, double zFar)
{
	gState.depthNear = (f32)zNear;
	gState.depthFar = (f32)zFar;
	glDepthRangef(gState.depthNear, gState.depthFar);
}

extern "C" void compat_glClearDepth(double depth)
{
	gState.clearDepth = (f32)depth;
	glClearDepthf(gState.clearDepth);
}

extern "C" void compat_glClearColor(GLfloat r, GLfloat g, GLfloat b, GLfloat a)
{
	f32 color[4] = { r, g, b, a };
	memcpy(gState.clearColor, color, sizeof(color));
	glClearColor(r, g, b, a);
}

extern "C" void compat_glColorMask(GLboolean r, GLboolean g, GLboolean b, GLboolean a)
{
	GLboolean mask[4] = { r, g, b, a };
	memcpy(gState.colorMask, mask, sizeof(mask));
	glColorMask(r, g, b, a);
}

extern "C" void compat_glCullFace(GLenum face) { gState.cullFace = face; glCullFace(face); }
extern "C" void compat_glFrontFace(GLenum face) { gState.frontFace = face; glFrontFace(face); }
extern "C" void compat_glClear(GLbitfield mask) { glClear(mask); }
extern "C" void compat_glShadeModel(GLenum) {}

extern "C" void compat_glPolygonOffset(GLfloat factor, GLfloat units)
{
	gState.offsetFactor = factor;
	gState.offsetUnits = units;
	glPolygonOffset(factor, units);
}

extern "C" void compat_glViewport(GLint x, GLint y, GLsizei width, GLsizei height)
{
	GLint box[4] = { x, y, width, height };
	if (!memcmp(box, gState.viewport, sizeof(box)))
		return;
	memcpy(gState.viewport, box, sizeof(box));
	glViewport(x, y, width, height);
}

extern "C" void compat_glScissor(GLint x, GLint y, GLsizei width, GLsizei height)
{
	GLint box[4] = { x, y, width, height };
	memcpy(gState.scissor, box, sizeof(box));
	glScissor(x, y, width, height);
}

extern "C" void compat_glTexEnvi(GLenum, GLenum name, GLint value)
{
	// The other names always get the same values: the texture times the color.
	if (name == GL_TEXTURE_ENV_MODE)
		gState.envMode = value;
	else if (name == GL_COMBINE_ALPHA)
		gState.combineAlpha = value;
}

extern "C" void compat_glPushAttrib(GLbitfield) { gStates.push_back(gState); }

extern "C" void compat_glPopAttrib(void)
{
	SState old = gStates.back();
	gStates.pop_back();
	set(GL_TEXTURE_2D, old.texture2d);
	set(GL_ALPHA_TEST, old.alphaTest);
	set(GL_BLEND, old.blend);
	set(GL_DEPTH_TEST, old.depthTest);
	set(GL_CULL_FACE, old.cull);
	set(GL_SCISSOR_TEST, old.scissorTest);
	set(GL_POLYGON_OFFSET_FILL, old.polygonOffset);
	set(GL_DEPTH_CLAMP, old.depthClamp);
	compat_glBlendFunc(old.blendSource, old.blendTarget);
	compat_glDepthFunc(old.depthFunc);
	compat_glDepthMask(old.depthMask);
	compat_glDepthRange(old.depthNear, old.depthFar);
	compat_glClearDepth(old.clearDepth);
	compat_glClearColor(old.clearColor[0], old.clearColor[1], old.clearColor[2], old.clearColor[3]);
	compat_glColorMask(old.colorMask[0], old.colorMask[1], old.colorMask[2], old.colorMask[3]);
	compat_glPolygonOffset(old.offsetFactor, old.offsetUnits);
	compat_glCullFace(old.cullFace);
	compat_glFrontFace(old.frontFace);
	compat_glViewport(old.viewport[0], old.viewport[1], old.viewport[2], old.viewport[3]);
	compat_glScissor(old.scissor[0], old.scissor[1], old.scissor[2], old.scissor[3]);
	for (i32 i = 0; i < 8; i++)
		if (gState.textures[i] != old.textures[i])
		{
			glActiveTexture(GL_TEXTURE0 + i);
			glBindTexture(GL_TEXTURE_2D, old.textures[i]);
		}
	glActiveTexture(old.activeTexture);
	gState = old;
}

extern "C" void compat_glGetIntegerv(GLenum name, GLint* out)
{
	switch (name)
	{
		case GL_VIEWPORT: memcpy(out, gState.viewport, sizeof(gState.viewport)); break;
		case GL_SCISSOR_BOX: memcpy(out, gState.scissor, sizeof(gState.scissor)); break;
		case GL_MATRIX_MODE: *out = gState.matrixMode; break;
		case GL_SAMPLE_BUFFERS_OLD: *out = gSamples > 0; break;
		case GL_SAMPLES_OLD: *out = gSamples; break;
		case GL_TEXTURE_BINDING_2D: *out = gState.textures[gState.activeTexture - GL_TEXTURE0]; break;
		case GL_DEPTH_FUNC: *out = gState.depthFunc; break;
		case GL_DEPTH_WRITEMASK: *out = gState.depthMask; break;
		default: glGetIntegerv(name, out); break;
	}
}

extern "C" void compat_glGetFloatv(GLenum name, GLfloat* out) { glGetFloatv(name, out); }

extern "C" void compat_glGetBooleanv(GLenum name, GLboolean* out)
{
	if (name == GL_DEPTH_WRITEMASK)
		*out = gState.depthMask;
	else
		glGetBooleanv(name, out);
}

extern "C" const GLubyte* compat_glGetString(GLenum name)
{
	// the version whose functions are here, the callers test it
	return name == GL_VERSION ? (const GLubyte*)"3.0 on WebGL 2" : glGetString(name);
}

// --------------------------------------------------------------- textures

static void activeTexture(GLenum unit)
{
	if (gState.activeTexture == unit)
		return;
	gState.activeTexture = unit;
	glActiveTexture(unit);
}

extern "C" void compat_glBindTexture(GLenum target, GLuint texture)
{
	GLuint& bound = gState.textures[gState.activeTexture - GL_TEXTURE0];
	if (bound == texture)
		return;
	bound = texture;
	glBindTexture(target, texture);
}

extern "C" void compat_glGenTextures(GLsizei count, GLuint* out) { glGenTextures(count, out); }

extern "C" void compat_glDeleteTextures(GLsizei count, const GLuint* textures)
{
	for (i32 i = 0; i < count; i++)
	{
		gIsDepth.erase(textures[i]);
		for (i32 unit = 0; unit < 8; unit++)
			if (gState.textures[unit] == textures[i])
				gState.textures[unit] = 0;
		for (size_t k = 0; k < gStates.size(); k++)
			for (i32 unit = 0; unit < 8; unit++)
				if (gStates[k].textures[unit] == textures[i])
					gStates[k].textures[unit] = 0;
	}
	glDeleteTextures(count, textures);
}

extern "C" void compat_glTexParameteri(GLenum target, GLenum name, GLint value) { glTexParameteri(target, name, value); }
extern "C" void compat_glTexParameterf(GLenum target, GLenum name, GLfloat value) { glTexParameterf(target, name, value); }

extern "C" void compat_glPixelStorei(GLenum name, GLint value)
{
	if (name == GL_UNPACK_ROW_LENGTH)
		gRowLength = value;
}

static u32 rgba(u32 r, u32 g, u32 b, u32 a) { return r | g << 8 | b << 16 | a << 24; }

// WebGL takes none of the pixel formats of the game.
extern "C" void compat_glTexImage2D(GLenum target, GLint level, GLint internal, GLsizei width, GLsizei height,
	GLint border, GLenum format, GLenum type, const void* pixels)
{
	gIsDepth[gState.textures[gState.activeTexture - GL_TEXTURE0]] = format == GL_DEPTH_COMPONENT;
	if (!pixels)
	{
		glTexImage2D(target, level, internal, width, height, border, format, type, 0);
		return;
	}
	static std::vector<u32> buffer;
	buffer.resize(width * height);
	i32 row = gRowLength ? gRowLength : width;
	for (i32 y = 0; y < height; y++)
	{
		u32* out = &buffer[y * width];
		const u16* small = (const u16*)pixels + y * row;
		const u32* big = (const u32*)pixels + y * row;
		for (i32 x = 0; x < width; x++)
		{
			u32 p = type == GL_8888_REV || type == GL_UNSIGNED_BYTE ? big[x] : small[x];
			switch (type)
			{
				case GL_UNSIGNED_SHORT_5_6_5:
					out[x] = rgba((p >> 11) * 255 / 31, (p >> 5 & 63) * 255 / 63, (p & 31) * 255 / 31, 255);
					break;
				case GL_1555_REV:
					out[x] = rgba((p >> 10 & 31) * 255 / 31, (p >> 5 & 31) * 255 / 31, (p & 31) * 255 / 31, (p >> 15) * 255);
					break;
				case GL_4444_REV:
					out[x] = rgba((p >> 8 & 15) * 17, (p >> 4 & 15) * 17, (p & 15) * 17, (p >> 12) * 17);
					break;
				default:	// BGRA bytes
					out[x] = rgba(p >> 16 & 255, p >> 8 & 255, p & 255, p >> 24);
					break;
			}
		}
	}
	glTexImage2D(target, level, GL_RGBA8, width, height, border, GL_RGBA, GL_UNSIGNED_BYTE, &buffer[0]);
}

// ------------------------------------------------------------ framebuffers

static void bindFramebuffer(GLenum target, GLuint framebuffer)
{
	gBound = framebuffer;
	glBindFramebuffer(target, framebuffer ? framebuffer : gScene);
}

// glBlitFramebuffer looks at the scissor box
static void blit(GLuint from, GLuint to, GLint x, GLint y, GLint toX, GLint toY, GLsizei width, GLsizei height, GLbitfield what)
{
	if (gState.scissorTest)
		glDisable(GL_SCISSOR_TEST);
	glBindFramebuffer(GL_READ_FRAMEBUFFER, from);
	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, to);
	glBlitFramebuffer(x, y, x + width, y + height, toX, toY, toX + width, toY + height, what, GL_NEAREST);
	if (gState.scissorTest)
		glEnable(GL_SCISSOR_TEST);
	bindFramebuffer(GL_FRAMEBUFFER, gBound);
}

// From the scene to the bound texture, color or depth.
extern "C" void compat_glCopyTexSubImage2D(GLenum, GLint, GLint toX, GLint toY, GLint x, GLint y, GLsizei width, GLsizei height)
{
	GLuint texture = gState.textures[gState.activeTexture - GL_TEXTURE0];
	bool depth = gIsDepth[texture];
	GLbitfield what = depth ? GL_DEPTH_BUFFER_BIT : GL_COLOR_BUFFER_BIT;
	GLuint from = gScene;
	if (gSamples && (x != toX || y != toY))
	{
		// samples can only be put together at the same place
		blit(gScene, gFlat, x, y, x, y, width, height, what);
		from = gFlat;
	}
	glBindFramebuffer(GL_FRAMEBUFFER, gCopy);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, depth ? 0 : texture, 0);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth ? texture : 0, 0);
	blit(from, gCopy, x, y, toX, toY, width, height, what);
}

extern "C" void compat_glDrawBuffer(GLenum buffer) { glDrawBuffers(1, &buffer); }
extern "C" void compat_glReadBuffer(GLenum buffer) { glReadBuffer(buffer); }

extern "C" void compat_glReadPixels(GLint x, GLint y, GLsizei width, GLsizei height, GLenum, GLenum, void* out)
{
	// always BGR bytes
	std::vector<u8> buffer(width * height * 4);
	blit(gScene, gFlat, 0, 0, 0, 0, gWidth, gHeight, GL_COLOR_BUFFER_BIT);
	glBindFramebuffer(GL_FRAMEBUFFER, gFlat);
	glReadPixels(x, y, width, height, GL_RGBA, GL_UNSIGNED_BYTE, &buffer[0]);
	bindFramebuffer(GL_FRAMEBUFFER, gBound);
	for (i32 i = 0; i < width * height; i++)
		for (i32 k = 0; k < 3; k++)
			((u8*)out)[i * 3 + k] = buffer[i * 4 + 2 - k];
}

static void allocateScene(void)
{
	glBindRenderbuffer(GL_RENDERBUFFER, gSceneColor);
	glRenderbufferStorageMultisample(GL_RENDERBUFFER, gSamples, GL_RGBA8, gWidth, gHeight);
	glBindRenderbuffer(GL_RENDERBUFFER, gSceneDepth);
	glRenderbufferStorageMultisample(GL_RENDERBUFFER, gSamples, GL_DEPTH_COMPONENT24, gWidth, gHeight);
	glBindRenderbuffer(GL_RENDERBUFFER, gFlatColor);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, gWidth, gHeight);
	glBindRenderbuffer(GL_RENDERBUFFER, gFlatDepth);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, gWidth, gHeight);
	glBindRenderbuffer(GL_RENDERBUFFER, 0);
	for (i32 i = 0; i < 2; i++)
	{
		glBindFramebuffer(GL_FRAMEBUFFER, i ? gFlat : gScene);
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, i ? gFlatColor : gSceneColor);
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, i ? gFlatDepth : gSceneDepth);
	}
	GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
	if (status != GL_FRAMEBUFFER_COMPLETE)
		printf("Plat(web): the framebuffer is not complete (%x)\n", status);
	bindFramebuffer(GL_FRAMEBUFFER, gBound);
}

// --------------------------------------------------------------- vertices

extern "C" void compat_glEnableClientState(GLenum what)
{
	if (what == GL_VERTEX_ARRAY)
		gArrays.position.on = true;
	else if (what == GL_COLOR_ARRAY)
		gArrays.color.on = true;
	else if (what == GL_TEXTURE_COORD_ARRAY)
		gArrays.tex[gArrays.unit].on = true;
}

static void setArray(SArray& array, i32 size, GLenum type, i32 stride, const void* data)
{
	array.size = size;
	array.type = type;
	array.stride = stride;
	array.data = (const u8*)data;
}

extern "C" void compat_glVertexPointer(GLint size, GLenum type, GLsizei stride, const void* data)
{
	setArray(gArrays.position, size, type, stride, data);
}

extern "C" void compat_glColorPointer(GLint size, GLenum type, GLsizei stride, const void* data)
{
	setArray(gArrays.color, size, type, stride, data);
}

extern "C" void compat_glTexCoordPointer(GLint size, GLenum type, GLsizei stride, const void* data)
{
	setArray(gArrays.tex[gArrays.unit], size, type, stride, data);
}

static void clientActiveTexture(GLenum unit) { gArrays.unit = unit - GL_TEXTURE0; }
extern "C" void compat_glPushClientAttrib(GLbitfield) { gArrayStack.push_back(gArrays); }

extern "C" void compat_glPopClientAttrib(void)
{
	gArrays = gArrayStack.back();
	gArrayStack.pop_back();
}

// All arrays of one draw are parts of the same struct.
extern "C" void compat_glDrawArrays(GLenum mode, GLint first, GLsizei count)
{
	if (count <= 0 || !gArrays.position.on)
		return;
	SArray* arrays[2 + UNITS] = { &gArrays.position, &gArrays.color };
	for (i32 i = 0; i < UNITS; i++)
		arrays[2 + i] = &gArrays.tex[i];
	const u8* start = gArrays.position.data;
	i32 stride = gArrays.position.stride;
	for (i32 i = 0; i < 2 + UNITS; i++)
		if (arrays[i]->on && arrays[i]->data < start)
			start = arrays[i]->data;

	// Big draws go in parts, whole triangles each.
	i32 most = STREAM_SIZE / stride / 3 * 3;
	while (count > 0)
	{
		i32 now = count > most ? most : count;
		// the last vertex may end before the struct does
		i32 last = 0;
		for (i32 i = 0; i < 2 + UNITS; i++)
			if (arrays[i]->on)
			{
				i32 end = (i32)(arrays[i]->data - start) + arrays[i]->size * (arrays[i]->type == GL_FLOAT ? 4 : 1);
				if (end > last)
					last = end;
			}
		i32 bytes = (now - 1) * stride + last;
		if (gStreamAt + bytes > STREAM_SIZE)
		{
			glBufferData(GL_ARRAY_BUFFER, STREAM_SIZE, 0, GL_STREAM_DRAW);
			gStreamAt = 0;
		}
		glBufferSubData(GL_ARRAY_BUFFER, gStreamAt, bytes, start + (size_t)first * stride);
		static bool on[2 + UNITS];
		for (i32 i = 0; i < 2 + UNITS; i++)
		{
			const SArray& a = *arrays[i];
			if (a.on != on[i])
			{
				on[i] = a.on;
				if (a.on)
					glEnableVertexAttribArray(i);
				else
				{
					glDisableVertexAttribArray(i);
					glVertexAttrib4f(i, 1.0f, 1.0f, 1.0f, 1.0f);
				}
			}
			if (a.on)
				glVertexAttribPointer(i, a.size, a.type, a.type == GL_UNSIGNED_BYTE, stride,
					(const void*)(size_t)(gStreamAt + (a.data - start)));
		}
		prepareProgram();
		glDrawArrays(mode, 0, now);
		gStreamAt = (gStreamAt + bytes + 15) & ~15;
		first += now;
		count -= now;
	}
}

struct SCorner
{
	f32 tex[2], at[3];
};
static SCorner gCorners[4];
static i32 gCornerCount;
static f32 gCornerTex[2];

extern "C" void compat_glBegin(GLenum) { gCornerCount = 0; }

extern "C" void compat_glTexCoord2f(GLfloat u, GLfloat v)
{
	gCornerTex[0] = u;
	gCornerTex[1] = v;
}

extern "C" void compat_glVertex2f(GLfloat x, GLfloat y)
{
	// only single quads are drawn this way
	if (gCornerCount == 4)
		return;
	SCorner corner = { { gCornerTex[0], gCornerTex[1] }, { x, y, 0.0f } };
	gCorners[gCornerCount++] = corner;
}

extern "C" void compat_glEnd(void)
{
	SArrays old = gArrays;
	memset(&gArrays, 0, sizeof(gArrays));
	gArrays.position.on = gArrays.tex[0].on = true;
	setArray(gArrays.position, 3, GL_FLOAT, sizeof(SCorner), gCorners[0].at);
	setArray(gArrays.tex[0], 2, GL_FLOAT, sizeof(SCorner), gCorners[0].tex);
	compat_glDrawArrays(GL_TRIANGLE_FAN, 0, gCornerCount);
	gArrays = old;
}

// ---------------------------------------------------------------- outside

i32 WebGl_Start(i32 width, i32 height, i32 samples)
{
	if (!spidey_gl_create(width, height))
		return 0;
	gHasClamp = spidey_gl_extension("EXT_depth_clamp") != 0;
	if (!spidey_gl_extension("EXT_color_buffer_float"))
		printf("Plat(web): no float framebuffers, the effects stay off\n");
	GLint most = 0;
	glGetIntegerv(GL_MAX_SAMPLES, &most);
	gSamples = samples > most ? most : samples > 1 ? samples : 0;
	gWidth = width;
	gHeight = height;

	memset(&gState, 0, sizeof(gState));
	gState.alphaFunc = GL_ALWAYS;
	gState.blendSource = GL_ONE;
	gState.depthFunc = GL_LESS;
	gState.cullFace = GL_BACK;
	gState.frontFace = GL_CCW;
	gState.activeTexture = GL_TEXTURE0;
	gState.depthMask = 1;
	memset(gState.colorMask, 1, sizeof(gState.colorMask));
	gState.depthFar = gState.clearDepth = 1.0f;
	gState.viewport[2] = gState.scissor[2] = width;
	gState.viewport[3] = gState.scissor[3] = height;
	gState.envMode = GL_MODULATE;
	gState.combineAlpha = GL_MODULATE;
	gState.matrixMode = GL_MODELVIEW;
	gProjection.assign(1, identity());
	gModelView.assign(1, identity());

	glGenVertexArrays(1, &gVertexArray);
	glBindVertexArray(gVertexArray);
	glGenBuffers(1, &gStream);
	glBindBuffer(GL_ARRAY_BUFFER, gStream);
	glBufferData(GL_ARRAY_BUFFER, STREAM_SIZE, 0, GL_STREAM_DRAW);
	for (i32 i = 0; i < 2 + UNITS; i++)
		glVertexAttrib4f(i, 1.0f, 1.0f, 1.0f, 1.0f);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

	GLuint framebuffers[3], renderbuffers[4];
	glGenFramebuffers(3, framebuffers);
	glGenRenderbuffers(4, renderbuffers);
	gScene = framebuffers[0];
	gFlat = framebuffers[1];
	gCopy = framebuffers[2];
	gSceneColor = renderbuffers[0];
	gSceneDepth = renderbuffers[1];
	gFlatColor = renderbuffers[2];
	gFlatDepth = renderbuffers[3];
	allocateScene();
	buildFixed();
	return 1;
}

i32 WebGl_Samples(void) { return gSamples; }
bool WebGl_HasAnisotropy(void) { return spidey_gl_extension("EXT_texture_filter_anisotropic") != 0; }

void WebGl_Resize(i32 width, i32 height)
{
	if (width == gWidth && height == gHeight)
		return;
	gWidth = width;
	gHeight = height;
	spidey_gl_resize(width, height);
	allocateScene();
}

void WebGl_Present(void)
{
	GLuint from = gScene;
	if (gSamples)
	{
		// the window has another format, so the samples need a step between
		blit(gScene, gFlat, 0, 0, 0, 0, gWidth, gHeight, GL_COLOR_BUFFER_BIT);
		from = gFlat;
	}
	blit(from, 0, 0, 0, 0, 0, gWidth, gHeight, GL_COLOR_BUFFER_BIT);
	static i32 errors;
	GLenum error;
	while (errors < 20 && !(gWebState[WEB_SHOWN] % 60) && (error = glGetError()))
	{
		errors++;
		printf("Plat(web): WebGL error %x\n", error);
	}
	spidey_present();
}

void* WebGl_Find(const char* name)
{
#define SAME(function) { #function, (void*)function }
	static const struct { const char* name; void* function; } table[] = {
		{ "glCreateShader", (void*)createShader },
		{ "glShaderSource", (void*)shaderSource },
		{ "glUseProgram", (void*)useProgram },
		{ "glBindFramebuffer", (void*)bindFramebuffer },
		{ "glActiveTexture", (void*)activeTexture },
		{ "glClientActiveTexture", (void*)clientActiveTexture },
		SAME(glCompileShader), SAME(glGetShaderiv), SAME(glGetShaderInfoLog), SAME(glDeleteShader),
		SAME(glCreateProgram), SAME(glAttachShader), SAME(glLinkProgram), SAME(glGetProgramiv),
		SAME(glGetUniformLocation), SAME(glUniform1i), SAME(glUniform2f), SAME(glUniform4f),
		SAME(glUniform3fv), SAME(glUniform4fv), SAME(glGenFramebuffers), SAME(glFramebufferTexture2D),
		SAME(glCheckFramebufferStatus), SAME(glGenerateMipmap),
	};
#undef SAME
	for (u32 i = 0; i < sizeof(table) / sizeof(table[0]); i++)
		if (!strcmp(table[i].name, name))
			return table[i].function;
	return 0;
}

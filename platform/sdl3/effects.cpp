// Extra lighting for levels, the original game has none of this:
//   smooth light      the light of a wall spreads over the whole quad, and the
//                     characters get their light on every pixel
//   contact shadows   darker corners and ground under objects, worked out from
//                     the depth buffer after the solid polys
//   cast shadows      the shape of the characters on the ground and walls
//   haze              far buildings take on the color of the sky near the
//                     horizon, and the sky gets smooth color steps
//   glow              bright areas shine a little, added before the panel
//
// SPIDEY_EFFECTS=0 turns off the contact shadows and the glow,
// SPIDEY_SMOOTH_LIGHT=0 the smooth light, SPIDEY_SHADOWS=0 the cast shadows, SPIDEY_HAZE=0 the haze and
// SPIDEY_SOFT_SMOKE=0 the soft smoke.

#include "effects.h"
#include "../plat.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <SDL3/SDL_opengl_glext.h>

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// not in every version of the SDL header
typedef void (APIENTRY *FMultiTexCoord4f)(GLenum, GLfloat, GLfloat, GLfloat, GLfloat);

#define GL_FUNCTIONS(X) \
	X(PFNGLCREATESHADERPROC, glCreateShader) \
	X(PFNGLSHADERSOURCEPROC, glShaderSource) \
	X(PFNGLCOMPILESHADERPROC, glCompileShader) \
	X(PFNGLGETSHADERIVPROC, glGetShaderiv) \
	X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) \
	X(PFNGLDELETESHADERPROC, glDeleteShader) \
	X(PFNGLCREATEPROGRAMPROC, glCreateProgram) \
	X(PFNGLATTACHSHADERPROC, glAttachShader) \
	X(PFNGLLINKPROGRAMPROC, glLinkProgram) \
	X(PFNGLGETPROGRAMIVPROC, glGetProgramiv) \
	X(PFNGLUSEPROGRAMPROC, glUseProgram) \
	X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) \
	X(PFNGLUNIFORM1IPROC, glUniform1i) \
	X(PFNGLUNIFORM2FPROC, glUniform2f) \
	X(PFNGLUNIFORM4FPROC, glUniform4f) \
	X(PFNGLUNIFORM3FVPROC, glUniform3fv) \
	X(FMultiTexCoord4f, glMultiTexCoord4f) \
	X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers) \
	X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) \
	X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D) \
	X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus) \
	X(PFNGLACTIVETEXTUREPROC, glActiveTexture)

#define DECLARE(type, name) static type p_##name;
GL_FUNCTIONS(DECLARE)
#undef DECLARE

static i32 gReady;
static i32 gX, gY, gW, gH;
static GLuint gShadowProgram, gShadowBlurProgram, gBrightProgram, gBlurProgram, gCopyProgram;
static GLuint gHorizonProgram, gHazeProgram, gSmokeProgram, gCastProgram;
// distance per depth step of the copy in gDepthTexture, 0 when there is none
static f32 gSmokeRange;
static GLuint gDepthTexture, gColorTexture, gSolidTexture, gShadowTexture, gGlowTexture[2], gHorizonTexture;
static GLuint gFramebuffer, gCastFramebuffer, gCastTexture;
static i32 gTextureW, gTextureH;

static const char* const VERTEX =
	"#version 120\n"
	"varying vec2 uv;\n"
	"void main() { uv = gl_MultiTexCoord0.xy; gl_Position = gl_Vertex; }\n";

// camera.x near plane, .y depth range, .z width / focal length, .w height / focal length
static const char* const SHADOW =
	"#version 120\n"
	"varying vec2 uv;\n"
	"uniform sampler2D depthTex;\n"
	"uniform vec4 camera;\n"
	"vec3 at(vec2 p) {\n"
	"	float z = camera.x + texture2D(depthTex, p).r * camera.y;\n"
	"	return vec3((p - 0.5) * camera.zw * z, z);\n"
	"}\n"
	"void main() {\n"
	"	vec3 c = at(uv);\n"
	"	gl_FragColor = vec4(1.0);\n"
	"	if (c.z < camera.x * 1.5 || c.z > 16000.0) return;\n"
	// Some pixels apart, because the depth has small steps. Both sides together
	// when they are on the same surface.
	"	vec2 px = vec2(dFdx(uv.x), dFdy(uv.y)) * 3.0;\n"
	"	vec3 l = c - at(uv - vec2(px.x, 0.0)), r = at(uv + vec2(px.x, 0.0)) - c;\n"
	"	vec3 d = c - at(uv - vec2(0.0, px.y)), u = at(uv + vec2(0.0, px.y)) - c;\n"
	"	vec3 across = abs(l.z - r.z) < 0.004 * c.z ? l + r : abs(l.z) < abs(r.z) ? l : r;\n"
	"	vec3 along = abs(d.z - u.z) < 0.004 * c.z ? d + u : abs(d.z) < abs(u.z) ? d : u;\n"
	"	vec3 n = normalize(cross(across, along));\n"
	"	if (n.z > 0.0) n = -n;\n"
	"	float radius = 70.0;\n"
	"	vec2 reach = min(radius / (camera.zw * c.z), vec2(0.12));\n"
	"	float turn = 6.2832 * fract(52.9829 * fract(dot(gl_FragCoord.xy, vec2(0.06711, 0.00584))));\n"
	"	float sum = 0.0;\n"
	"	for (int i = 0; i < 14; i++) {\n"
	"		float f = (float(i) + 0.5) / 14.0;\n"
	"		float a = turn + float(i) * 2.39996;\n"
	"		vec3 v = at(uv + vec2(cos(a), sin(a)) * reach * sqrt(f)) - c;\n"
	"		float len = length(v) + 0.001;\n"
	"		sum += max(dot(v / len, n) - 0.12, 0.0) * max(1.0 - len / (radius * 1.5), 0.0);\n"
	"	}\n"
	// The same again, wider and weaker, for rooms, ledges and big objects. The
	// game moves the depth of some floor polys, so close steps do not count.
	"	float wide = 0.0;\n"
	"	radius = 330.0;\n"
	"	reach = min(radius / (camera.zw * c.z), vec2(0.22));\n"
	"	for (int i = 0; i < 14; i++) {\n"
	"		float a = turn + 1.2 + float(i) * 2.39996;\n"
	"		vec3 v = at(uv + vec2(cos(a), sin(a)) * reach * sqrt((float(i) + 0.5) / 14.0)) - c;\n"
	"		float len = length(v) + 0.001;\n"
	"		wide += max(dot(v / len, n) - 0.16, 0.0) * smoothstep(40.0, 130.0, len) * max(1.0 - len / (radius * 1.5), 0.0);\n"
	"	}\n"
	"	float light = (1.0 - min(sum / 14.0 * 2.4, 0.6)) * (1.0 - min(wide / 14.0 * 2.0, 0.4));\n"
	"	float dark = (1.0 - light) * (1.0 - smoothstep(9000.0, 16000.0, c.z));\n"
	"	gl_FragColor = vec4(vec3(1.0 - dark), 1.0);\n"
	"}\n";

// Smooths the noise, but not across the edge of an object.
static const char* const SHADOW_BLUR =
	"#version 120\n"
	"varying vec2 uv;\n"
	"uniform sampler2D depthTex, tex;\n"
	"uniform vec4 camera;\n"
	"uniform vec2 texel;\n"
	"float depth(vec2 p) { return camera.x + texture2D(depthTex, p).r * camera.y; }\n"
	"void main() {\n"
	"	float z = depth(uv), sum = 0.0, weight = 0.0;\n"
	"	for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) {\n"
	"		vec2 p = uv + vec2(float(x), float(y)) * texel;\n"
	"		float w = max(0.001, 1.0 - abs(depth(p) - z) / (0.03 * z + 8.0));\n"
	"		sum += texture2D(tex, p).r * w;\n"
	"		weight += w;\n"
	"	}\n"
	"	gl_FragColor = vec4(vec3(sum / weight), 1.0);\n"
	"}\n";

static const char* const BRIGHT =
	"#version 120\n"
	"varying vec2 uv;\n"
	"uniform sampler2D tex, solidTex;\n"
	"uniform vec2 texel;\n"
	"vec3 four(sampler2D t) {\n"
	"	return 0.25 * (texture2D(t, uv + texel).rgb + texture2D(t, uv - texel).rgb\n"
	"		+ texture2D(t, uv + vec2(texel.x, -texel.y)).rgb + texture2D(t, uv + vec2(-texel.x, texel.y)).rgb);\n"
	"}\n"
	"void main() {\n"
	"	vec3 c = four(tex), added = max(c - four(solidTex), 0.0);\n"
	"	float light = max(c.r, max(c.g, c.b)), color = light - min(c.r, min(c.g, c.b));\n"
	"	float more = max(added.r, max(added.g, added.b));\n"
	// a lamp or a sign has a strong color, a white wall or the sky does not
	"	vec3 bright = c * smoothstep(0.6, 1.0, light) * mix(0.12, 0.3, color);\n"
	"	gl_FragColor = vec4(bright + added * smoothstep(0.1, 0.5, more) * 0.55, 1.0);\n"
	"}\n";

static const char* const BLUR =
	"#version 120\n"
	"varying vec2 uv;\n"
	"uniform sampler2D tex;\n"
	"uniform vec2 texel;\n"
	"void main() {\n"
	"	vec3 c = texture2D(tex, uv).rgb * 0.227;\n"
	"	c += (texture2D(tex, uv + texel * 1.385).rgb + texture2D(tex, uv - texel * 1.385).rgb) * 0.316;\n"
	"	c += (texture2D(tex, uv + texel * 3.231).rgb + texture2D(tex, uv - texel * 3.231).rgb) * 0.0703;\n"
	"	gl_FragColor = vec4(c, 1.0);\n"
	"}\n";

// The noise hides the color steps of an 8 bit picture.
#define NOISE \
	"float noise(vec2 p) { return fract(52.9829 * fract(dot(p, vec2(0.06711, 0.00584)))); }\n"

static const char* const COPY =
	"#version 120\n"
	"varying vec2 uv;\n"
	"uniform sampler2D tex;\n"
	NOISE
	"void main() {\n"
	"	vec3 c = texture2D(tex, uv).rgb;\n"
	"	gl_FragColor = vec4(c + noise(gl_FragCoord.xy) / 255.0 - 0.5 / 255.0, 1.0);\n"
	"}\n";

// Nothing in a level is this far away, only the sky.
#define SKY \
	"uniform sampler2D depthTex, tex;\n" \
	"uniform vec4 camera;\n" \
	"float depth(vec2 p) { return camera.x + texture2D(depthTex, p).r * camera.y; }\n" \
	"bool sky(vec2 p) { return depth(p) > 400000.0; }\n"

// Average color of the sky close to the horizon, drawn into one pixel and
// mixed with the last frames. No sky in the picture keeps the old color.
static const char* const HORIZON =
	"#version 120\n"
	SKY
	"uniform vec4 up;\n"
	"void main() {\n"
	"	vec3 sum = vec3(0.0);\n"
	"	float weight = 0.0;\n"
	"	for (int y = 0; y < 24; y++) for (int x = 0; x < 16; x++) {\n"
	"		vec2 p = (vec2(float(x), float(y)) + 0.5) / vec2(16.0, 24.0);\n"
	"		if (!sky(p)) continue;\n"
	"		float height = dot(normalize(vec3((p - 0.5) * camera.zw, 1.0)), up.xyz);\n"
	"		float w = exp(-abs(height + 0.08) * 14.0);\n"
	"		sum += texture2D(tex, p).rgb * w;\n"
	"		weight += w;\n"
	"	}\n"
	"	gl_FragColor = weight > 0.02 ? vec4(sum / weight, up.w) : vec4(0.0);\n"
	"}\n";

static const char* const HAZE =
	"#version 120\n"
	"varying vec2 uv;\n"
	SKY
	NOISE
	"uniform sampler2D horizonTex;\n"
	"uniform vec2 texel;\n"
	"void main() {\n"
	"	float n = noise(gl_FragCoord.xy);\n"
	"	float z = depth(uv);\n"
	"	if (z <= 400000.0) {\n"
	"		float far = max(z - 2500.0, 0.0) / 11000.0;\n"
	"		gl_FragColor = vec4(texture2D(horizonTex, vec2(0.5)).rgb, 0.6 * (1.0 - exp(-far)) + (n - 0.5) / 255.0);\n"
	"		return;\n"
	"	}\n"
	"	vec3 c = texture2D(tex, uv).rgb, sum = c;\n"
	"	float count = 1.0;\n"
	"	for (int i = 0; i < 12; i++) {\n"
	"		float a = 6.2832 * n + float(i) * 2.39996;\n"
	"		vec2 p = uv + vec2(cos(a), sin(a)) * texel * 22.0 * sqrt((float(i) + 0.5) / 12.0);\n"
	"		vec3 s = texture2D(tex, p).rgb, d = abs(s - c);\n"
	"		if (max(d.r, max(d.g, d.b)) < 0.014 && sky(p)) { sum += s; count += 1.0; }\n"
	"	}\n"
	"	gl_FragColor = vec4(sum / count + (n - 0.5) / 255.0, 1.0);\n"
	"}\n";

static const char* const CAST_VERTEX =
	"#version 120\n"
	"varying vec3 place;\n"
	"void main() { place = gl_MultiTexCoord0.xyz; gl_Position = ftransform(); }\n";

// place is linear in the picture: view x, view y, 1 / distance
// lightX, lightY, lightZ: axes of the light, .w is where the map starts
// size.x width of the map, .y its depth
static const char* const CAST =
	"#version 120\n"
	"varying vec3 place;\n"
	"uniform sampler2D tex;\n"
	"uniform vec4 lightX, lightY, lightZ, size;\n"
	NOISE
	"void main() {\n"
	"	vec3 c = vec3(place.xy, 1.0) / place.z;\n"
	"	vec3 n = normalize(cross(dFdx(c), dFdy(c)));\n"
	"	if (dot(n, c) > 0.0) n = -n;\n"
	"	float facing = smoothstep(0.05, 0.3, -dot(n, lightZ.xyz));\n"
	"	vec3 p = vec3(dot(c, lightX.xyz) - lightX.w, dot(c, lightY.xyz) - lightY.w, dot(c, lightZ.xyz) - lightZ.w);\n"
	"	vec2 m = p.xy / size.x;\n"
	"	float turn = 6.2832 * noise(gl_FragCoord.xy), sum = 0.0;\n"
	"	for (int i = 0; i < 16; i++) {\n"
	"		float a = turn + float(i) * 2.39996;\n"
	"		vec2 q = m + vec2(cos(a), sin(a)) * sqrt((float(i) + 0.5) / 16.0) * 5.0 / size.x;\n"
	"		float s = texture2D(tex, q).r;\n"
	"		float gap = p.z - s * size.y;\n"
	"		if (s < 1.0) sum += smoothstep(-6.0, 0.0, gap) * (1.0 - smoothstep(500.0, 1600.0, gap));\n"
	"	}\n"
	"	float dark = 0.5 * sum / 16.0 * facing;\n"
	"	gl_FragColor = vec4(vec3(1.0 - dark), 1.0);\n"
	"}\n";

static const char* const SMOKE_VERTEX =
	"#version 120\n"
	"void main() {\n"
	"	gl_FrontColor = gl_BackColor = gl_Color;\n"
	"	gl_TexCoord[0] = gl_MultiTexCoord0;\n"
	"	gl_Position = ftransform();\n"
	"}\n";

// options.x textured, .y vertex alpha counts, .z distance per depth step
static const char* const SMOKE =
	"#version 120\n"
	"uniform sampler2D tex, depthTex;\n"
	"uniform vec4 options, view;\n"
	"void main() {\n"
	"	vec4 c = gl_Color;\n"
	"	if (options.x > 0.5) {\n"
	"		vec4 t = texture2DProj(tex, gl_TexCoord[0]);\n"
	"		c = vec4(c.rgb * t.rgb, options.y > 0.5 ? c.a * t.a : t.a);\n"
	"	}\n"
	"	float scene = texture2D(depthTex, (gl_FragCoord.xy - view.xy) / view.zw).r;\n"
	"	c.a *= smoothstep(-25.0, 35.0, (scene - gl_FragCoord.z) * options.z);\n"
	"	gl_FragColor = c;\n"
	"}\n";

// All that is linear on the poly is multiplied with 1 / distance here and
// divided again for the pixel. The corners are the same for the whole poly.
static const char* const SMOOTH_VERTEX =
	"#version 120\n"
	"varying vec4 at, cornerA, cornerB, cornerC;\n"
	"void main() {\n"
	"	gl_FrontColor = gl_BackColor = gl_Color;\n"
	"	gl_TexCoord[0] = gl_MultiTexCoord0;\n"
	"	at = gl_MultiTexCoord1;\n"
	"	cornerA = gl_MultiTexCoord2;\n"
	"	cornerB = gl_MultiTexCoord3;\n"
	"	cornerC = gl_MultiTexCoord4;\n"
	"	gl_Position = ftransform();\n"
	"}\n";

// options.x textured, .y vertex alpha counts
#define SMOOTH_END \
	NOISE \
	"uniform sampler2D tex;\n" \
	"uniform vec4 options;\n" \
	"void finish(vec3 light) {\n" \
	"	vec4 c = vec4(clamp(light, 0.0, 1.0), gl_Color.a);\n" \
	"	if (options.x > 0.5) {\n" \
	"		vec4 t = texture2DProj(tex, gl_TexCoord[0]);\n" \
	"		c = vec4(c.rgb * t.rgb, options.y > 0.5 ? c.a * t.a : t.a);\n" \
	"	}\n" \
	"	gl_FragColor = vec4(c.rgb + (noise(gl_FragCoord.xy) - 0.5) / 255.0, c.a);\n" \
	"}\n"

static const char* const SMOOTH_QUAD =
	"#version 120\n"
	"varying vec4 at, cornerA, cornerB, cornerC;\n"
	SMOOTH_END
	"void main() {\n"
	"	vec2 p = clamp(at.xy / gl_TexCoord[0].q, 0.0, 1.0);\n"
	"	vec3 a = cornerA.rgb, b = vec3(cornerA.a, cornerB.rg), c = vec3(cornerB.ba, cornerC.r), d = cornerC.gba;\n"
	"	finish(mix(mix(a, b, p.x), mix(c, d, p.x), p.y));\n"
	"}\n";

// The steps after the lights are the ones that PCGfx.cpp does with a vertex.
static const char* const SMOOTH_LIT =
	"#version 120\n"
	"varying vec4 at;\n"
	SMOOTH_END
	"uniform vec3 lights[3], colors[3], ambient, fogColor;\n"
	"uniform vec4 power;\n"
	"void main() {\n"
	"	vec4 v = at / gl_TexCoord[0].q;\n"
	"	vec3 n = v.xyz / max(length(v.xyz), 0.0001);\n"
	"	vec3 light = ambient;\n"
	"	for (int i = 0; i < 3; i++) light += colors[i] * max(dot(lights[i], n), 0.0);\n"
	"	light = clamp(light, 0.0, 1.0) * 0.5 + 15.0 / 255.0;\n"
	"	light = mix(light, fogColor, clamp(v.w, 0.0, 1.0));\n"
	"	finish(2.0 * pow(light, vec3(power.x)));\n"
	"}\n";

static bool gSmoothLight;
static GLuint gQuadProgram, gLitProgram, gSmoothBound;

static bool gLighting, gHaze, gSoftSmoke, gCastShadows;

static SShadowPoint gCasters[60000], gReceivers[180000];
static i32 gCasterCount, gReceiverCount;
static const i32 CAST_SIZE = 2048;

static bool enabled(const char* name)
{
	const char* setting = getenv(name);
	return !setting || atoi(setting);
}

static GLuint buildProgram(const char* fragment, const char* vertex = VERTEX)
{
	const char* sources[2] = { vertex, fragment };
	GLenum types[2] = { GL_VERTEX_SHADER, GL_FRAGMENT_SHADER };
	GLuint program = p_glCreateProgram();
	GLint ok = 0;
	for (i32 i = 0; i < 2; i++)
	{
		GLuint shader = p_glCreateShader(types[i]);
		p_glShaderSource(shader, 1, &sources[i], 0);
		p_glCompileShader(shader);
		p_glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
		if (!ok)
		{
			char log[512] = "";
			p_glGetShaderInfoLog(shader, sizeof(log), 0, log);
			printf("Effects: shader failed: %s\n", log);
			return 0;
		}
		p_glAttachShader(program, shader);
		p_glDeleteShader(shader);
	}
	p_glLinkProgram(program);
	p_glGetProgramiv(program, GL_LINK_STATUS, &ok);
	return ok ? program : 0;
}

static void allocate(GLuint texture, GLint format, GLenum layout, GLenum type, i32 width, i32 height, GLint filter);

void Effects_Init(i32 glMajor)
{
	gReady = 0;
	gLighting = enabled("SPIDEY_EFFECTS");
	gSmoothLight = enabled("SPIDEY_SMOOTH_LIGHT");
	gHaze = enabled("SPIDEY_HAZE");
	gSoftSmoke = enabled("SPIDEY_SOFT_SMOKE");
	gCastShadows = enabled("SPIDEY_SHADOWS");
	if ((!gSmoothLight && !gLighting && !gHaze && !gSoftSmoke && !gCastShadows) || glMajor < 3)
	{
		printf("Effects: off\n");
		return;
	}
#define LOAD(type, name) \
	p_##name = reinterpret_cast<type>(SDL_GL_GetProcAddress(#name)); \
	if (!p_##name) \
		return;
	GL_FUNCTIONS(LOAD)
#undef LOAD
	gShadowProgram = buildProgram(SHADOW);
	gShadowBlurProgram = buildProgram(SHADOW_BLUR);
	gBrightProgram = buildProgram(BRIGHT);
	gBlurProgram = buildProgram(BLUR);
	gCopyProgram = buildProgram(COPY);
	gHorizonProgram = buildProgram(HORIZON);
	gHazeProgram = buildProgram(HAZE);
	gSmokeProgram = buildProgram(SMOKE, SMOKE_VERTEX);
	gCastProgram = buildProgram(CAST, CAST_VERTEX);
	gQuadProgram = buildProgram(SMOOTH_QUAD, SMOOTH_VERTEX);
	gLitProgram = buildProgram(SMOOTH_LIT, SMOOTH_VERTEX);
	if (!gQuadProgram || !gLitProgram || !gCastProgram || !gSmokeProgram || !gHorizonProgram || !gHazeProgram || !gShadowProgram || !gShadowBlurProgram || !gBrightProgram || !gBlurProgram || !gCopyProgram)
		return;
	p_glGenFramebuffers(1, &gFramebuffer);
	GLuint textures[7];
	glGenTextures(7, textures);
	gDepthTexture = textures[0];
	gColorTexture = textures[1];
	gShadowTexture = textures[2];
	gGlowTexture[0] = textures[3];
	gGlowTexture[1] = textures[4];
	gHorizonTexture = textures[5];
	gSolidTexture = textures[6];
	gTextureW = gTextureH = 0;

	// the characters as seen from the light, only depth
	glGenTextures(1, &gCastTexture);
	allocate(gCastTexture, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, CAST_SIZE, CAST_SIZE, GL_NEAREST);
	p_glGenFramebuffers(1, &gCastFramebuffer);
	p_glBindFramebuffer(GL_FRAMEBUFFER, gCastFramebuffer);
	p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, gCastTexture, 0);
	glDrawBuffer(GL_NONE);
	glReadBuffer(GL_NONE);
	if (p_glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
		gCastShadows = false;
	p_glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glBindTexture(GL_TEXTURE_2D, 0);
	gReady = 1;
	printf("Effects: smooth light %d, lighting %d, shadows %d, haze %d, soft smoke %d\n", gSmoothLight, gLighting, gCastShadows, gHaze, gSoftSmoke);
}

void Effects_SetViewport(i32 x, i32 y, i32 width, i32 height)
{
	gX = x;
	gY = y;
	gW = width;
	gH = height;
}

static void allocate(GLuint texture, GLint format, GLenum layout, GLenum type, i32 width, i32 height, GLint filter)
{
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, layout, type, 0);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

static i32 half(i32 size) { return size > 1 ? size / 2 : 1; }

static void begin(void)
{
	Effects_EndSmooth();
	glPushAttrib(GL_ALL_ATTRIB_BITS);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_BLEND);
	glDisable(GL_SCISSOR_TEST);
	glDepthMask(GL_FALSE);
	if (gTextureW != gW || gTextureH != gH)
	{
		gTextureW = gW;
		gTextureH = gH;
		glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
		allocate(gDepthTexture, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, gW, gH, GL_NEAREST);
		allocate(gColorTexture, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, gW, gH, GL_LINEAR);
		allocate(gSolidTexture, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, gW, gH, GL_LINEAR);
		allocate(gShadowTexture, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, half(gW), half(gH), GL_LINEAR);
		for (i32 i = 0; i < 2; i++)
			allocate(gGlowTexture[i], GL_RGBA16F, GL_RGBA, GL_FLOAT, half(half(gW)), half(half(gH)), GL_LINEAR);
		allocate(gHorizonTexture, GL_RGBA16F, GL_RGBA, GL_FLOAT, 1, 1, GL_NEAREST);
	}
}

static void end(void)
{
	p_glUseProgram(0);
	p_glActiveTexture(GL_TEXTURE0);
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glPopAttrib();
}

// target 0 is the window
static bool drawTo(GLuint target, i32 width, i32 height)
{
	if (!target)
	{
		p_glBindFramebuffer(GL_FRAMEBUFFER, 0);
		glViewport(gX, gY, gW, gH);
		return true;
	}
	p_glBindFramebuffer(GL_FRAMEBUFFER, gFramebuffer);
	p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
	if (p_glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
	{
		p_glBindFramebuffer(GL_FRAMEBUFFER, 0);
		gReady = 0;
		return false;
	}
	glViewport(0, 0, width, height);
	return true;
}

static void drawAll(void)
{
	glBegin(GL_QUADS);
	glTexCoord2f(0, 0); glVertex2f(-1, -1);
	glTexCoord2f(1, 0); glVertex2f(1, -1);
	glTexCoord2f(1, 1); glVertex2f(1, 1);
	glTexCoord2f(0, 1); glVertex2f(-1, 1);
	glEnd();
}

static void setCamera(GLuint program, f32 nearPlane, f32 depthRange, f32 focal)
{
	p_glUniform4f(p_glGetUniformLocation(program, "camera"), nearPlane, depthRange,
		640.0f * gPlatWideScale / focal, 480.0f / focal);
}

bool Plat_GfxHasSmoothLight(void)
{
	return gReady && gSmoothLight && gPlatWideScene;
}

bool Effects_BeginSmooth(bool textured, bool modulate)
{
	if (!gReady || !gSmoothLight || gPlatSmooth.kind == PLAT_SMOOTH_NONE)
	{
		Effects_EndSmooth();
		return false;
	}
	bool lit = gPlatSmooth.kind == PLAT_SMOOTH_LIT;
	GLuint program = lit ? gLitProgram : gQuadProgram;
	static GLint options[2], lights, colors, ambient, fogColor, power;
	static i32 lastOptions[2] = { -1, -1 };
	if (gSmoothBound != program)
	{
		p_glUseProgram(program);
		gSmoothBound = program;
		if (lastOptions[lit] < 0)
		{
			p_glUniform1i(p_glGetUniformLocation(program, "tex"), 0);
			options[lit] = p_glGetUniformLocation(program, "options");
			if (lit)
			{
				lights = p_glGetUniformLocation(program, "lights");
				colors = p_glGetUniformLocation(program, "colors");
				ambient = p_glGetUniformLocation(program, "ambient");
				fogColor = p_glGetUniformLocation(program, "fogColor");
				power = p_glGetUniformLocation(program, "power");
			}
		}
	}
	i32 wanted = textured + 2 * modulate;
	if (lastOptions[lit] != wanted)
	{
		p_glUniform4f(options[lit], textured, modulate, 0.0f, 0.0f);
		lastOptions[lit] = wanted;
	}
	if (lit)
	{
		// only when another model starts
		static SPlatSmooth last;
		if (memcmp(last.light, gPlatSmooth.light, sizeof(SPlatSmooth) - offsetof(SPlatSmooth, light)))
		{
			last = gPlatSmooth;
			p_glUniform3fv(lights, 3, &last.light[0][0]);
			p_glUniform3fv(colors, 3, &last.color[0][0]);
			p_glUniform3fv(ambient, 1, last.ambient);
			p_glUniform3fv(fogColor, 1, last.fogColor);
			p_glUniform4f(power, last.power, 0.0f, 0.0f, 0.0f);
		}
		return true;
	}
	const f32 (*c)[3] = gPlatSmooth.corner;
	p_glMultiTexCoord4f(GL_TEXTURE2, c[0][0], c[0][1], c[0][2], c[1][0]);
	p_glMultiTexCoord4f(GL_TEXTURE3, c[1][1], c[1][2], c[2][0], c[2][1]);
	p_glMultiTexCoord4f(GL_TEXTURE4, c[2][2], c[3][0], c[3][1], c[3][2]);
	return true;
}

void Effects_SmoothVertex(i32 index, f32 rhw)
{
	const f32* at = gPlatSmooth.at[index];
	p_glMultiTexCoord4f(GL_TEXTURE1, at[0] * rhw, at[1] * rhw, at[2] * rhw, at[3] * rhw);
}

void Effects_EndSmooth(void)
{
	if (gSmoothBound)
		p_glUseProgram(0);
	gSmoothBound = 0;
}

bool Plat_GfxHasCastShadows(void)
{
	return gReady && gCastShadows;
}

void Effects_AddShadowPoint(const SShadowPoint& point, bool caster)
{
	if (caster && gCasterCount < (i32)(sizeof(gCasters) / sizeof(gCasters[0])))
		gCasters[gCasterCount++] = point;
	if (!caster && gReceiverCount < (i32)(sizeof(gReceivers) / sizeof(gReceivers[0])))
		gReceivers[gReceiverCount++] = point;
}

static f32 dot(const f32* a, const f32* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

static void setAxis(const char* name, const f32* axis, f32 start)
{
	p_glUniform4f(p_glGetUniformLocation(gCastProgram, name), axis[0], axis[1], axis[2], start);
}

// Spider-Man stands this far above the ground.
static const f32 PLAYER_GAP = 4.0f;

void Plat_GfxCastShadows(f32 rhwScale, f32 focal, const f32* light, const f32* down)
{
	i32 count = gCasterCount / 3 * 3, receivers = gReceiverCount / 3 * 3;
	gCasterCount = gReceiverCount = 0;
	if (!count || !receivers || !gReady || !gCastShadows || !gPlatWideScene || gW <= 0 || gH <= 0 || !(focal > 1.0f))
		return;

	// axes of the light: x and y across, z along the light
	f32 axis[3][3] = { { 0 }, { 0 }, { light[0], light[1], light[2] } };
	f32 len = (f32)sqrt(dot(axis[2], axis[2]));
	if (!(len > 0.0f))
		return;
	for (i32 i = 0; i < 3; i++) axis[2][i] /= len;
	i32 pick = fabs(axis[2][0]) < 0.7 ? 0 : 1;
	f32 along = axis[2][pick];
	for (i32 i = 0; i < 3; i++) axis[0][i] = (i == pick ? 1.0f : 0.0f) - along * axis[2][i];
	len = (f32)sqrt(dot(axis[0], axis[0]));
	for (i32 i = 0; i < 3; i++) axis[0][i] /= len;
	for (i32 i = 0; i < 3; i++)
		axis[1][i] = axis[2][(i + 1) % 3] * axis[0][(i + 2) % 3] - axis[2][(i + 2) % 3] * axis[0][(i + 1) % 3];

	// from the picture to light space, far characters are left out
	static f32 map[sizeof(gCasters) / sizeof(gCasters[0])][3];
	f32 scaleX = 640.0f * gPlatWideScale / focal, scaleY = 480.0f / focal;
	f32 low[3] = { 1e12f, 1e12f, 1e12f }, high[3] = { -1e12f, -1e12f, -1e12f };
	i32 used = 0;
	for (i32 i = 0; i < count; i += 3)
	{
		bool keep = true;
		for (i32 k = 0; k < 3; k++)
		{
			const SShadowPoint& in = gCasters[i + k];
			f32 z = in.rhw > 0.0f ? rhwScale / in.rhw : 1e9f;
			f32 view[3] = { in.viewX * scaleX * z, in.viewY * scaleY * z, z };
			keep = keep && z < 6000.0f;
			for (i32 n = 0; in.player && n < 3; n++)
				view[n] += down[n] * PLAYER_GAP;
			for (i32 n = 0; n < 3; n++)
				map[used + k][n] = dot(view, axis[n]);
		}
		if (!keep)
			continue;
		for (i32 k = 0; k < 3; k++, used++)
			for (i32 n = 0; n < 3; n++)
			{
				if (map[used][n] < low[n]) low[n] = map[used][n];
				if (map[used][n] > high[n]) high[n] = map[used][n];
			}
	}
	if (!used)
		return;
	for (i32 n = 0; n < 3; n++)
	{
		low[n] -= 10.0f;
		high[n] += 10.0f;
	}
	f32 size = high[0] - low[0] > high[1] - low[1] ? high[0] - low[0] : high[1] - low[1];
	f32 depth = high[2] - low[2];

	begin();
	p_glBindFramebuffer(GL_FRAMEBUFFER, gCastFramebuffer);
	glViewport(0, 0, CAST_SIZE, CAST_SIZE);
	glDisable(GL_TEXTURE_2D);
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LEQUAL);
	glDepthRange(0.0, 1.0);
	glDepthMask(GL_TRUE);
	glClearDepth(1.0);
	glClear(GL_DEPTH_BUFFER_BIT);
	glBegin(GL_TRIANGLES);
	for (i32 i = 0; i < used; i++)
		glVertex3f((map[i][0] - low[0]) / size * 2.0f - 1.0f, (map[i][1] - low[1]) / size * 2.0f - 1.0f,
			(map[i][2] - low[2]) / depth * 2.0f - 1.0f);
	glEnd();
	p_glBindFramebuffer(GL_FRAMEBUFFER, 0);
	end();

	// Draw the world polys near the characters once more, only darker. The
	// same depth as before keeps hidden parts hidden.
	glPushAttrib(GL_ALL_ATTRIB_BITS);
	p_glUseProgram(gCastProgram);
	p_glUniform1i(p_glGetUniformLocation(gCastProgram, "tex"), 0);
	setAxis("lightX", axis[0], low[0]);
	setAxis("lightY", axis[1], low[1]);
	setAxis("lightZ", axis[2], low[2]);
	p_glUniform4f(p_glGetUniformLocation(gCastProgram, "size"), size, depth, 0.0f, 0.0f);
	glBindTexture(GL_TEXTURE_2D, gCastTexture);
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_EQUAL);
	glDepthMask(GL_FALSE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_ZERO, GL_SRC_COLOR);
	const f32 reach[3][2] = { { low[0], low[0] + size }, { low[1], low[1] + size }, { low[2], high[2] + 1700.0f } };
	glBegin(GL_TRIANGLES);
	for (i32 i = 0; i < receivers; i += 3)
	{
		i32 before[3] = { 0, 0, 0 }, after[3] = { 0, 0, 0 };
		for (i32 k = 0; k < 3; k++)
		{
			const SShadowPoint& in = gReceivers[i + k];
			f32 z = in.rhw > 0.0f ? rhwScale / in.rhw : 1e9f;
			f32 view[3] = { in.viewX * scaleX * z, in.viewY * scaleY * z, z };
			for (i32 n = 0; n < 3; n++)
			{
				f32 at = dot(view, axis[n]);
				before[n] += at < reach[n][0];
				after[n] += at > reach[n][1];
			}
		}
		bool outside = false;
		for (i32 n = 0; n < 3; n++)
			outside = outside || before[n] == 3 || after[n] == 3;
		for (i32 k = 0; !outside && k < 3; k++)
		{
			const SShadowPoint& in = gReceivers[i + k];
			glTexCoord3f(in.viewX * scaleX, in.viewY * scaleY, in.rhw / rhwScale);
			glVertex3f(in.x, in.y, in.depth);
		}
	}
	glEnd();
	p_glUseProgram(0);
	glPopAttrib();
}

void Plat_GfxContactShadows(f32 nearPlane, f32 depthRange, f32 focal)
{
	gSmokeRange = 0.0f;
	if (!gReady || (!gLighting && !gSoftSmoke) || !gPlatWideScene || gW <= 0 || gH <= 0 || !(focal > 1.0f))
		return;
	begin();
	glBindTexture(GL_TEXTURE_2D, gDepthTexture);
	glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, gX, gY, gW, gH);

	gSmokeRange = depthRange;
	i32 width = half(gW), height = half(gH);
	if (gLighting && drawTo(gShadowTexture, width, height))
	{
		p_glUseProgram(gShadowProgram);
		p_glUniform1i(p_glGetUniformLocation(gShadowProgram, "depthTex"), 0);
		setCamera(gShadowProgram, nearPlane, depthRange, focal);
		drawAll();

		drawTo(0, 0, 0);
		p_glUseProgram(gShadowBlurProgram);
		p_glUniform1i(p_glGetUniformLocation(gShadowBlurProgram, "depthTex"), 0);
		p_glUniform1i(p_glGetUniformLocation(gShadowBlurProgram, "tex"), 1);
		p_glUniform2f(p_glGetUniformLocation(gShadowBlurProgram, "texel"), 1.0f / width, 1.0f / height);
		setCamera(gShadowBlurProgram, nearPlane, depthRange, focal);
		p_glActiveTexture(GL_TEXTURE1);
		glBindTexture(GL_TEXTURE_2D, gShadowTexture);
		p_glActiveTexture(GL_TEXTURE0);
		glEnable(GL_BLEND);
		glBlendFunc(GL_ZERO, GL_SRC_COLOR);
		drawAll();
	}
	end();
}

static void useScene(GLuint program, f32 nearPlane, f32 depthRange, f32 focal)
{
	p_glUseProgram(program);
	p_glUniform1i(p_glGetUniformLocation(program, "depthTex"), 0);
	p_glUniform1i(p_glGetUniformLocation(program, "tex"), 1);
	p_glUniform1i(p_glGetUniformLocation(program, "horizonTex"), 2);
	setCamera(program, nearPlane, depthRange, focal);
}

void Plat_GfxHaze(f32 nearPlane, f32 depthRange, f32 focal, f32 upX, f32 upY, f32 upZ)
{
	if (!gReady || !gHaze || !gPlatWideScene || gW <= 0 || gH <= 0 || !(focal > 1.0f))
		return;
	// A new level starts with its own color, later it changes slowly.
	static u32 lastTime;
	static i32 frames;
	u32 now = (u32)SDL_GetTicks();
	if (now - lastTime > 500)
		frames = 0;
	lastTime = now;
	if (frames < 100)
		frames++;

	begin();
	glBindTexture(GL_TEXTURE_2D, gDepthTexture);
	glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, gX, gY, gW, gH);
	p_glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, gColorTexture);
	glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, gX, gY, gW, gH);
	p_glActiveTexture(GL_TEXTURE0);

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	if (drawTo(gHorizonTexture, 1, 1))
	{
		useScene(gHorizonProgram, nearPlane, depthRange, focal);
		p_glUniform4f(p_glGetUniformLocation(gHorizonProgram, "up"), upX, upY, upZ, frames < 5 ? 1.0f : 0.06f);
		drawAll();

		drawTo(0, 0, 0);
		useScene(gHazeProgram, nearPlane, depthRange, focal);
		f32 size = gH / 1080.0f;
		p_glUniform2f(p_glGetUniformLocation(gHazeProgram, "texel"), size / gW, size / gH);
		p_glActiveTexture(GL_TEXTURE2);
		glBindTexture(GL_TEXTURE_2D, gHorizonTexture);
		p_glActiveTexture(GL_TEXTURE0);
		drawAll();
	}
	end();
}

bool Effects_BeginSmoke(bool textured, bool modulate)
{
	if (!gReady || !gSoftSmoke || !gPlatWideScene || !(gSmokeRange > 0.0f))
		return false;
	p_glUseProgram(gSmokeProgram);
	p_glUniform1i(p_glGetUniformLocation(gSmokeProgram, "tex"), 0);
	p_glUniform1i(p_glGetUniformLocation(gSmokeProgram, "depthTex"), 1);
	p_glUniform4f(p_glGetUniformLocation(gSmokeProgram, "options"), textured, modulate, gSmokeRange, 0.0f);
	p_glUniform4f(p_glGetUniformLocation(gSmokeProgram, "view"), (f32)gX, (f32)gY, (f32)gW, (f32)gH);
	p_glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, gDepthTexture);
	p_glActiveTexture(GL_TEXTURE0);
	return true;
}

void Effects_EndSmoke(void)
{
	p_glUseProgram(0);
}

static bool gGlowStarted;

void Plat_GfxGlowStart(void)
{
	gGlowStarted = false;
	if (!gReady || !gLighting || !gPlatWideScene || gW <= 0 || gH <= 0)
		return;
	begin();
	glBindTexture(GL_TEXTURE_2D, gSolidTexture);
	glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, gX, gY, gW, gH);
	end();
	gGlowStarted = true;
}

void Plat_GfxGlow(void)
{
	if (!gReady || !gGlowStarted || !gLighting || !gPlatWideScene || gW <= 0 || gH <= 0)
		return;
	begin();
	glBindTexture(GL_TEXTURE_2D, gColorTexture);
	glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, gX, gY, gW, gH);

	i32 width = half(half(gW)), height = half(half(gH));
	if (drawTo(gGlowTexture[0], width, height))
	{
		p_glUseProgram(gBrightProgram);
		p_glUniform1i(p_glGetUniformLocation(gBrightProgram, "tex"), 0);
		p_glUniform2f(p_glGetUniformLocation(gBrightProgram, "texel"), 1.0f / gW, 1.0f / gH);
		p_glUniform1i(p_glGetUniformLocation(gBrightProgram, "solidTex"), 1);
		p_glActiveTexture(GL_TEXTURE1);
		glBindTexture(GL_TEXTURE_2D, gSolidTexture);
		p_glActiveTexture(GL_TEXTURE0);
		drawAll();

		p_glUseProgram(gBlurProgram);
		p_glUniform1i(p_glGetUniformLocation(gBlurProgram, "tex"), 0);
		GLint texel = p_glGetUniformLocation(gBlurProgram, "texel");
		// keep the size of the glow the same at every resolution
		f32 spread = height / 180.0f;
		for (i32 pass = 0; pass < 4; pass++)
		{
			f32 step = spread * (pass < 2 ? 1.0f : 2.2f);
			drawTo(gGlowTexture[1 - (pass & 1)], width, height);
			glBindTexture(GL_TEXTURE_2D, gGlowTexture[pass & 1]);
			p_glUniform2f(texel, pass & 1 ? 0.0f : step / width, pass & 1 ? step / height : 0.0f);
			drawAll();
		}

		drawTo(0, 0, 0);
		p_glUseProgram(gCopyProgram);
		p_glUniform1i(p_glGetUniformLocation(gCopyProgram, "tex"), 0);
		glBindTexture(GL_TEXTURE_2D, gGlowTexture[0]);
		glEnable(GL_BLEND);
		glBlendFunc(GL_ONE, GL_ONE);
		drawAll();
	}
	end();
}

// Extra lighting for levels, the original game has none of this:
//   smooth light      the light of a wall spreads over the whole quad, and the
//                     characters get their light on every pixel
//   contact shadows   darker corners and ground under objects, worked out from
//                     the depth buffer after the solid polys
//   cast shadows      the shape of the characters on the ground and walls
//   haze              far buildings take on the color of the sky near the
//                     horizon, and the sky gets smooth color steps. On the
//                     rooftops a mist at a fixed height hides the foot of the buildings
//   glow              bright areas shine a little, added before the panel
//   level shadows     towers, ledges and tanks throw a shadow outdoors
//   lights            fire, explosions and energy light up what is near them
//   reflections       shiny floors and water mirror what is in the picture
//
// SPIDEY_EFFECTS=0 turns off the contact shadows and the glow,
// SPIDEY_SMOOTH_LIGHT=0 the smooth light, SPIDEY_SHADOWS=0 the cast shadows,
// SPIDEY_WORLD_SHADOWS=0 the level shadows, SPIDEY_LIGHTS=0 the lights,
// SPIDEY_REFLECTIONS=0 the reflections, SPIDEY_HAZE=0 the haze and
// SPIDEY_SOFT_SMOKE=0 the soft smoke.

#include "effects.h"
#include "../plat.h"
#include "../interp.h"
#include "../game_id.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <SDL3/SDL_opengl_glext.h>

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define GL_FUNCTIONS(X) \
	X(PFNGLBLENDEQUATIONPROC, glBlendEquation) \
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
	X(PFNGLUNIFORM4FVPROC, glUniform4fv) \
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
static GLuint gShadowProgram, gShadowBlurProgram, gShadowEnlargeProgram, gBrightProgram, gBlurProgram, gCopyProgram;
static GLuint gHorizonProgram, gHazeProgram, gCityProgram, gSmokeProgram, gCastProgram, gBehindProgram;
// distance per depth step of the copy in gDepthTexture, 0 when there is none
static f32 gSmokeRange;
static GLuint gDepthTexture, gColorTexture, gSolidTexture, gShadowTexture[2], gGlowTexture[2], gHorizonTexture;
static GLuint gFramebuffer, gCastFramebuffer, gCastTexture, gBehindFramebuffer, gBehindTexture;
static i32 gTextureW, gTextureH;
f32 gEffectsSkyColor[3];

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
	// Roofs and streets have flat folds between their polys, up to about 20
	// degrees. What is not steeper than that does not count, or each fold is a
	// dark stripe.
	"	for (int i = 0; i < 14; i++) {\n"
	"		float f = (float(i) + 0.5) / 14.0;\n"
	"		float a = turn + float(i) * 2.39996;\n"
	"		vec3 v = at(uv + vec2(cos(a), sin(a)) * reach * sqrt(f)) - c;\n"
	"		float len = length(v) + 0.001;\n"
	"		sum += max(dot(v / len, n) - 0.35, 0.0) * max(1.0 - len / (radius * 1.5), 0.0);\n"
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
	"		wide += max(dot(v / len, n) - 0.4, 0.0) * smoothstep(40.0, 130.0, len) * max(1.0 - len / (radius * 1.5), 0.0);\n"
	"	}\n"
	"	float light = (1.0 - min(sum / 14.0 * 3.2, 0.6)) * (1.0 - min(wide / 14.0 * 3.0, 0.4));\n"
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

// Enlarges the smoothed shadow to the size of the picture. Of the four nearest
// points only those on the same surface count, so edges stay sharp.
static const char* const SHADOW_ENLARGE =
	"#version 120\n"
	"varying vec2 uv;\n"
	"uniform sampler2D depthTex, tex;\n"
	"uniform vec4 camera;\n"
	"uniform vec2 texel;\n"
	"float depth(vec2 p) { return camera.x + texture2D(depthTex, p).r * camera.y; }\n"
	"void main() {\n"
	"	float z = depth(uv), sum = 0.0, weight = 0.0;\n"
	"	vec2 at = uv / texel - 0.5, part = fract(at);\n"
	"	for (int y = 0; y < 2; y++) for (int x = 0; x < 2; x++) {\n"
	"		vec2 side = vec2(float(x), float(y)), p = (floor(at) + side + 0.5) * texel;\n"
	"		vec2 share = mix(1.0 - part, part, side);\n"
	"		float w = (share.x * share.y + 0.01) * max(0.001, 1.0 - abs(depth(p) - z) / (0.03 * z + 8.0));\n"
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

// What is below the painted sky. The color goes over from one side to the
// other, so there is one color when looking straight down, a darker one.
// sun.w is 1 when the level has it and 2 when only the sky gets a color, range
// is where it starts and where it is full.
#define FOOT \
	"uniform vec4 footColor, sunColor, sun;\n" \
	"uniform vec2 range;\n" \
	"vec3 footAt(vec3 dir, float down) {\n" \
	"	vec3 foot = mix(footColor.rgb, sunColor.rgb, smoothstep(-0.5, 0.5, dot(dir, sun.xyz)));\n" \
	"	return foot * (1.0 - 0.3 * smoothstep(0.2, 0.9, down));\n" \
	"}\n" \
	"vec3 addFoot(vec3 c, vec3 dir, float down) {\n" \
	"	return sun.w < 0.5 ? c : mix(c, footAt(dir, down), smoothstep(range.x, range.y, down));\n" \
	"}\n"

// Average color of the sky close to the horizon, drawn into one pixel and
// mixed with the last frames. No sky in the picture keeps the old color.
static const char* const HORIZON =
	"#version 120\n"
	SKY
	FOOT
	"uniform vec4 up;\n"
	"void main() {\n"
	"	vec3 sum = vec3(0.0);\n"
	"	float weight = 0.0;\n"
	"	for (int y = 0; y < 24; y++) for (int x = 0; x < 16; x++) {\n"
	"		vec2 p = (vec2(float(x), float(y)) + 0.5) / vec2(16.0, 24.0);\n"
	"		if (!sky(p)) continue;\n"
	"		vec3 dir = normalize(vec3((p - 0.5) * camera.zw, 1.0));\n"
	"		float height = dot(dir, up.xyz);\n"
	"		float w = exp(-abs(height + 0.08) * 14.0);\n"
	"		sum += addFoot(texture2D(tex, p).rgb, dir, -height) * w;\n"
	"		weight += w;\n"
	"	}\n"
	"	gl_FragColor = weight > 0.02 ? vec4(sum / weight, up.w) : vec4(0.0);\n"
	"}\n";

static const char* const HAZE =
	"#version 120\n"
	"varying vec2 uv;\n"
	SKY
	FOOT
	NOISE
	"uniform sampler2D extraTex;\n"
	"uniform vec2 texel;\n"
	// up: the world's up direction, .w is 1 in the levels with mist
	// ground: up from the street, which may be a slope, .w is the camera's
	// height above it
	// skyColor: the background, .w is 1 when the painted sky fades into it
	"uniform vec4 up, ground, skyColor;\n"
	// see SPlatSkyFoot, raisedBy is 0 for the ones not in use
	"uniform vec4 axisX, axisZ, raised0, raised1, raised2, raised3, raisedBy;\n"
	"float inside(vec2 p, vec4 box) {\n"
	"	vec2 away = max(max(box.xz - p, p - box.yw), 0.0);\n"
	"	return 1.0 - smoothstep(100.0, 300.0, max(away.x, away.y));\n"
	"}\n"
	"void main() {\n"
	"	float n = noise(gl_FragCoord.xy);\n"
	"	float z = depth(uv);\n"
	"	vec3 ray = vec3((uv - 0.5) * camera.zw, 1.0), haze = texture2D(extraTex, vec2(0.5)).rgb;\n"
	// The game paints the foot of the buildings in the sky color of the level, in
	// front of a background of the same color. The mist must not change that. With
	// a color below the sky there is no such background.
	"	vec3 dir = normalize(ray);\n"
	"	float down = -dot(dir, up.xyz);\n"
	"	vec3 mist = mix(haze, skyColor.rgb, sun.w > 0.5 ? 0.0 : up.w * smoothstep(0.0, 0.15, down));\n"
	"	mist = addFoot(mist, dir, down);\n"
	"	if (z <= 400000.0) {\n"
	"		if (sun.w > 1.5) discard;\n"
	// the game draws the rooftops clear up to about 8000
	"		float far = max(z - mix(2500.0, 8000.0, up.w), 0.0) / 11000.0;\n"
	"		float a = 0.6 * (1.0 - exp(-far));\n"
	// the same as in Effects_HazeClear
	"		float height = ground.w + dot(ray, ground.xyz) * z;\n"
	"		if (raisedBy.x > 0.0) {\n"
	"			vec2 p = vec2(axisX.w + dot(ray, axisX.xyz) * z, axisZ.w + dot(ray, axisZ.xyz) * z);\n"
	"			height -= dot(raisedBy, vec4(inside(p, raised0), inside(p, raised1), inside(p, raised2), inside(p, raised3)));\n"
	"		}\n"
	"		float m = up.w * (1.0 - smoothstep(-200.0, 1200.0, height)) * smoothstep(300.0, 2000.0, z);\n"
	"		float all = 1.0 - (1.0 - a) * (1.0 - m);\n"
	// the mist at the foot of a building is the color below the sky, not the
	// bright one of the horizon
	"		if (sun.w > 0.5) mist = mix(mist, footAt(dir, down), m / max(all, 0.001));\n"
	"		gl_FragColor = vec4(mist, all + (n - 0.5) / 255.0);\n"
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
	// The painted sky of the first game ends 13 to 15 degrees below the horizon,
	// in another color than the background. It goes over to that color before.
	"	c = mix(sum / count, skyColor.rgb, skyColor.w * smoothstep(0.06, 0.21, down));\n"
	"	gl_FragColor = vec4(addFoot(c, dir, down) + (n - 0.5) / 255.0, 1.0);\n"
	"}\n";

// The same color over the painted city. The pieces of it lie over each other, so
// they can not fade one by one: two half clear ones make a dark strip.
static const char* const CITY =
	"#version 120\n"
	"varying vec2 uv;\n"
	SKY
	FOOT
	NOISE
	"uniform vec4 up;\n"
	"void main() {\n"
	"	if (!sky(uv)) discard;\n"
	"	vec3 dir = normalize(vec3((uv - 0.5) * camera.zw, 1.0));\n"
	"	float down = -dot(dir, up.xyz);\n"
	"	gl_FragColor = vec4(footAt(dir, down) + (noise(gl_FragCoord.xy) - 0.5) / 255.0, smoothstep(range.x, range.y, down));\n"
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
	"uniform sampler2D tex, behind;\n"
	"uniform vec4 lightX, lightY, lightZ, size;\n"
	NOISE
	"void main() {\n"
	"	vec3 c = vec3(place.xy, 1.0) / place.z;\n"
	"	vec3 n = normalize(cross(dFdx(c), dFdy(c)));\n"
	"	if (dot(n, c) > 0.0) n = -n;\n"
	"	float facing = smoothstep(0.05, 0.3, -dot(n, lightZ.xyz));\n"
	"	float slope = max(-dot(n, lightZ.xyz), 0.12), reach = 20.0 + 5.0 * sqrt(1.0 - min(slope * slope, 1.0)) / slope;\n"
	"	vec3 p = vec3(dot(c, lightX.xyz) - lightX.w, dot(c, lightY.xyz) - lightY.w, dot(c, lightZ.xyz) - lightZ.w);\n"
	"	vec2 m = p.xy / size.x;\n"
	"	float turn = 6.2832 * noise(gl_FragCoord.xy), sum = 0.0;\n"
	"	for (int i = 0; i < 16; i++) {\n"
	"		float a = turn + float(i) * 2.39996;\n"
	"		vec2 q = m + vec2(cos(a), sin(a)) * sqrt((float(i) + 0.5) / 16.0) * 5.0 / size.x;\n"
	"		float s = texture2D(tex, q).r;\n"
	"		float gap = p.z - s * size.y;\n"
	// only the first surface behind the character gets the shadow
	"		float past = p.z - texture2D(behind, q).r * size.z;\n"
	"		if (s < 1.0) sum += smoothstep(-6.0, 0.0, gap) * (1.0 - smoothstep(500.0, 1600.0, gap)) * (1.0 - smoothstep(reach, reach + 20.0, past));\n"
	"	}\n"
	"	float dark = 0.5 * sum / 16.0 * facing;\n"
	"	gl_FragColor = vec4(vec3(1.0 - dark), 1.0);\n"
	"}\n";

// The surfaces behind the characters, as seen from the light. tex has the
// characters. size: depth of tex, depth of this map, 1 / points of a side.
static const char* const BEHIND =
	"#version 120\n"
	"uniform sampler2D tex;\n"
	"uniform vec4 size;\n"
	"void main() {\n"
	"	float s = texture2D(tex, gl_FragCoord.xy * size.z).r;\n"
	"	if (s >= 1.0 || gl_FragCoord.z * size.y < s * size.x - 8.0) discard;\n"
	"	gl_FragColor = vec4(1.0);\n"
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

// Shadows of the level. Like CAST, but the surface itself is in the map too,
// so a point needs some distance to what is above it. size.w is 1 for the
// characters: their flat polys must not get different amounts of shadow.
static const char* const WORLD_CAST =
	"#version 120\n"
	"varying vec3 place;\n"
	"uniform sampler2D tex;\n"
	"uniform vec4 lightX, lightY, lightZ, size;\n"
	// view is the place of the picture in the window
	"uniform sampler2D picture;\n"
	"uniform vec4 view;\n"
	"uniform vec3 skyColor;\n"
	NOISE
	"void main() {\n"
	"	vec3 c = vec3(place.xy, 1.0) / place.z;\n"
	"	vec3 n = normalize(cross(dFdx(c), dFdy(c)));\n"
	"	if (dot(n, c) > 0.0) n = -n;\n"
	"	float slope = mix(-dot(n, lightZ.xyz), 1.0, size.w);\n"
	"	float facing = smoothstep(0.15, 0.5, slope);\n"
	"	vec3 p = vec3(dot(c, lightX.xyz) - lightX.w, dot(c, lightY.xyz) - lightY.w, dot(c, lightZ.xyz) - lightZ.w);\n"
	"	vec2 m = p.xy / size.x;\n"
	"	vec2 side = abs(m - 0.5) * 2.0;\n"
	"	float inside = 1.0 - smoothstep(0.8, 0.98, max(side.x, side.y));\n"
	"	gl_FragColor = vec4(1.0);\n"
	"	if (facing * inside <= 0.0) return;\n"
	"	float turn = 6.2832 * noise(gl_FragCoord.xy), sum = 0.0;\n"
	"	float soft = 14.0, bias = 14.0 + soft / max(slope, 0.2);\n"
	"	for (int i = 0; i < 16; i++) {\n"
	"		float a = turn + float(i) * 2.39996;\n"
	"		vec2 q = m + vec2(cos(a), sin(a)) * sqrt((float(i) + 0.5) / 16.0) * soft / size.x;\n"
	"		float s = texture2D(tex, q).r;\n"
	"		if (s < 1.0) sum += smoothstep(bias, bias + 16.0, p.z - s * size.y);\n"
	"	}\n"
	// The game paints the foot of the buildings in the color of the sky, that is
	// mist and takes no shadow.
	"	vec3 off = abs(texture2D(picture, (gl_FragCoord.xy - view.xy) / view.zw).rgb - skyColor);\n"
	"	float solid = smoothstep(0.04, 0.4, max(off.r, max(off.g, off.b)));\n"
	"	gl_FragColor = vec4(vec3(1.0 - size.z * sum / 16.0 * facing * inside * solid), 1.0);\n"
	"}\n";

// places.w is 1 / reach of the light
static const char* const LIGHTS =
	"#version 120\n"
	"varying vec2 uv;\n"
	"uniform sampler2D depthTex, tex;\n"
	"uniform vec4 camera, places[12];\n"
	"uniform vec3 colors[12];\n"
	NOISE
	"vec3 at(vec2 p) {\n"
	"	float z = camera.x + texture2D(depthTex, p).r * camera.y;\n"
	"	return vec3((p - 0.5) * camera.zw * z, z);\n"
	"}\n"
	"void main() {\n"
	"	vec3 c = at(uv);\n"
	"	gl_FragColor = vec4(0.0);\n"
	"	if (c.z > 16000.0) return;\n"
	"	vec2 px = vec2(dFdx(uv.x), dFdy(uv.y)) * 2.0;\n"
	"	vec3 l = c - at(uv - vec2(px.x, 0.0)), r = at(uv + vec2(px.x, 0.0)) - c;\n"
	"	vec3 d = c - at(uv - vec2(0.0, px.y)), u = at(uv + vec2(0.0, px.y)) - c;\n"
	"	vec3 across = abs(l.z - r.z) < 0.004 * c.z ? l + r : abs(l.z) < abs(r.z) ? l : r;\n"
	"	vec3 along = abs(d.z - u.z) < 0.004 * c.z ? d + u : abs(d.z) < abs(u.z) ? d : u;\n"
	"	vec3 n = normalize(cross(across, along));\n"
	"	if (n.z > 0.0) n = -n;\n"
	"	vec3 sum = vec3(0.0);\n"
	"	for (int i = 0; i < 12; i++) {\n"
	"		vec3 to = places[i].xyz - c;\n"
	"		float away = min(dot(to, to) * places[i].w * places[i].w, 1.0);\n"
	"		float fall = (1.0 - away) * (1.0 - away);\n"
	"		sum += colors[i] * fall * (0.3 + 0.7 * max(dot(n, normalize(to)), 0.0));\n"
	"	}\n"
	// many lights together do not get much brighter than one
	"	sum *= 0.55 / (0.55 + max(sum.r, max(sum.g, sum.b)));\n"
	// dark surfaces take light too, black ones do not
	"	vec3 s = texture2D(tex, uv).rgb;\n"
	"	s /= max(s.r, max(s.g, s.b)) * 0.75 + 0.25;\n"
	"	gl_FragColor = vec4(sum * s + (noise(gl_FragCoord.xy) - 0.5) / 255.0, 1.0);\n"
	"}\n";

static const char* const MIRROR_VERTEX =
	"#version 120\n"
	"varying vec4 place;\n"
	"void main() { place = gl_MultiTexCoord0; gl_Position = ftransform(); }\n";

// The real distance of the characters, the game draws them nearer.
static const char* const DISTANCE =
	"#version 120\n"
	"varying vec4 place;\n"
	"void main() { gl_FragColor = vec4(1.0 / place.z); }\n";

// place.w is shine / distance. Walks along the mirrored ray until it is behind
// something in the picture.
static const char* const MIRROR =
	"#version 120\n"
	"varying vec4 place;\n"
	"uniform sampler2D depthTex, tex, extraTex;\n"
	"uniform vec4 camera, down;\n"
	"uniform vec2 texel;\n"
	NOISE
	"vec2 seen(vec3 p) { return p.xy / (camera.zw * p.z) + 0.5; }\n"
	"float depth(vec2 p) {\n"
	"	float model = texture2D(extraTex, p).r;\n"
	"	return model > 0.0 ? model : camera.x + texture2D(depthTex, p).r * camera.y;\n"
	"}\n"
	"void main() {\n"
	"	vec3 c = vec3(place.xy, 1.0) / place.z;\n"
	"	vec3 n = normalize(cross(dFdx(c), dFdy(c)));\n"
	"	if (dot(n, c) > 0.0) n = -n;\n"
	"	vec3 v = normalize(c), d = reflect(v, n);\n"
	"	gl_FragColor = vec4(0.0);\n"
	// Water is smooth. Floors are a little rough: what touches them is clear, and
	// further up the picture gets soft and fades away.
	"	float shine = place.w / place.z, rough = 1.0 - smoothstep(0.40, 0.50, shine);\n"
	"	float edge = 1.0 - max(-dot(v, n), 0.0);\n"
	"	float amount = shine * mix(0.25, 1.0, smoothstep(0.6, 0.95, abs(dot(n, down.xyz)))) * mix(0.3 + 0.7 * edge * edge, 0.15 + 0.65 * edge * edge, rough);\n"
	"	if (amount < 0.004) return;\n"
	"	float reach = mix(3000.0, 700.0, rough);\n"
	"	float rnd = noise(gl_FragCoord.xy), step = 12.0, t = 10.0 + 10.0 * rnd, last = 0.0;\n"
	"	bool hit = false;\n"
	"	for (int i = 0; i < 44; i++) {\n"
	"		vec3 p = c + d * t;\n"
	"		vec2 q = seen(p);\n"
	"		if (p.z < camera.x || q.x < 0.0 || q.y < 0.0 || q.x > 1.0 || q.y > 1.0) break;\n"
	"		float behind = p.z - depth(q);\n"
	"		if (behind > 0.0 && behind < step * 2.0 + 30.0) { hit = true; break; }\n"
	"		last = t;\n"
	"		t += step;\n"
	"		if (last > reach) break;\n"
	"		step *= 1.09;\n"
	"	}\n"
	"	if (!hit) return;\n"
	"	float low = last, high = t;\n"
	"	for (int i = 0; i < 6; i++) {\n"
	"		float mid = 0.5 * (low + high);\n"
	"		vec3 p = c + d * mid;\n"
	"		if (p.z > depth(seen(p))) high = mid; else low = mid;\n"
	"	}\n"
	"	vec2 q = seen(c + d * high);\n"
	"	vec2 side = smoothstep(0.0, 0.12, q) * smoothstep(0.0, 0.12, 1.0 - q);\n"
	"	amount *= side.x * side.y * (1.0 - smoothstep(mix(900.0, 40.0, rough), reach, high));\n"
	"	if (amount < 0.004) return;\n"
	"	vec2 soft = min(mix(0.02, 0.16, rough) * high / (camera.zw * (c.z + d.z * high)), vec2(0.07)) + texel;\n"
	"	vec3 sum = vec3(0.0);\n"
	"	float all = 0.0;\n"
	"	for (int i = 0; i < 10; i++) {\n"
	"		float a = 6.2832 * rnd + float(i) * 2.39996, r = (float(i) + 0.5) / 10.0;\n"
	"		float w = exp(-2.0 * r);\n"
	"		sum += w * min(texture2D(tex, q + vec2(cos(a), sin(a)) * soft * sqrt(r)).rgb, vec3(mix(1.0, 0.7, rough)));\n"
	"		all += w;\n"
	"	}\n"
	"	gl_FragColor = vec4(sum / all, amount);\n"
	"}\n";

static bool gWorldShadows, gLights, gReflections;
static GLuint gDistanceProgram, gDistanceTexture;
static GLuint gWorldProgram, gLightsProgram, gMirrorProgram, gWorldFramebuffer, gWorldTexture;

static bool gSmoothLight;
static GLuint gQuadProgram, gLitProgram, gSmoothBound;

static bool gLighting, gHaze, gSoftSmoke, gCastShadows;

static SShadowPoint gCasters[60000], gReceivers[180000];
static i32 gCasterCount, gReceiverCount;
static const i32 CAST_SIZE = 2048, WORLD_SIZE = 4096;

struct SDrawPoint
{
	f32 at[4];		// view x, view y, 1 / distance, shine / distance
	f32 x, y, depth;
};
static SDrawPoint gCastPoints[sizeof(gReceivers) / sizeof(gReceivers[0])], gBehindPoints[sizeof(gReceivers) / sizeof(gReceivers[0])];
static SDrawPoint gDrawPoints[sizeof(gReceivers) / sizeof(gReceivers[0]) + sizeof(gCasters) / sizeof(gCasters[0])];

static void drawArrays(i32 count, const SDrawPoint* points = gDrawPoints)
{
	glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
	glEnableClientState(GL_VERTEX_ARRAY);
	glEnableClientState(GL_TEXTURE_COORD_ARRAY);
	glTexCoordPointer(4, GL_FLOAT, sizeof(SDrawPoint), points[0].at);
	glVertexPointer(3, GL_FLOAT, sizeof(SDrawPoint), &points[0].x);
	glDrawArrays(GL_TRIANGLES, 0, count);
	glPopClientAttrib();
}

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

static bool shadowMap(GLuint* texture, GLuint* framebuffer, i32 size)
{
	glGenTextures(1, texture);
	allocate(*texture, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, size, size, GL_NEAREST);
	p_glGenFramebuffers(1, framebuffer);
	p_glBindFramebuffer(GL_FRAMEBUFFER, *framebuffer);
	p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, *texture, 0);
	glDrawBuffer(GL_NONE);
	glReadBuffer(GL_NONE);
	return p_glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

void Effects_Init(i32 glMajor)
{
	gReady = 0;
	gLighting = enabled("SPIDEY_EFFECTS");
	gSmoothLight = enabled("SPIDEY_SMOOTH_LIGHT");
	gHaze = enabled("SPIDEY_HAZE");
	gSoftSmoke = enabled("SPIDEY_SOFT_SMOKE");
	gCastShadows = enabled("SPIDEY_SHADOWS");
	gWorldShadows = enabled("SPIDEY_WORLD_SHADOWS");
	gLights = enabled("SPIDEY_LIGHTS");
	gReflections = enabled("SPIDEY_REFLECTIONS");
	if ((!gSmoothLight && !gLighting && !gHaze && !gSoftSmoke && !gCastShadows && !gWorldShadows && !gLights && !gReflections) || glMajor < 3)
	{
		printf("Effects: off\n");
		return;
	}
#define LOAD(type, name) \
	p_##name = reinterpret_cast<type>(SDL_GL_GetProcAddress(#name)); \
	if (!p_##name) \
	{ \
		printf("Effects: off, no " #name "\n"); \
		return; \
	}
	GL_FUNCTIONS(LOAD)
#undef LOAD
	gShadowProgram = buildProgram(SHADOW);
	gShadowBlurProgram = buildProgram(SHADOW_BLUR);
	gShadowEnlargeProgram = buildProgram(SHADOW_ENLARGE);
	gBrightProgram = buildProgram(BRIGHT);
	gBlurProgram = buildProgram(BLUR);
	gCopyProgram = buildProgram(COPY);
	gHorizonProgram = buildProgram(HORIZON);
	gHazeProgram = buildProgram(HAZE);
	gCityProgram = buildProgram(CITY);
	gSmokeProgram = buildProgram(SMOKE, SMOKE_VERTEX);
	gCastProgram = buildProgram(CAST, CAST_VERTEX);
	gBehindProgram = buildProgram(BEHIND, CAST_VERTEX);
	gQuadProgram = buildProgram(SMOOTH_QUAD, SMOOTH_VERTEX);
	gLitProgram = buildProgram(SMOOTH_LIT, SMOOTH_VERTEX);
	gWorldProgram = buildProgram(WORLD_CAST, CAST_VERTEX);
	gLightsProgram = buildProgram(LIGHTS);
	gMirrorProgram = buildProgram(MIRROR, MIRROR_VERTEX);
	gDistanceProgram = buildProgram(DISTANCE, MIRROR_VERTEX);
	glGenTextures(1, &gDistanceTexture);
	if (!gDistanceProgram || !gWorldProgram || !gLightsProgram || !gMirrorProgram || !gQuadProgram || !gLitProgram || !gCastProgram || !gBehindProgram || !gSmokeProgram || !gHorizonProgram || !gHazeProgram || !gCityProgram || !gShadowProgram || !gShadowBlurProgram || !gShadowEnlargeProgram || !gBrightProgram || !gBlurProgram || !gCopyProgram)
	{
		printf("Effects: off, a shader did not link\n");
		return;
	}
	p_glGenFramebuffers(1, &gFramebuffer);
	GLuint textures[8];
	glGenTextures(8, textures);
	gDepthTexture = textures[0];
	gColorTexture = textures[1];
	gShadowTexture[0] = textures[2];
	gShadowTexture[1] = textures[7];
	gGlowTexture[0] = textures[3];
	gGlowTexture[1] = textures[4];
	gHorizonTexture = textures[5];
	gSolidTexture = textures[6];
	gTextureW = gTextureH = 0;

	// the characters and the level as seen from the light, only depth
	gCastShadows = shadowMap(&gCastTexture, &gCastFramebuffer, CAST_SIZE) && gCastShadows;
	gCastShadows = shadowMap(&gBehindTexture, &gBehindFramebuffer, CAST_SIZE) && gCastShadows;
	gWorldShadows = shadowMap(&gWorldTexture, &gWorldFramebuffer, WORLD_SIZE) && gWorldShadows;
	p_glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glBindTexture(GL_TEXTURE_2D, 0);
	gReady = 1;
	printf("Effects: smooth light %d, lighting %d, shadows %d, haze %d, soft smoke %d, level shadows %d, lights %d, reflections %d\n",
		gSmoothLight, gLighting, gCastShadows, gHaze, gSoftSmoke, gWorldShadows, gLights, gReflections);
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

// The contact shadows are soft, more than about 1080 lines only cost time.
static i32 shadowSize(i32 size)
{
	i32 part = (gH + 1079) / 1080;
	if (part < 2)
		part = 2;
	return size > part ? size / part : 1;
}

static void begin(void)
{
	Plat_GfxFlushPolys();
	Effects_EndSmooth();
	glPushAttrib(GL_ALL_ATTRIB_BITS);
	p_glBlendEquation(GL_FUNC_ADD);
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
		for (i32 i = 0; i < 2; i++)
			allocate(gShadowTexture[i], GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, shadowSize(gW), shadowSize(gH), GL_LINEAR);
		for (i32 i = 0; i < 2; i++)
			allocate(gGlowTexture[i], GL_RGBA16F, GL_RGBA, GL_FLOAT, half(half(gW)), half(half(gH)), GL_LINEAR);
		if (gReflections)
			allocate(gDistanceTexture, GL_R32F, GL_RED, GL_FLOAT, gW, gH, GL_NEAREST);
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
		Plat_GfxFlushPolys();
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
		Plat_GfxFlushPolys();
		p_glUniform4f(options[lit], textured, modulate, 0.0f, 0.0f);
		lastOptions[lit] = wanted;
	}
	if (lit)
	{
		// only when another model starts
		static SPlatSmooth last;
		if (memcmp(last.light, gPlatSmooth.light, sizeof(SPlatSmooth) - offsetof(SPlatSmooth, light)))
		{
			Plat_GfxFlushPolys();
			last = gPlatSmooth;
			p_glUniform3fv(lights, 3, &last.light[0][0]);
			p_glUniform3fv(colors, 3, &last.color[0][0]);
			p_glUniform3fv(ambient, 1, last.ambient);
			p_glUniform3fv(fogColor, 1, last.fogColor);
			p_glUniform4f(power, last.power, 0.0f, 0.0f, 0.0f);
		}
	}
	return true;
}

void Effects_EndSmooth(void)
{
	if (!gSmoothBound)
		return;
	Plat_GfxFlushPolys();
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

static void setAxis(GLuint program, const char* name, const f32* axis, f32 start)
{
	p_glUniform4f(p_glGetUniformLocation(program, name), axis[0], axis[1], axis[2], start);
}

// axes of the light: x and y across, z along the light
static bool lightAxes(f32 (*axis)[3], const f32* light)
{
	f32 len = (f32)sqrt(dot(light, light));
	if (!(len > 0.0f))
		return false;
	for (i32 i = 0; i < 3; i++) axis[2][i] = light[i] / len;
	i32 pick = fabs(axis[2][0]) < 0.7 ? 0 : 1;
	f32 along = axis[2][pick];
	for (i32 i = 0; i < 3; i++) axis[0][i] = (i == pick ? 1.0f : 0.0f) - along * axis[2][i];
	len = (f32)sqrt(dot(axis[0], axis[0]));
	for (i32 i = 0; i < 3; i++) axis[0][i] /= len;
	for (i32 i = 0; i < 3; i++)
		axis[1][i] = axis[2][(i + 1) % 3] * axis[0][(i + 2) % 3] - axis[2][(i + 2) % 3] * axis[0][(i + 1) % 3];
	return true;
}

// Spider-Man stands this far above the ground.
static const f32 PLAYER_GAP = 4.0f;

void Plat_GfxCastShadows(f32 rhwScale, f32 focal, const f32* light, const f32* down)
{
	i32 count = gCasterCount / 3 * 3, receivers = gReceiverCount / 3 * 3;
	if (!count || !receivers || !gReady || !gCastShadows || !gPlatWideScene || gW <= 0 || gH <= 0 || !(focal > 1.0f))
		return;

	f32 axis[3][3];
	if (!lightAxes(axis, light))
		return;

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
	f32 depth = high[2] - low[2], behindDepth = depth + 1700.0f;

	// the world polys the shadows can reach
	const f32 reach[3][2] = { { low[0], low[0] + size }, { low[1], low[1] + size }, { low[2], low[2] + behindDepth } };
	i32 drawn = 0;
	for (i32 i = 0; i < receivers; i += 3)
	{
		f32 seen[3][3];
		i32 before[3] = { 0, 0, 0 }, after[3] = { 0, 0, 0 };
		for (i32 k = 0; k < 3; k++)
		{
			const SShadowPoint& in = gReceivers[i + k];
			f32 z = in.rhw > 0.0f ? rhwScale / in.rhw : 1e9f;
			f32 view[3] = { in.viewX * scaleX * z, in.viewY * scaleY * z, z };
			for (i32 n = 0; n < 3; n++)
			{
				f32 at = dot(view, axis[n]);
				seen[k][n] = at;
				before[n] += at < reach[n][0];
				after[n] += at > reach[n][1];
			}
		}
		bool outside = false;
		for (i32 n = 0; n < 3; n++)
			outside = outside || before[n] == 3 || after[n] == 3;
		for (i32 k = 0; !outside && k < 3; k++)
		{
			SDrawPoint& behind = gBehindPoints[drawn];
			behind.x = (seen[k][0] - low[0]) / size * 2.0f - 1.0f;
			behind.y = (seen[k][1] - low[1]) / size * 2.0f - 1.0f;
			behind.depth = (seen[k][2] - low[2]) / behindDepth * 2.0f - 1.0f;
			SDrawPoint& out = gCastPoints[drawn++];
			const SShadowPoint& in = gReceivers[i + k];
			out.at[0] = in.viewX * scaleX;
			out.at[1] = in.viewY * scaleY;
			out.at[2] = in.rhw / rhwScale;
			out.at[3] = 1.0f;
			out.x = in.x;
			out.y = in.y;
			out.depth = in.depth;
		}
	}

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
	for (i32 i = 0; i < used; i++)
	{
		gDrawPoints[i].x = (map[i][0] - low[0]) / size * 2.0f - 1.0f;
		gDrawPoints[i].y = (map[i][1] - low[1]) / size * 2.0f - 1.0f;
		gDrawPoints[i].depth = (map[i][2] - low[2]) / depth * 2.0f - 1.0f;
	}
	drawArrays(used);

	// A character on a box must not throw a second shadow on the floor under it.
	p_glBindFramebuffer(GL_FRAMEBUFFER, gBehindFramebuffer);
	glClear(GL_DEPTH_BUFFER_BIT);
	p_glUseProgram(gBehindProgram);
	p_glUniform1i(p_glGetUniformLocation(gBehindProgram, "tex"), 0);
	p_glUniform4f(p_glGetUniformLocation(gBehindProgram, "size"), depth, behindDepth, 1.0f / CAST_SIZE, 0.0f);
	glBindTexture(GL_TEXTURE_2D, gCastTexture);
	drawArrays(drawn, gBehindPoints);
	p_glBindFramebuffer(GL_FRAMEBUFFER, 0);
	end();

	// Draw the world polys near the characters once more, only darker. The
	// same depth as before keeps hidden parts hidden.
	glPushAttrib(GL_ALL_ATTRIB_BITS);
	p_glUseProgram(gCastProgram);
	p_glUniform1i(p_glGetUniformLocation(gCastProgram, "tex"), 0);
	setAxis(gCastProgram, "lightX", axis[0], low[0]);
	setAxis(gCastProgram, "lightY", axis[1], low[1]);
	setAxis(gCastProgram, "lightZ", axis[2], low[2]);
	p_glUniform4f(p_glGetUniformLocation(gCastProgram, "size"), size, depth, behindDepth, 0.0f);
	p_glUniform1i(p_glGetUniformLocation(gCastProgram, "behind"), 1);
	p_glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, gBehindTexture);
	p_glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, gCastTexture);
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_EQUAL);
	glDepthMask(GL_FALSE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_ZERO, GL_SRC_COLOR);
	drawArrays(drawn, gCastPoints);
	p_glUseProgram(0);
	glPopAttrib();
}

// The passes over the finished solid picture do not change the depth, so the
// first of them copies it for all.
static bool gDepthCopied;

static void copyDepth(void)
{
	glBindTexture(GL_TEXTURE_2D, gDepthTexture);
	if (!gDepthCopied)
		glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, gX, gY, gW, gH);
	gDepthCopied = true;
}

void Plat_GfxContactShadows(f32 nearPlane, f32 depthRange, f32 focal)
{
	gDepthCopied = false;
	gSmokeRange = 0.0f;
	if (!gReady || (!gLighting && !gSoftSmoke) || !gPlatWideScene || gW <= 0 || gH <= 0 || !(focal > 1.0f))
		return;
	begin();
	copyDepth();

	gSmokeRange = depthRange;
	i32 width = shadowSize(gW), height = shadowSize(gH);
	if (gLighting && drawTo(gShadowTexture[0], width, height))
	{
		p_glUseProgram(gShadowProgram);
		p_glUniform1i(p_glGetUniformLocation(gShadowProgram, "depthTex"), 0);
		setCamera(gShadowProgram, nearPlane, depthRange, focal);
		drawAll();

		// smooth at the small size, then enlarge
		for (i32 pass = 0; pass < 2; pass++)
		{
			GLuint program = pass ? gShadowEnlargeProgram : gShadowBlurProgram;
			drawTo(pass ? 0 : gShadowTexture[1], width, height);
			p_glUseProgram(program);
			p_glUniform1i(p_glGetUniformLocation(program, "depthTex"), 0);
			p_glUniform1i(p_glGetUniformLocation(program, "tex"), 1);
			p_glUniform2f(p_glGetUniformLocation(program, "texel"), 1.0f / width, 1.0f / height);
			setCamera(program, nearPlane, depthRange, focal);
			p_glActiveTexture(GL_TEXTURE1);
			glBindTexture(GL_TEXTURE_2D, gShadowTexture[pass]);
			p_glActiveTexture(GL_TEXTURE0);
			if (pass)
			{
				glEnable(GL_BLEND);
				glBlendFunc(GL_ZERO, GL_SRC_COLOR);
			}
			drawAll();
		}
	}
	end();
}

static void useScene(GLuint program, f32 nearPlane, f32 depthRange, f32 focal)
{
	p_glUseProgram(program);
	p_glUniform1i(p_glGetUniformLocation(program, "depthTex"), 0);
	p_glUniform1i(p_glGetUniformLocation(program, "tex"), 1);
	p_glUniform1i(p_glGetUniformLocation(program, "extraTex"), 2);
	setCamera(program, nearPlane, depthRange, focal);
}

static struct
{
	bool on, misty;
	f32 scaleX, scaleY, rhwScale, ground[4];
	// the painted sky ends here, see SPlatSkyFoot
	bool foot, alone;
	f32 up[3], from, to;
} gHazeNow;

static f32 smoothStep(f32 from, f32 to, f32 x)
{
	x = (x - from) / (to - from);
	x = x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x;
	return x * x * (3.0f - 2.0f * x);
}

// The painted city waits for its mist: 0 no, 1 not drawn yet, 2 drawn, 3 done
static i32 gCityState;
static f32 gCityCamera[3];
static SPlatSkyFoot gCityFoot;

// How much of a see-through poly is left behind the haze, 1 for all of it.
f32 Effects_HazeClear(const SShadowPoint& point)
{
	if (!gHazeNow.on || !(point.rhw > 0.0f))
		return 1.0f;
	f32 z = gHazeNow.rhwScale / point.rhw;
	if (gHazeNow.foot && z > 400000.0f)
	{
		// a painted building of the background
		if (gCityState == 1 || gCityState == 2)
		{
			gCityState = 2;
			return 1.0f;
		}
		const f32 x = point.viewX * gHazeNow.scaleX, y = point.viewY * gHazeNow.scaleY;
		const f32* up = gHazeNow.up;
		f32 down = -(x * up[0] + y * up[1] + up[2]) / sqrtf(x * x + y * y + 1.0f);
		return 1.0f - smoothStep(gHazeNow.from, gHazeNow.to, down);
	}
	// The far city of Enter Electro has cut out edges, so it is drawn after the
	// haze. It is a part of the sky, and the shader leaves the sky alone too.
	if (gHazeNow.alone || (PLAT_IS_SM2 && z > 400000.0f))
		return 1.0f;
	f32 start = gHazeNow.misty ? 8000.0f : 2500.0f;
	f32 clear = 1.0f - 0.6f * (1.0f - expf(-(z > start ? z - start : 0.0f) / 11000.0f));
	if (gHazeNow.misty)
	{
		const f32* ground = gHazeNow.ground;
		f32 height = ground[3] + z * (point.viewX * gHazeNow.scaleX * ground[0]
			+ point.viewY * gHazeNow.scaleY * ground[1] + ground[2]);
		if (gHazeNow.foot && gCityFoot.numRaised)
		{
			const f32* axisX = gCityFoot.axisX;
			const f32* axisZ = gCityFoot.axisZ;
			const f32 x = point.viewX * gHazeNow.scaleX, y = point.viewY * gHazeNow.scaleY;
			const f32 atX = axisX[3] + z * (x * axisX[0] + y * axisX[1] + axisX[2]);
			const f32 atZ = axisZ[3] + z * (x * axisZ[0] + y * axisZ[1] + axisZ[2]);
			for (i32 i = 0; i < gCityFoot.numRaised; i++)
			{
				const f32* box = gCityFoot.raised[i];
				f32 out = 0.0f;
				out = box[0] - atX > out ? box[0] - atX : out;
				out = atX - box[1] > out ? atX - box[1] : out;
				out = box[2] - atZ > out ? box[2] - atZ : out;
				out = atZ - box[3] > out ? atZ - box[3] : out;
				height -= gCityFoot.raisedBy[i] * (1.0f - smoothStep(100.0f, 300.0f, out));
			}
		}
		clear *= 1.0f - (1.0f - smoothStep(-200.0f, 1200.0f, height)) * smoothStep(300.0f, 2000.0f, z);
	}
	return clear;
}

// Some rooftop levels of the first game have five flat layers of mist in one
// color, far outside of the city. They do not have the color of the background,
// so they look like boards in the air.
bool Effects_LooseMist(const SShadowPoint* points, i32 count)
{
	if (!gHazeNow.on || !gHazeNow.misty || PLAT_IS_SM2)
		return false;
	f32 low[3] = { 0.0f, 0.0f, 0.0f }, high[3] = { 0.0f, 0.0f, 0.0f };
	for (i32 i = 0; i < count; i++)
	{
		if (!(points[i].rhw > 0.0f))
			return false;
		const f32 z = gHazeNow.rhwScale / points[i].rhw;
		if (z < 3000.0f || z > 400000.0f)
			return false;
		const f32 x = points[i].viewX * gHazeNow.scaleX * z, y = points[i].viewY * gHazeNow.scaleY * z;
		const f32 at[3] = { x, z, x * gHazeNow.up[0] + y * gHazeNow.up[1] + z * gHazeNow.up[2] };
		for (i32 k = 0; k < 3; k++)
		{
			low[k] = i == 0 || at[k] < low[k] ? at[k] : low[k];
			high[k] = i == 0 || at[k] > high[k] ? at[k] : high[k];
		}
	}
	return (high[0] - low[0] > 1000.0f || high[1] - low[1] > 1000.0f) && high[2] - low[2] < 20.0f;
}

static void setFoot(GLuint program, const SPlatSkyFoot* foot)
{
	p_glUniform4f(p_glGetUniformLocation(program, "sun"), foot ? foot->sun[0] : 0.0f, foot ? foot->sun[1] : 0.0f, foot ? foot->sun[2] : 0.0f, foot ? foot->alone ? 2.0f : 1.0f : 0.0f);
	if (!foot)
		return;
	p_glUniform4f(p_glGetUniformLocation(program, "footColor"), foot->color[0][0], foot->color[0][1], foot->color[0][2], 1.0f);
	p_glUniform4f(p_glGetUniformLocation(program, "sunColor"), foot->color[1][0], foot->color[1][1], foot->color[1][2], 1.0f);
	p_glUniform2f(p_glGetUniformLocation(program, "range"), foot->from, foot->to);
}

void Plat_GfxHaze(f32 nearPlane, f32 depthRange, f32 rhwScale, f32 focal, const f32* up, const f32* ground, const SPlatSkyFoot* foot)
{
	gHazeNow.on = false;
	gCityState = 0;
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
	copyDepth();
	p_glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, gColorTexture);
	glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, gX, gY, gW, gH);
	p_glActiveTexture(GL_TEXTURE0);

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	if (drawTo(gHorizonTexture, 1, 1))
	{
		if (frames == 1)
		{
			// the level may start with no sky in the picture
			const f32* color = foot ? foot->color[0] : gEffectsSkyColor;
			glClearColor(color[0], color[1], color[2], 1.0f);
			glClear(GL_COLOR_BUFFER_BIT);
		}
		useScene(gHorizonProgram, nearPlane, depthRange, focal);
		p_glUniform4f(p_glGetUniformLocation(gHorizonProgram, "up"), up[0], up[1], up[2], frames < 5 ? 1.0f : Interp_PerPicture(0.06f));
		setFoot(gHorizonProgram, foot);
		drawAll();

		drawTo(0, 0, 0);
		useScene(gHazeProgram, nearPlane, depthRange, focal);
		f32 size = gH / 1080.0f;
		p_glUniform2f(p_glGetUniformLocation(gHazeProgram, "texel"), size / gW, size / gH);
		p_glUniform4f(p_glGetUniformLocation(gHazeProgram, "up"), up[0], up[1], up[2], ground ? 1.0f : 0.0f);
		p_glUniform4f(p_glGetUniformLocation(gHazeProgram, "skyColor"), gEffectsSkyColor[0], gEffectsSkyColor[1], gEffectsSkyColor[2], ground && !PLAT_IS_SM2 ? 1.0f : 0.0f);
		setFoot(gHazeProgram, foot);
		if (ground)
			p_glUniform4f(p_glGetUniformLocation(gHazeProgram, "ground"), ground[0], ground[1], ground[2], ground[3]);
		f32 by[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		for (i32 i = 0; foot && i < foot->numRaised; i++)
		{
			char name[] = "raised0";
			name[6] = static_cast<char>('0' + i);
			const f32* box = foot->raised[i];
			p_glUniform4f(p_glGetUniformLocation(gHazeProgram, name), box[0], box[1], box[2], box[3]);
			by[i] = foot->raisedBy[i];
		}
		p_glUniform4f(p_glGetUniformLocation(gHazeProgram, "raisedBy"), by[0], by[1], by[2], by[3]);
		if (foot && foot->numRaised)
		{
			p_glUniform4f(p_glGetUniformLocation(gHazeProgram, "axisX"), foot->axisX[0], foot->axisX[1], foot->axisX[2], foot->axisX[3]);
			p_glUniform4f(p_glGetUniformLocation(gHazeProgram, "axisZ"), foot->axisZ[0], foot->axisZ[1], foot->axisZ[2], foot->axisZ[3]);
		}
		p_glActiveTexture(GL_TEXTURE2);
		glBindTexture(GL_TEXTURE_2D, gHorizonTexture);
		p_glActiveTexture(GL_TEXTURE0);
		drawAll();

		gCityState = foot ? 1 : 0;
		gCityCamera[0] = nearPlane;
		gCityCamera[1] = depthRange;
		gCityCamera[2] = focal;
		if (foot)
			gCityFoot = *foot;
		gHazeNow.on = true;
		gHazeNow.misty = ground != 0;
		gHazeNow.foot = foot != 0;
		gHazeNow.alone = foot && foot->alone;
		for (i32 i = 0; i < 3; i++)
			gHazeNow.up[i] = up[i];
		gHazeNow.from = foot ? foot->from : 0.0f;
		gHazeNow.to = foot ? foot->to : 0.0f;
		gHazeNow.scaleX = 640.0f * gPlatWideScale / focal;
		gHazeNow.scaleY = 480.0f / focal;
		gHazeNow.rhwScale = rhwScale;
		for (i32 i = 0; ground && i < 4; i++)
			gHazeNow.ground[i] = ground[i];
	}
	end();
}

void Plat_GfxCityMist(void)
{
	const i32 state = gCityState;
	gCityState = 3;
	if (state != 2 || !gReady)
		return;
	begin();
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glBindTexture(GL_TEXTURE_2D, gDepthTexture);
	useScene(gCityProgram, gCityCamera[0], gCityCamera[1], gCityCamera[2]);
	p_glUniform4f(p_glGetUniformLocation(gCityProgram, "up"), gHazeNow.up[0], gHazeNow.up[1], gHazeNow.up[2], 0.0f);
	setFoot(gCityProgram, &gCityFoot);
	drawAll();
	end();
}

bool Effects_BeginSmoke(bool textured, bool modulate)
{
	if (!gReady || !gSoftSmoke || !gPlatWideScene || !(gSmokeRange > 0.0f))
		return false;
	static i32 last;
	i32 wanted = textured + 2 * modulate;
	if (gSmoothBound == gSmokeProgram && last == wanted)
		return true;
	Plat_GfxFlushPolys();
	gSmoothBound = gSmokeProgram;
	last = wanted;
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
	// the panel comes next
	gHazeNow.on = false;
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

bool Effects_WantPoints(void)
{
	return gReady && (gCastShadows || gWorldShadows || gReflections);
}

bool Plat_GfxHasWorldShadows(void)
{
	return gReady && gWorldShadows;
}

bool Plat_GfxHasLights(void)
{
	return gReady && gLights && gPlatWideScene;
}

void Plat_GfxSolidDone(void)
{
	gCasterCount = gReceiverCount = 0;
	gHazeNow.on = false;
}

static i32 addDrawPoint(i32 count, const SShadowPoint& in, f32 scaleX, f32 scaleY, f32 rhwScale)
{
	f32 near1 = in.rhw / rhwScale;
	SDrawPoint out = { { in.viewX * scaleX, in.viewY * scaleY, near1, in.shine * near1 }, in.x, in.y, in.depth };
	gDrawPoints[count] = out;
	return count + 1;
}

// Draws solid polys once more over themselves, only the pixels that are seen.
static void drawPoints(i32 count, GLenum depthFunc = GL_EQUAL)
{
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(depthFunc);
	glDepthMask(GL_FALSE);
	glDisable(GL_CULL_FACE);
	drawArrays(count);
}

// ---------------------------------------------------------- level shadows

struct SWorldPoint
{
	f32 u, v;
	f32 at[3];
};
struct SWorldBatch
{
	GLuint texture;	// 0 when it has no holes
	i32 start, count;
};
static SWorldPoint* gWorldPoints;
static i32 gWorldCount, gWorldSpace;
static SWorldBatch gWorldBatches[4096];
static i32 gWorldBatchCount;
static u32 gWorldKey;
static bool gWorldReady, gWorldDrawn;

void Effects_TexturesChanged(void)
{
	gWorldReady = false;
}

bool Plat_GfxWorldChanged(u32 key)
{
	return !gWorldReady || key != gWorldKey;
}

void Plat_GfxWorldBegin(void)
{
	gWorldCount = gWorldBatchCount = 0;
}

void Effects_AddWorldFace(u32 texture, const SPlatWorldPoint* corners)
{
	if (gWorldCount + 6 > gWorldSpace)
	{
		i32 space = gWorldSpace ? gWorldSpace * 2 : 60000;
		SWorldPoint* points = static_cast<SWorldPoint*>(realloc(gWorldPoints, space * sizeof(SWorldPoint)));
		if (!points)
			return;
		gWorldPoints = points;
		gWorldSpace = space;
	}
	if (!gWorldBatchCount || gWorldBatches[gWorldBatchCount - 1].texture != texture)
	{
		if (gWorldBatchCount == (i32)(sizeof(gWorldBatches) / sizeof(gWorldBatches[0])))
			return;
		SWorldBatch batch = { texture, gWorldCount, 0 };
		gWorldBatches[gWorldBatchCount++] = batch;
	}
	static const i32 order[6] = { 0, 1, 2, 2, 1, 3 };
	for (i32 i = 0; i < 6; i++)
	{
		const SPlatWorldPoint& in = corners[order[i]];
		SWorldPoint out = { in.u, in.v, { in.x, in.y, in.z } };
		gWorldPoints[gWorldCount++] = out;
	}
	gWorldBatches[gWorldBatchCount - 1].count += 6;
}

void Plat_GfxWorldEnd(u32 key)
{
	gWorldKey = key;
	gWorldReady = true;
	gWorldDrawn = false;
}

// Camera to world, rows are the axes of the camera. The game keeps rotations in
// steps of 1/4096, so the turned around matrix is not the exact inverse. Far
// from the middle of the level the difference is some units, and other ones in
// every picture, which makes the shadows shake.
static bool invertAxes(f32 (*out)[3], const f32* axes)
{
	f64 m[3][3];
	for (i32 i = 0; i < 3; i++)
		for (i32 k = 0; k < 3; k++)
			m[i][k] = axes[i * 4 + k];
	f64 size = 0.0;
	for (i32 i = 0; i < 3; i++)
		size += m[0][i] * (m[1][(i + 1) % 3] * m[2][(i + 2) % 3] - m[1][(i + 2) % 3] * m[2][(i + 1) % 3]);
	if (size < 0.0001 && size > -0.0001)
		return false;
	for (i32 k = 0; k < 3; k++)
		for (i32 i = 0; i < 3; i++)
			out[k][i] = (f32)((m[(i + 1) % 3][(k + 1) % 3] * m[(i + 2) % 3][(k + 2) % 3]
				- m[(i + 1) % 3][(k + 2) % 3] * m[(i + 2) % 3][(k + 1) % 3]) / size);
	return true;
}

void Plat_GfxWorldShadows(f32 rhwScale, f32 focal, const f32* light, const f32* axes)
{
	i32 receivers = gReceiverCount / 3 * 3, casters = gCasterCount / 3 * 3;
	if (!gReady || !gWorldShadows || !gWorldReady || !gWorldCount || !receivers || !gPlatWideScene
		|| gW <= 0 || gH <= 0 || !(focal > 1.0f))
		return;
	f32 axis[3][3];
	f32 back[3][3];
	if (!lightAxes(axis, light) || !invertAxes(back, axes))
		return;

	// The map covers a square around a point in front of the camera. It moves
	// in big steps of whole points, so it is drawn again only now and then and
	// the shadows stay the same.
	const f32 SIDE = 9000.0f, GRID = SIDE / WORLD_SIZE * 320.0f;
	f32 middle[3];
	for (i32 i = 0; i < 3; i++)
		middle[i] = -(axes[12] * back[0][i] + axes[13] * back[1][i] + axes[14] * back[2][i]) + back[2][i] * 2200.0f;
	static f32 low[3], depth;
	f32 wanted[2];
	for (i32 n = 0; n < 2; n++)
		wanted[n] = (f32)floor(dot(middle, axis[n]) / GRID + 0.5f) * GRID - SIDE * 0.5f;
	if (!gWorldDrawn || wanted[0] != low[0] || wanted[1] != low[1])
	{
		f32 first = 1e12f, last = -1e12f;
		for (i32 i = 0; i < gWorldCount; i++)
		{
			f32 at = dot(gWorldPoints[i].at, axis[2]);
			if (at < first) first = at;
			if (at > last) last = at;
		}
		low[0] = wanted[0];
		low[1] = wanted[1];
		low[2] = first - 10.0f;
		depth = last + 10.0f - low[2];
		begin();
		p_glBindFramebuffer(GL_FRAMEBUFFER, gWorldFramebuffer);
		glViewport(0, 0, WORLD_SIZE, WORLD_SIZE);
		// world to map, by columns
		GLfloat matrix[16];
		for (i32 row = 0; row < 3; row++)
		{
			f32 size = row < 2 ? SIDE : depth;
			for (i32 i = 0; i < 3; i++)
				matrix[i * 4 + row] = axis[row][i] * 2.0f / size;
			matrix[12 + row] = -low[row] * 2.0f / size - 1.0f;
		}
		matrix[3] = matrix[7] = matrix[11] = 0.0f;
		matrix[15] = 1.0f;
		glLoadMatrixf(matrix);
		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LEQUAL);
		glDepthRange(0.0, 1.0);
		glDepthMask(GL_TRUE);
		glClearDepth(1.0);
		glClear(GL_DEPTH_BUFFER_BIT);
		glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
		glAlphaFunc(GL_GREATER, 0.5f);
		glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
		glEnableClientState(GL_VERTEX_ARRAY);
		glEnableClientState(GL_TEXTURE_COORD_ARRAY);
		glTexCoordPointer(2, GL_FLOAT, sizeof(SWorldPoint), &gWorldPoints[0].u);
		glVertexPointer(3, GL_FLOAT, sizeof(SWorldPoint), gWorldPoints[0].at);
		for (i32 i = 0; i < gWorldBatchCount; i++)
		{
			const SWorldBatch& batch = gWorldBatches[i];
			if (batch.texture)
			{
				glEnable(GL_TEXTURE_2D);
				glEnable(GL_ALPHA_TEST);
				glBindTexture(GL_TEXTURE_2D, batch.texture);
			}
			else
			{
				glDisable(GL_TEXTURE_2D);
				glDisable(GL_ALPHA_TEST);
			}
			glDrawArrays(GL_TRIANGLES, batch.start, batch.count);
		}
		glPopClientAttrib();
		p_glBindFramebuffer(GL_FRAMEBUFFER, 0);
		end();
		gWorldDrawn = true;
	}

	// the axes as the camera sees them, y points up there
	f32 seen[3][3], start[3];
	for (i32 n = 0; n < 3; n++)
	{
		for (i32 k = 0; k < 3; k++)
			seen[n][k] = dot(axis[n], back[k]);
		start[n] = low[n] + axes[12] * seen[n][0] + axes[13] * seen[n][1] + axes[14] * seen[n][2];
		seen[n][1] = -seen[n][1];
	}
	f32 scaleX = 640.0f * gPlatWideScale / focal, scaleY = 480.0f / focal;
	i32 count = 0;
	for (i32 i = 0; i < receivers; i++)
		count = addDrawPoint(count, gReceivers[i], scaleX, scaleY, rhwScale);

	if (gTextureW != gW || gTextureH != gH)
	{
		// makes the textures in the new size
		begin();
		end();
	}
	Plat_GfxFlushPolys();
	Effects_EndSmooth();
	glPushAttrib(GL_ALL_ATTRIB_BITS);
	p_glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, gColorTexture);
	glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, gX, gY, gW, gH);
	p_glActiveTexture(GL_TEXTURE0);
	p_glUseProgram(gWorldProgram);
	p_glUniform1i(p_glGetUniformLocation(gWorldProgram, "tex"), 0);
	p_glUniform1i(p_glGetUniformLocation(gWorldProgram, "picture"), 1);
	p_glUniform4f(p_glGetUniformLocation(gWorldProgram, "view"), (f32)gX, (f32)gY, (f32)gW, (f32)gH);
	p_glUniform3fv(p_glGetUniformLocation(gWorldProgram, "skyColor"), 1, gEffectsSkyColor);
	setAxis(gWorldProgram, "lightX", seen[0], start[0]);
	setAxis(gWorldProgram, "lightY", seen[1], start[1]);
	setAxis(gWorldProgram, "lightZ", seen[2], start[2]);
	p_glUniform4f(p_glGetUniformLocation(gWorldProgram, "size"), SIDE, depth, 0.4f, 0.0f);
	glBindTexture(GL_TEXTURE_2D, gWorldTexture);
	glEnable(GL_BLEND);
	glBlendFunc(GL_ZERO, GL_SRC_COLOR);
	drawPoints(count);
	count = 0;
	for (i32 i = 0; i < casters; i++)
		count = addDrawPoint(count, gCasters[i], scaleX, scaleY, rhwScale);
	p_glUniform4f(p_glGetUniformLocation(gWorldProgram, "size"), SIDE, depth, 0.4f, 1.0f);
	drawPoints(count);
	p_glUseProgram(0);
	glPopAttrib();
}

// ------------------------------------------------------------ reflections

// depth in texture unit 0, colors in unit 1
static void copyPicture(void)
{
	copyDepth();
	p_glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, gColorTexture);
	glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, gX, gY, gW, gH);
	p_glActiveTexture(GL_TEXTURE0);
}

void Plat_GfxReflections(f32 nearPlane, f32 depthRange, f32 rhwScale, f32 focal, const f32* down)
{
	if (!gReady || !gReflections || !gPlatWideScene || gW <= 0 || gH <= 0 || !(focal > 1.0f))
		return;
	f32 scaleX = 640.0f * gPlatWideScale / focal, scaleY = 480.0f / focal;
	i32 count = 0;
	bool any = false;
	for (i32 i = 0; i < gReceiverCount && !any; i++)
		any = gReceivers[i].shine > 0.0f;
	if (!any)
		return;
	begin();
	copyPicture();
	end();

	// The copy of the depth is not exact with multisampling, so the characters
	// get a small offset.
	glPushAttrib(GL_ALL_ATTRIB_BITS);
	for (i32 i = 0; i < gCasterCount / 3 * 3; i++)
		count = addDrawPoint(count, gCasters[i], scaleX, scaleY, rhwScale);
	if (drawTo(gDistanceTexture, gW, gH))
	{
		p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, gDepthTexture, 0);
		glDisable(GL_SCISSOR_TEST);
		glDisable(GL_BLEND);
		glDisable(GL_ALPHA_TEST);
		glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
		glClear(GL_COLOR_BUFFER_BIT);
		p_glUseProgram(gDistanceProgram);
		glEnable(GL_POLYGON_OFFSET_FILL);
		glPolygonOffset(-2.0f, -4.0f);
		if (count)
			drawPoints(count, GL_LEQUAL);
		p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, 0, 0);
	}
	p_glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glPopAttrib();

	count = 0;
	for (i32 i = 0; i + 2 < gReceiverCount; i += 3)
		for (i32 k = 0; gReceivers[i].shine > 0.0f && k < 3; k++)
			count = addDrawPoint(count, gReceivers[i + k], scaleX, scaleY, rhwScale);
	glPushAttrib(GL_ALL_ATTRIB_BITS);
	useScene(gMirrorProgram, nearPlane, depthRange, focal);
	p_glUniform2f(p_glGetUniformLocation(gMirrorProgram, "texel"), gH / 1080.0f / gW, 1.0f / 1080.0f);
	p_glUniform4f(p_glGetUniformLocation(gMirrorProgram, "down"), down[0], down[1], down[2], 0.0f);
	glBindTexture(GL_TEXTURE_2D, gDepthTexture);
	p_glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, gColorTexture);
	p_glActiveTexture(GL_TEXTURE2);
	glBindTexture(GL_TEXTURE_2D, gDistanceTexture);
	p_glActiveTexture(GL_TEXTURE0);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	drawPoints(count);
	p_glUseProgram(0);
	glPopAttrib();
}

// ----------------------------------------------------------------- lights

struct SLight
{
	f32 at[3], color[3];	// both times the power
	f32 power;
};
static SLight gLightList[64];
static i32 gLightCount;
static const i32 LIGHTS_DRAWN = 12;

void Effects_AddLight(const SShadowPoint* points, i32 count, const f32* color, f32 rhwScale, f32 focal)
{
	f32 view[8][3], at[3] = { 0.0f, 0.0f, 0.0f };
	for (i32 i = 0; i < count; i++)
	{
		if (!(points[i].rhw > 0.0f))
			return;
		f32 z = rhwScale / points[i].rhw;
		view[i][0] = points[i].viewX * 640.0f * gPlatWideScale / focal * z;
		view[i][1] = points[i].viewY * 480.0f / focal * z;
		view[i][2] = z;
		for (i32 n = 0; n < 3; n++)
			at[n] += view[i][n] / count;
	}
	f32 area = 0.0f;
	for (i32 i = 2; i < count; i++)
	{
		f32 a[3], b[3], sum = 0.0f;
		for (i32 n = 0; n < 3; n++)
		{
			a[n] = view[i - 1][n] - view[0][n];
			b[n] = view[i][n] - view[0][n];
		}
		for (i32 n = 0; n < 3; n++)
		{
			f32 side = a[(n + 1) % 3] * b[(n + 2) % 3] - a[(n + 2) % 3] * b[(n + 1) % 3];
			sum += side * side;
		}
		area += 0.5f * (f32)sqrt(sum);
	}
	f32 power = area * (color[0] + color[1] + color[2]) / 3.0f;
	if (!(power > 1.0f) || at[2] > 12000.0f)
		return;
	SLight* pick = 0;
	for (i32 i = 0; i < gLightCount && !pick; i++)
	{
		f32 away = 0.0f;
		for (i32 n = 0; n < 3; n++)
			away += (at[n] - gLightList[i].at[n] / gLightList[i].power) * (at[n] - gLightList[i].at[n] / gLightList[i].power);
		if (away < 220.0f * 220.0f)
			pick = &gLightList[i];
	}
	if (!pick)
	{
		if (gLightCount == (i32)(sizeof(gLightList) / sizeof(gLightList[0])))
			return;
		pick = &gLightList[gLightCount++];
		memset(pick, 0, sizeof(*pick));
	}
	for (i32 n = 0; n < 3; n++)
	{
		pick->at[n] += at[n] * power;
		pick->color[n] += color[n] * area / 3.0f;
	}
	pick->power += power;
}

void Plat_GfxLights(f32 nearPlane, f32 depthRange, f32 focal)
{
	i32 count = gLightCount;
	gLightCount = 0;
	if (!count || !Plat_GfxHasLights() || gW <= 0 || gH <= 0 || !(focal > 1.0f))
		return;
	f32 places[LIGHTS_DRAWN][4], colors[LIGHTS_DRAWN][3];
	memset(colors, 0, sizeof(colors));
	memset(places, 0, sizeof(places));
	static bool trace = getenv("SPIDEY_TRACE_LIGHTS") != 0;
	for (i32 i = 0; i < LIGHTS_DRAWN && i < count; i++)
	{
		i32 best = i;
		for (i32 k = i + 1; k < count; k++)
			if (gLightList[k].power > gLightList[best].power)
				best = k;
		SLight light = gLightList[best];
		gLightList[best] = gLightList[i];
		f32 size = (f32)sqrt(light.power);
		f32 reach = 150.0f + size * 9.0f;
		if (reach > 1300.0f) reach = 1300.0f;
		f32 strength = size / 110.0f;
		if (strength > 0.75f) strength = 0.75f;
		f32 most = 0.0001f;
		for (i32 n = 0; n < 3; n++)
			if (light.color[n] > most) most = light.color[n];
		for (i32 n = 0; n < 3; n++)
		{
			places[i][n] = light.at[n] / light.power;
			colors[i][n] = light.color[n] / most * strength;
		}
		places[i][3] = 1.0f / reach;
		if (trace)
			printf("LIGHT t=%u %d/%d at=(%.0f,%.0f,%.0f) power=%.0f reach=%.0f color=(%.2f,%.2f,%.2f)\n", (u32)SDL_GetTicks(), i, count,
				places[i][0], places[i][1], places[i][2], light.power, reach, colors[i][0], colors[i][1], colors[i][2]);
	}
	begin();
	copyPicture();
	useScene(gLightsProgram, nearPlane, depthRange, focal);
	p_glUniform4fv(p_glGetUniformLocation(gLightsProgram, "places"), LIGHTS_DRAWN, &places[0][0]);
	p_glUniform3fv(p_glGetUniformLocation(gLightsProgram, "colors"), LIGHTS_DRAWN, &colors[0][0]);
	drawTo(0, 0, 0);
	glEnable(GL_BLEND);
	// bright surfaces take less, so nothing burns out
	glBlendFunc(GL_ONE_MINUS_DST_COLOR, GL_ONE);
	drawAll();
	end();
}

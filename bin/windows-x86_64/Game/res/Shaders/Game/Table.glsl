#ifndef TABLE_GLSL
#define TABLE_GLSL

struct TableFrame
{
	vec4 CamPos;
	vec4 CamRight;
	vec4 CamUp;
	vec4 CamFwd;
	vec4 PrevPos;
	vec4 PrevRight;
	vec4 PrevUp;
	vec4 PrevFwd;
	vec4 LightDir;
	vec4 LightCol;
	vec4 FillDir;
	vec4 FillCol;
	vec4 Pool;
	vec4 Lr;
	vec4 Lu;
	vec4 LExt;
	vec4 Dof;
	vec4 Post;
	vec4 Dust;
	vec4 Grains;
	vec4 Sim0;
	vec4 Sim1;
	vec4 Sim2;
	vec4 Sim3;
	vec4 Mouse;
	vec4 MouseVel;
	vec4 Shock[4];
	vec4 Rects[8];
	vec4 Pads[2];
	vec4 Stat0;
	vec4 Stat1;
	vec4 Stat2;
	vec4 Stat3;
	vec4 Fig0;
	vec4 Fig1;
	vec4 Src[4];
	vec4 Wave;
	vec4 Attract;
	vec4 Wave2;
	vec4 Grains2;
};

layout(std430, set = 0, binding = 0) readonly buffer TableFrameBuffer { TableFrame F; };

#define PI 3.14159265
#define uPH 1.6
#define uTime F.CamPos.w
#define uCamPos F.CamPos.xyz
#define uCamRight F.CamRight.xyz
#define uCamUp F.CamUp.xyz
#define uCamFwd F.CamFwd.xyz
#define uTan vec2(F.CamRight.w, F.CamUp.w)
#define uAspect F.CamFwd.w
#define uPrevPos F.PrevPos.xyz
#define uValid F.PrevPos.w
#define uPrevRight F.PrevRight.xyz
#define uPrevUp F.PrevUp.xyz
#define uPrevFwd F.PrevFwd.xyz
#define uPrevTan vec2(F.PrevRight.w, F.PrevUp.w)
#define uPxFocal F.PrevFwd.w
#define uLightDir F.LightDir.xyz
#define uGlow F.LightDir.w
#define uLightCol F.LightCol.rgb
#define uHaze F.LightCol.w
#define uFillDir F.FillDir.xyz
#define uNear F.FillDir.w
#define uFillCol F.FillCol.rgb
#define uFar F.FillCol.w
#define uPool F.Pool.xy
#define uHMax F.Pool.z
#define uNorm F.Pool.w
#define uLr F.Lr.xyz
#define uShadowOn F.Lr.w
#define uLu F.Lu.xyz
#define uGoboK F.Lu.w
#define uLExt F.LExt.xyz
#define uGoboF F.LExt.w
#define uFocus F.Dof.x
#define uAperture F.Dof.y
#define uMaxCoc F.Dof.z
#define uDead F.Dof.w
#define uFlare F.Post.x
#define uFrameRot F.Post.y
#define uVolK F.Post.z
#define uVolH F.Post.w
#define uDustC F.Dust.xyz
#define uDustK F.Dust.w
#define uGrainW int(F.Grains.x)
#define uGrainCount uint(F.Grains.y)
#define uSmapPx F.Grains.z
#define uGrainR F.Grains2.x
#define uLite F.Grains2.y
#define uDt F.Sim0.x
#define uEnergy F.Sim0.y
#define uLevitate F.Sim0.z
#define uSurge F.Sim0.w
#define uTau F.Sim1.x
#define uCalm F.Sim1.y
#define uFigK F.Sim1.z
#define uPullK F.Sim1.w
#define uLod F.Sim2.x
#define uBaseHop F.Sim2.y
#define uPull F.Sim2.z
#define uRepose F.Sim2.w
#define uEven F.Wave2.w
#define uAval F.Sim3.x
#define uShockSpeed F.Sim3.y
#define uFrame uint(F.Sim3.z)
#define uRectCount int(F.Sim3.w)
#define uMouse F.Mouse
#define uMouseVel F.MouseVel.xy
#define uOpenK F.MouseVel.z
#define uPolish F.MouseVel.w
#define uAttract F.Attract
#define uMirrorOn F.Fig1.x
#define uStatMode F.Stat0.x
#define uStatT F.Stat0.y
#define uCollT F.Stat0.z
#define uBuildDur F.Stat0.w
#define uStatBase F.Stat1.xyz
#define uStatS F.Stat1.w
#define uStatYaw F.Stat2.x
#define uStatRows int(F.Stat2.y)
#define uStatKind int(F.Stat2.z)
#define uBackH F.Stat2.w
#define uYmin F.Stat3.x
#define uYmax F.Stat3.y
#define uAvoidK F.Stat3.z
#define uCausticK F.Stat3.w

float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * .1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
float hash13(vec3 p3) { p3 = fract(p3 * .1031); p3 += dot(p3, p3.zyx + 31.32); return fract((p3.x + p3.y) * p3.z); }
vec3 hash33(vec3 p3) { p3 = fract(p3 * vec3(.1031, .1030, .0973)); p3 += dot(p3, p3.yxz + 33.33); return fract((p3.xxy + p3.yxx) * p3.zyx); }
uint pcg(uint v) { uint s = v * 747796405u + 2891336453u; uint w = ((s >> ((s >> 28u) + 4u)) ^ s) * 277803737u; return (w >> 22u) ^ w; }
float rnd(inout uint s) { s = pcg(s); return float(s) * (1.0 / 4294967296.0); }
float vnoise(vec3 x)
{
	vec3 i = floor(x); vec3 f = fract(x); f = f * f * (3.0 - 2.0 * f);
	return mix(mix(mix(hash13(i), hash13(i + vec3(1, 0, 0)), f.x), mix(hash13(i + vec3(0, 1, 0)), hash13(i + vec3(1, 1, 0)), f.x), f.y),
	           mix(mix(hash13(i + vec3(0, 0, 1)), hash13(i + vec3(1, 0, 1)), f.x), mix(hash13(i + vec3(0, 1, 1)), hash13(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}
vec4 qmul(vec4 a, vec4 b) { return vec4(a.w * b.xyz + b.w * a.xyz + cross(a.xyz, b.xyz), a.w * b.w - dot(a.xyz, b.xyz)); }
vec3 qrot(vec4 q, vec3 v) { vec3 t = 2.0 * cross(q.xyz, v); return v + q.w * t + cross(q.xyz, t); }
vec4 qconj(vec4 q) { return vec4(-q.xyz, q.w); }
vec4 qaxis(vec3 axis, float angle) { return vec4(axis * sin(0.5 * angle), cos(0.5 * angle)); }
vec4 qrandom(vec3 u)
{
	float a = sqrt(1.0 - u.x), b = sqrt(u.x);
	return vec4(a * sin(6.2831853 * u.y), a * cos(6.2831853 * u.y), b * sin(6.2831853 * u.z), b * cos(6.2831853 * u.z));
}
vec3 camRay(vec2 uv) { vec2 n = vec2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0); return normalize(uCamFwd + n.x * uTan.x * uCamRight + n.y * uTan.y * uCamUp); }
float plateSD(vec2 p) { return length(p) - 0.97 - 0.02 * sin(5.0 * atan(p.y, p.x + 1e-7) + 0.7); }

float D_GGX(float NoH, float a) { float a2 = a * a; float d = NoH * NoH * (a2 - 1.0) + 1.0; return a2 / (PI * d * d); }
float V_Smith(float NoV, float NoL, float a) { return 0.5 / max(NoL * (NoV * (1.0 - a) + a) + NoV * (NoL * (1.0 - a) + a), 1e-4); }
vec3 F_Schlick(vec3 f0, float VoH) { return f0 + (1.0 - f0) * pow(1.0 - VoH, 5.0); }
float pool(vec2 xz) { vec2 d = xz - uPool; return mix(0.06, 1.0, exp(-dot(d, d) / 1.1)); }
vec3 lightSpace(vec3 P) { return vec3(dot(P, uLr) / uLExt.x, dot(P, uLu) / uLExt.y, -dot(P, uLightDir) / uLExt.z) * 0.5 + 0.5; }
float goboRaw(vec3 P)
{
	vec2 g = vec2(dot(P, uLr), dot(P, uLu));
	float w = vnoise(vec3(g * 2.2, uTime * 0.025)) + 0.5 * vnoise(vec3(g * 5.0 + 3.0, uTime * 0.03));
	float b = 0.5 + 0.5 * sin(g.x * uGoboF + w * 4.0 + uTime * 0.05);
	return pow(smoothstep(0.15, 0.95, b), 2.0) * (0.4 + 0.6 * vnoise(vec3(g * vec2(0.7, 3.0) + 7.0, uTime * 0.015)));
}
float goboS(vec3 P) { return uGoboK > 0.0 ? mix(1.0, mix(0.35, 1.3, goboRaw(P)), uGoboK) : 1.0; }
bool statOn(ivec2 c) { return uStatMode > 0.5 && c.y < uStatRows && c.x < 1024; }
vec3 statDir(vec3 n) { float c = cos(uStatYaw), s = sin(uStatYaw); return vec3(c * n.x + s * n.z, n.y, -s * n.x + c * n.z); }
vec3 statWorld(vec3 l) { return uStatBase + statDir(l) * uStatS; }

#define uPalette int(F.Grains.w + 0.5)
const vec3 GemCol[3] = vec3[](vec3(0.7, 0.02, 0.09), vec3(0.02, 0.42, 0.24), vec3(0.05, 0.15, 0.82));
int gemOf(float h, bool fine)
{
	int p = uPalette;
	float u = fract(h * 23.17);
	if (p >= 1 && p <= 3) return u < (fine ? 0.85 : 0.5) ? p : 0;
	return 0;
}
vec3 pileAlbedo()
{
	vec3 gold = vec3(0.46, 0.29, 0.10);
	int p = uPalette;
	return p >= 1 && p <= 3 ? mix(gold, GemCol[p - 1] * 0.55, 0.45) : gold;
}
int grainMaterial(float h, float h2, bool fine, out vec3 alb, out float metal, out float rough)
{
	float ty = fract(h * 19.7);
	if (ty < 0.7) { alb = mix(vec3(0.62, 0.38, 0.12), vec3(0.98, 0.76, 0.38), h2) * (0.75 + 0.35 * fract(h * 13.7)); metal = 0.75; rough = mix(0.2, 0.45, fract(h * 7.3)); }
	else if (ty < 0.88) { alb = vec3(0.34, 0.2, 0.08) * (0.8 + 0.4 * fract(h * 3.1)); metal = 0.6; rough = 0.4; }
	else if (ty < 0.98) { alb = vec3(1.0, 0.86, 0.6); metal = 0.7; rough = 0.25; }
	else { alb = vec3(0.86, 0.83, 0.78); metal = 0.0; rough = 0.1; }
	int gem = gemOf(h, fine);
	if (gem > 0) { alb = GemCol[gem - 1] * (0.75 + 0.5 * fract(h * 5.9)); metal = 0.0; rough = mix(0.06, 0.18, fract(h * 3.7)); }
	return gem;
}

float sgDot(float c, float s1, float s2)
{
	float dm = sqrt(max(s1 * s1 + s2 * s2 + 2.0 * s1 * s2 * c, 1e-2));
	return 6.2831853 * exp(dm - s1 - s2) / dm;
}
vec3 envQuery(vec3 q, float sq, float qamp, float lamp, float k)
{
	return (uLightCol * (0.012 * lamp) * sgDot(dot(uLightDir, q), 9.0, sq) + uFillCol * (0.16 * k) * sgDot(dot(uFillDir, q), 3.0, sq)) * qamp;
}
vec3 envHemi(float y, float k) { return mix(pileAlbedo() * 0.05, vec3(0.028, 0.024, 0.019), y) * k; }
vec3 envDiffuse(vec3 n, float lamp, float room)
{
	float k = uLightCol.r * (1.0 / 7.5) * room;
	return envQuery(n, 2.133, 1.17 / PI, lamp, k) + envHemi(0.5 + 0.5 * n.y, k);
}
vec3 envSpecular(vec3 R, float a, float lamp, float room)
{
	float k = uLightCol.r * (1.0 / 7.5) * room;
	float s = min(0.5 / max(a * a, 1e-5), 1e4);
	return envQuery(R, s, s * (1.0 / 6.2831853), lamp, k) + envHemi(smoothstep(-0.15 - a, 0.15 + a, R.y), k);
}
vec2 envBRDF(float rough, float NoV)
{
	vec4 r = rough * vec4(-1.0, -0.0275, -0.572, 0.022) + vec4(1.0, 0.0425, 1.04, -0.04);
	float a004 = min(r.x * r.x, exp2(-9.28 * NoV)) * r.x + r.y;
	return vec2(-1.04, 1.04) * a004 + r.zw;
}
float hgPhase(float mu, float g) { return (1.0 - g * g) / (4.0 * PI * pow(1.0 + g * g - 2.0 * g * mu, 1.5)); }
float dustPhase(float mu) { return 0.7 * hgPhase(mu, 0.65) + 0.2 * hgPhase(mu, -0.25) + 0.1 / (4.0 * PI); }
vec3 envEnergy(vec3 f0, vec2 ab) { return mix(vec3(1.0), 1.0 + f0 * (1.0 / max(ab.x + ab.y, 0.05) - 1.0), uPolish); }
vec3 sandShade(vec3 P, vec3 N, vec3 V, float sh, float ao)
{
	vec3 L = uLightDir, H = normalize(L + V);
	float NoL = max(dot(N, L), 0.0), NoV = max(dot(N, V), 1e-3), NoH = max(dot(N, H), 0.0), VoH = max(dot(V, H), 0.0);
	float pl = pool(P.xz);
	vec3 alb = pileAlbedo() * (0.8 + 0.4 * vnoise(vec3(P.xz * 300.0, 2.0)));
	float a = 0.6 * 0.6; vec3 f0 = mix(vec3(0.04), alb, 0.4);
	vec2 ab = envBRDF(0.6, NoV);
	vec3 ec = envEnergy(f0, ab);
	vec3 cs = (alb * 0.6 / PI + D_GGX(NoH, a) * V_Smith(NoV, NoL, a) * F_Schlick(f0, VoH) * ec) * uLightCol * pl * goboS(P) * NoL * sh;
	return cs + (alb * 0.6 * envDiffuse(N, sh * pl, 1.0) + envSpecular(reflect(-V, N), a, sh * pl, 1.0) * (f0 * ab.x + ab.y) * ec) * ao;
}

#ifdef TABLE_HEIGHT
layout(set = 0, binding = 1) uniform sampler2D HeightTex0;
layout(set = 0, binding = 2) uniform sampler2D HeightTex1;
layout(set = 0, binding = 3) uniform sampler2D HeightTex4;
float pile0(vec2 uv) { return uHMax * (1.0 - exp(-textureLod(HeightTex0, uv, 0.0).r * uNorm)); }
float pile1(vec2 uv) { return uHMax * (1.0 - exp(-textureLod(HeightTex1, uv, 0.0).r * uNorm)); }
float pile4(vec2 uv) { return uHMax * (1.0 - exp(-textureLod(HeightTex4, uv, 0.0).r * uNorm)); }
#endif

#ifdef TABLE_SHADOW
layout(set = 0, binding = 4) uniform sampler2D ShadowTex;
float gshadow(vec3 P, float bias)
{
	if (uShadowOn < 0.5) return 1.0;
	vec3 s = lightSpace(P);
	if (any(lessThan(s.xy, vec2(0.0))) || any(greaterThan(s.xy, vec2(1.0)))) return 1.0;
	vec2 tx = 1.0 / vec2(textureSize(ShadowTex, 0)); float zb = s.z - bias / (2.0 * uLExt.z), acc = 0.0;
	for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) acc += zb <= textureLod(ShadowTex, s.xy + vec2(x, y) * tx, 0.0).r ? 1.0 : 0.0;
	return acc / 9.0;
}
float gshadowWide(vec3 P, float bias)
{
	if (uShadowOn < 0.5) return 1.0;
	vec3 s = lightSpace(P);
	if (any(lessThan(s.xy, vec2(0.0))) || any(greaterThan(s.xy, vec2(1.0)))) return 1.0;
	vec2 tx = 1.5 / vec2(textureSize(ShadowTex, 0)); float zb = s.z - bias / (2.0 * uLExt.z), acc = 0.0, wsum = 0.0;
	for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++)
	{
		float w = (3.0 - abs(float(x))) * (3.0 - abs(float(y)));
		acc += w * (zb <= textureLod(ShadowTex, s.xy + vec2(x, y) * tx, 0.0).r ? 1.0 : 0.0); wsum += w;
	}
	return acc / wsum;
}
#endif

#ifdef TABLE_CAUSTIC
const int CausticRes = 256;
#ifdef TABLE_CAUSTIC_WRITE
layout(std430, set = 0, binding = 8) buffer CausticBuffer { uint Caustic[]; };
#else
layout(std430, set = 0, binding = 8) readonly buffer CausticBuffer { uint Caustic[]; };
#endif
ivec2 causticCell(vec2 xz) { return ivec2(floor((xz / (2.0 * uPH) + 0.5) * float(CausticRes))); }
vec3 causticTexel(ivec2 t)
{
	if (any(lessThan(t, ivec2(0))) || any(greaterThanEqual(t, ivec2(CausticRes)))) return vec3(0.0);
	uint k = uint(t.y * CausticRes + t.x) * 3u;
	return vec3(Caustic[k], Caustic[k + 1u], Caustic[k + 2u]) * (1.0 / 4096.0);
}
vec3 causticAt(vec2 xz)
{
	if (uPalette == 0) return vec3(0.0);
	vec2 g = (xz / (2.0 * uPH) + 0.5) * float(CausticRes) - 0.5;
	ivec2 b = ivec2(floor(g)); vec2 f = fract(g), f2 = f * f, f3 = f2 * f;
	vec4 wx = vec4(1.0 - 3.0 * f.x + 3.0 * f2.x - f3.x, 4.0 - 6.0 * f2.x + 3.0 * f3.x, 1.0 + 3.0 * f.x + 3.0 * f2.x - 3.0 * f3.x, f3.x) / 6.0;
	vec4 wy = vec4(1.0 - 3.0 * f.y + 3.0 * f2.y - f3.y, 4.0 - 6.0 * f2.y + 3.0 * f3.y, 1.0 + 3.0 * f.y + 3.0 * f2.y - 3.0 * f3.y, f3.y) / 6.0;
	vec3 s = vec3(0.0);
	for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) s += causticTexel(b + ivec2(x - 1, y - 1)) * wx[x] * wy[y];
	return s;
}
vec3 causticLight(vec2 xz)
{
	if (uCausticK <= 0.0) return vec3(0.0);
	vec3 s = causticAt(xz);
	return s * (uCausticK * (0.7 + 0.6 * vnoise(vec3(xz * 14.0, uTime * 0.08))));
}
#endif

#ifdef TABLE_STATUE
layout(std430, set = 0, binding = 5) readonly buffer TableStatueBuffer { vec4 StatData[]; };
const uint StatSlots = 1024u * 256u;
bool statBound(ivec2 c, out vec4 T)
{
	T = vec4(0.0, 0.0, 0.0, -1.0);
	if (!statOn(c)) return false;
	T = StatData[uint(c.y) * 1024u + uint(c.x)];
	if (T.w < 0.0) return false;
	float hs = hash12(vec2(c) + 0.37);
	if (uStatT < T.w * uBuildDur + hs * 0.6) return false;
	if (uStatMode > 1.5 && uCollT > (1.0 - T.w) * 1.6 + hs * 0.9) return false;
	return true;
}
vec4 statNormal(ivec2 c) { return StatData[StatSlots + uint(c.y) * 1024u + uint(c.x)]; }
#endif

#endif

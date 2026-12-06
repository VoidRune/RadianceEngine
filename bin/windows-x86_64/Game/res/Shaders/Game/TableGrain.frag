#version 450
#include "Table.glsl"

layout(location = 0) in vec4 inInfo;
layout(location = 1) in vec4 inMat;
layout(location = 2) in vec4 inSN;
layout(location = 3) in vec2 inQ;
layout(location = 4) flat in vec3 inEnvD;
layout(location = 5) flat in vec3 inRl;
layout(location = 6) flat in vec3 inUl;
layout(location = 7) flat in vec3 inFl;
layout(location = 0) out vec4 outColor;
layout(depth_greater) out float gl_FragDepth;

float hs(float k, float s) { return fract(sin(k * 12.9898 + s * 78.233) * 43758.5453); }

const int Facets = 10;
const vec3 FacetN[Facets] = vec3[](vec3(0.419, 0.904, -0.077), vec3(-0.469, 0.661, 0.586), vec3(-0.029, 0.606, -0.795), vec3(0.483, 0.459, 0.745), vec3(-0.987, -0.026, -0.159),
	vec3(0.746, 0.040, -0.665), vec3(-0.154, -0.374, 0.914), vec3(-0.554, -0.419, -0.720), vec3(0.665, -0.722, 0.190), vec3(-0.380, -0.923, 0.058));

void main()
{
	float h = inInfo.w, elong = inMat.z;
	vec3 sc = vec3(1.0 / elong, 1.0, 1.0);
	vec2 s = inQ * elong;
	vec3 o = (s.x * inRl + s.y * inUl - 3.0 * inFl) * sc, d = inFl * sc;
	const float Round = 0.88;
	float qa = dot(d, d), qb = dot(o, d), disc = qb * qb - qa * (dot(o, o) - Round * Round);
	if (disc < 0.0) discard;
	float tIn = (-qb - sqrt(disc)) / qa, tOut = (-qb + sqrt(disc)) / qa;
	int facet = Facets;
	for (int i = 0; i < Facets; i++)
	{
		float dn = dot(FacetN[i], d), dist = 0.55 + 0.3 * fract(h * (13.7 + 7.31 * float(i))) - dot(FacetN[i], o);
		if (dn < -1e-5) { float t = dist / dn; if (t > tIn) { tIn = t; facet = i; } }
		else if (dn > 1e-5) tOut = min(tOut, dist / dn);
		else if (dist < 0.0) discard;
	}
	if (tIn > tOut) discard;
	vec3 nu = normalize((facet < Facets ? FacetN[facet] : o + d * tIn) * sc);
	vec3 nl = vec3(dot(nu, inRl), dot(nu, inUl), -dot(nu, inFl));
	float k = float(facet);
	vec3 N = normalize(uCamRight * nl.x + uCamUp * nl.y - uCamFwd * nl.z);
	float NoL, NoV, NoH, VoH;
	float ty = fract(h * 19.7);
	vec3 alb; float metal, rough;
	if (ty < 0.7) { alb = mix(vec3(0.62, 0.38, 0.12), vec3(0.98, 0.76, 0.38), inMat.x) * (0.75 + 0.35 * fract(h * 13.7)); metal = 0.75; rough = mix(0.2, 0.45, fract(h * 7.3)); }
	else if (ty < 0.88) { alb = vec3(0.34, 0.2, 0.08) * (0.8 + 0.4 * fract(h * 3.1)); metal = 0.6; rough = 0.4; }
	else if (ty < 0.98) { alb = vec3(1.0, 0.86, 0.6); metal = 0.7; rough = 0.25; }
	else { alb = vec3(0.86, 0.83, 0.78); metal = 0.0; rough = 0.1; }
	int gem = gemOf(h, inMat.y < 0.08);
	if (gem > 0) { alb = GemCol[gem - 1] * (0.75 + 0.5 * fract(h * 5.9)); metal = 0.0; rough = mix(0.06, 0.18, fract(h * 3.7)); }
	float px = inInfo.y * uPxFocal / max(inInfo.x, 1e-3);
	float sAA = smoothstep(1.5, 7.0, px);
	rough = mix(max(rough, 0.42), rough, sAA);
	N = normalize(mix(normalize(uCamRight * nl.x * 0.3 + uCamUp * nl.y * 0.3 - uCamFwd * nl.z), N, sAA));
	if (inSN.w > 0.5) N = normalize(mix(N, inSN.xyz, 0.45));
	vec3 V = -uCamFwd, L = uLightDir;
	if (uCamPos.y < 0.0) { N.y = -N.y; V.y = -V.y; }
	vec3 H = normalize(L + V); VoH = max(dot(V, H), 0.0);
	NoL = max(dot(N, L), 0.0); NoV = max(dot(N, V), 1e-3); NoH = max(dot(N, H), 0.0);
	float a = rough * rough;
	vec3 f0 = gem > 0 ? vec3(0.08) : mix(vec3(0.04), alb, metal);
	vec2 ab = envBRDF(rough, NoV);
	vec3 ec = envEnergy(f0, ab);
	vec3 spec = min(D_GGX(NoH, a) * V_Smith(NoV, NoL, a), 6.0) * F_Schlick(f0, VoH) * ec;
	vec3 diff = alb * (1.0 - metal) / PI * (gem > 0 ? 0.35 : 1.0);
	float sh = inInfo.z;
	vec3 col = (diff + spec) * uLightCol * NoL * sh;
	float occ = inSN.w < 0.5 ? 1.0 - uPolish * inSN.w * (1.0 / 0.49) : 1.0;
	col += (diff * PI * inEnvD + envSpecular(reflect(-V, N), a, sh, 1.0) * (f0 * ab.x + ab.y) * ec) * occ;
	vec3 glowCol = vec3(1.0, 0.5, 0.15);
	if (gem > 0)
	{
		float back = pow(clamp(dot(-V, normalize(L + N * 0.35)), 0.0, 1.0), 3.0);
		float fire = mix(0.9, 0.25 + 2.2 * pow(hs(k * 3.1 + 1.0, h), 4.0), sAA);
		col += alb * alb * uLightCol * sh * (back * 1.6 + 0.1) * fire;
		glowCol = GemCol[gem - 1] * 1.4 + 0.08;
	}
	if (inSN.w < 0.5) col += inSN.xyz * uLightCol * (mix(alb, pileAlbedo(), 0.8) * 0.55 + 0.02);
	if (inSN.w > 0.5) col *= mix(0.22, 1.0, clamp(inSN.w - 1.0, 0.0, 1.0));
	if (inMat.w < 0.0) col = mix(col, mix(alb, vec3(1.0, 0.85, 0.6), 0.8) * uLightCol * sh * dustPhase(dot(-V, L)) * 4.0, -inMat.w);
	else col += glowCol * inMat.w * uGlow * (0.4 + 0.6 * nl.z);
	float zf = inInfo.x + (tIn - 3.0) * inInfo.y / elong;
	gl_FragDepth = max(clamp((zf - uNear) / (uFar - uNear), 0.0, 1.0), gl_FragCoord.z);
	outColor = vec4(col, zf);
}

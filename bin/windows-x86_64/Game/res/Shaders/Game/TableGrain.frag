#version 450
#include "Table.glsl"

layout(location = 0) in vec4 inInfo;
layout(location = 1) in vec4 inMat;
layout(location = 2) in vec4 inSN;
layout(location = 3) in vec2 inQ;
layout(location = 0) out vec4 outColor;

float hs(float k, float s) { return fract(sin(k * 12.9898 + s * 78.233) * 43758.5453); }

void main()
{
	float h = inInfo.w, elong = inMat.z;
	vec2 q = inQ;
	float th = h * 37.0; vec2 cs = vec2(cos(th), sin(th));
	vec2 l = vec2(cs.x * q.x - cs.y * q.y, cs.y * q.x + cs.x * q.y) * elong; l.x /= elong;
	float n = 5.0 + floor(fract(h * 7.13) * 3.0), stepA = 6.2831853 / n;
	float ang = atan(l.y, l.x) + 3.1415927; float k = floor(ang / stepA), fk = fract(ang / stepA);
	float r0 = 0.62 + 0.38 * hs(k, h), r1 = 0.62 + 0.38 * hs(mod(k + 1.0, n), h);
	vec2 V0 = r0 * vec2(cos(k * stepA - 3.1415927), sin(k * stepA - 3.1415927)), V1 = r1 * vec2(cos((k + 1.0) * stepA - 3.1415927), sin((k + 1.0) * stepA - 3.1415927));
	vec2 e = V1 - V0, w = l - V0;
	if (e.x * w.y - e.y * w.x < 0.0) discard;
	float edgeR = mix(r0, r1, fk) * 0.9;
	float rr = length(l) / edgeR;
	vec3 nl;
	if (rr < 0.42 + 0.2 * hs(7.0, h)) nl = normalize(vec3((hs(3.0, h) - 0.5) * 0.5, (hs(4.0, h) - 0.5) * 0.5, 1.0));
	else
	{
		float sub = fk < 0.5 ? 0.25 : 0.75; float fa = (k + sub) * stepA - 3.1415927;
		vec2 od = vec2(cos(fa), sin(fa)); od = vec2(cs.x * od.x + cs.y * od.y, -cs.y * od.x + cs.x * od.y);
		float tilt = 0.55 + 0.7 * hs(k * 2.0 + sub * 4.0, h);
		nl = normalize(vec3(od * tilt, 1.0));
	}
	vec3 N = normalize(uCamRight * nl.x + uCamUp * nl.y - uCamFwd * nl.z);
	vec3 V = -uCamFwd, L = uLightDir, H = normalize(L + V);
	float NoL, NoV, NoH, VoH = max(dot(V, H), 0.0);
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
	NoL = max(dot(N, L), 0.0); NoV = max(dot(N, V), 1e-3); NoH = max(dot(N, H), 0.0);
	float a = rough * rough;
	vec3 f0 = gem > 0 ? vec3(0.08) : mix(vec3(0.04), alb, metal);
	vec3 spec = min(D_GGX(NoH, a) * V_Smith(NoV, NoL, a), 6.0) * F_Schlick(f0, VoH);
	vec3 diff = alb * (1.0 - metal) / PI * (gem > 0 ? 0.35 : 1.0);
	float sh = inInfo.z;
	vec3 col = (diff + spec) * uLightCol * NoL * sh;
	col += (diff + alb * metal * 0.15) * uFillCol * max(dot(N, uFillDir), 0.0) * 0.5;
	col += alb * vec3(0.0105, 0.0102, 0.0108) * (0.5 + 0.5 * N.y);
	vec3 glowCol = vec3(1.0, 0.5, 0.15);
	if (gem > 0)
	{
		float back = pow(clamp(dot(-V, normalize(L + N * 0.35)), 0.0, 1.0), 3.0);
		float fire = mix(0.9, 0.25 + 2.2 * pow(hs(k * 3.1 + 1.0, h), 4.0), sAA);
		col += alb * alb * uLightCol * sh * (back * 1.6 + 0.1) * fire;
		glowCol = GemCol[gem - 1] * 1.4 + 0.08;
	}
	if (inSN.w < 0.5) col += inSN.xyz * uLightCol * (alb * 0.55 + 0.02);
	if (inSN.w > 0.5) col *= mix(0.22, 1.0, clamp(inSN.w - 1.0, 0.0, 1.0));
	col += glowCol * inMat.w * uGlow * (0.4 + 0.6 * nl.z);
	float zf = inInfo.x - inInfo.y * (1.0 - min(rr, 1.0)) * 0.7;
	gl_FragDepth = clamp((zf - uNear) / (uFar - uNear), 0.0, 1.0);
	outColor = vec4(col, zf);
}

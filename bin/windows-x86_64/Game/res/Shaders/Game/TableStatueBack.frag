#version 450
#define TABLE_SHADOW
#include "Table.glsl"
#include "TableSdf.glsl"

layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

void main()
{
	vec3 rd = camRay(inUv);
	vec3 lo = statLocal(uCamPos - uStatBase) / uStatS, ld = statLocal(rd);
	vec3 q;
	if (!statTrace(lo, ld, 0.004 / uStatS, 110, q)) discard;
	float t = length(q - lo);
	vec3 nl = normalize(statGrad(q, uStatKind) + vec3(0.0, 1e-6, 0.0));
	vec3 g = q * 130.0, gi = floor(g), gf = fract(g);
	float cell = 1.0;
	for (int z = -1; z <= 1; z++) for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++)
	{
		vec3 o = vec3(x, y, z), d = o + hash33(gi + o) - gf;
		cell = min(cell, dot(d, d));
	}
	float bump = sqrt(cell);
	float hf = (q.y - uYmin) / (uYmax - uYmin);
	float rim = smoothstep(0.0, 0.08, uBackH - hf - StatRevealBand * (0.65 * vnoise(q * 22.0) + 0.35 * vnoise(q * 61.0 + 4.1)));
	vec3 N = statDir(nl), P = uCamPos + rd * t * uStatS;
	vec3 V = -rd, L = uLightDir, H = normalize(L + V);
	float NoL = max(dot(N, L), 0.0), NoV = max(dot(N, V), 1e-3), NoH = max(dot(N, H), 0.0), VoH = max(dot(V, H), 0.0);
	float tone = hash13(gi);
	vec3 alb = mix(vec3(0.22, 0.13, 0.05), vec3(0.42, 0.27, 0.10), tone); float rough = 0.75, a = rough * rough; vec3 f0 = mix(vec3(0.04), alb, 0.5);
	float cavity = mix(0.18, 1.0, smoothstep(0.15, 0.75, 1.0 - bump)) * mix(0.35, 1.0, rim);
	float sh = gshadowWide(P + N * 0.007, 0.002);
	vec3 Lc = uLightCol * pool(P.xz) * goboS(P);
	vec3 col = (alb * 0.5 / PI + min(D_GGX(NoH, a) * V_Smith(NoV, NoL, a), 2.0) * F_Schlick(f0, VoH)) * Lc * NoL * sh;
	vec2 ab = envBRDF(rough, NoV);
	float lampVis = sh * pool(P.xz) * goboS(P);
	col += alb * 0.5 * envDiffuse(N, lampVis, 1.0) + envSpecular(reflect(rd, N), a, lampVis, 1.0) * (f0 * ab.x + ab.y);
	float zv = dot(P - uCamPos, uCamFwd);
	gl_FragDepth = clamp((zv - uNear) / (uFar - uNear), 0.0, 1.0);
	outColor = vec4(col * cavity * 0.45, zv);
}

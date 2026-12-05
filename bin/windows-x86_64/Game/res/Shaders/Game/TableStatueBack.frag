#version 450
#define TABLE_SHADOW
#include "Table.glsl"
#include "TableSdf.glsl"

layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

vec3 toLocal(vec3 v) { float c = cos(uStatYaw), s = sin(uStatYaw); return vec3(c * v.x - s * v.z, v.y, s * v.x + c * v.z); }

void main()
{
	vec3 rd = camRay(inUv);
	vec3 lo = toLocal(uCamPos - uStatBase) / uStatS, ld = toLocal(rd);
	vec3 oc = lo - vec3(0.0, 0.6, 0.0); float b = dot(oc, ld), cc = dot(oc, oc) - 0.8 * 0.8, h = b * b - cc;
	if (h < 0.0) discard;
	float t = max(-b - sqrt(h), 0.0), tMax = -b + sqrt(h), inset = 0.004 / uStatS;
	bool hit = false;
	for (int i = 0; i < 110; i++)
	{
		float d = statSDF(lo + ld * t, uStatKind) + inset;
		if (d < 0.0006) { hit = true; break; }
		t += d * 0.85; if (t > tMax) break;
	}
	if (!hit) discard;
	vec3 q = lo + ld * t;
	if ((q.y - uYmin) / (uYmax - uYmin) > uBackH) discard;
	vec3 nl = normalize(statGrad(q, uStatKind));
	vec3 N = statDir(nl), P = uCamPos + rd * t * uStatS;
	vec3 V = -rd, L = uLightDir, H = normalize(L + V);
	float NoL = max(dot(N, L), 0.0), NoV = max(dot(N, V), 1e-3), NoH = max(dot(N, H), 0.0), VoH = max(dot(V, H), 0.0);
	vec3 alb = vec3(0.30, 0.19, 0.07); float rough = 0.5, a = rough * rough; vec3 f0 = mix(vec3(0.04), alb, 0.6);
	float sh = gshadow(P, 0.006);
	vec3 Lc = uLightCol * pool(P.xz) * goboS(P);
	vec3 col = (alb * 0.4 / PI + min(D_GGX(NoH, a) * V_Smith(NoV, NoL, a), 4.0) * F_Schlick(f0, VoH)) * Lc * NoL * sh;
	col += alb * uFillCol * max(dot(N, uFillDir), 0.0) * 0.06 + alb * 0.004;
	float zv = dot(P - uCamPos, uCamFwd);
	gl_FragDepth = clamp((zv - uNear) / (uFar - uNear), 0.0, 1.0);
	outColor = vec4(col * 0.55, zv);
}

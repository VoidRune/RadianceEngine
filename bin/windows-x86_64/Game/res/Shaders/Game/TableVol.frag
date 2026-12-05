#version 450
#define TABLE_SHADOW
#include "Table.glsl"

layout(set = 0, binding = 7) uniform sampler2D Depth;
layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

float lit(vec3 P)
{
	if (uShadowOn < 0.5) return 1.0;
	vec3 s = lightSpace(P);
	if (any(lessThan(s.xy, vec2(0.0))) || any(greaterThan(s.xy, vec2(1.0)))) return 1.0;
	return s.z - 0.004 / (2.0 * uLExt.z) <= textureLod(ShadowTex, s.xy, 0.0).r ? 1.0 : 0.0;
}

void main()
{
	vec3 ro = uCamPos, rd = camRay(inUv);
	float z = textureLod(Depth, inUv, 0.0).a;
	float tEnd = min(z / max(dot(rd, uCamFwd), 1e-3), 5.0);
	if (rd.y < 0.0) tEnd = min(tEnd, -ro.y / rd.y);
	float t0 = ro.y > uVolH ? (rd.y < 0.0 ? (uVolH - ro.y) / rd.y : 1e9) : 0.0;
	if (t0 >= tEnd) { outColor = vec4(0.0, 0.0, 0.0, 1.0); return; }
	const int N = 48; float dt = (tEnd - t0) / float(N);
	float jit = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
	vec3 drift = vec3(uTime * 0.012, -uTime * 0.03, uTime * 0.02);
	float shaft = 0.0, depth = 0.0;
	for (int i = 0; i < N; i++)
	{
		vec3 P = ro + rd * (t0 + (float(i) + jit) * dt);
		float n = vnoise(P * 2.5 + drift) * 0.65 + vnoise(P * 6.0 - drift * 1.7) * 0.35;
		float dens = (0.6 * exp(-P.y / 0.3) + 0.18) * (0.3 + 0.7 * n) * smoothstep(uVolH, uVolH * 0.7, P.y);
		float T = exp(-depth * 0.35);
		shaft += dens * lit(P) * mix(0.03, 1.0, goboRaw(P)) * pool(P.xz) * T * dt;
		depth += dens * dt;
	}
	float mu = dot(rd, uLightDir), g = 0.62;
	float hg = (1.0 - g * g) / (4.0 * PI * pow(1.0 + g * g - 2.0 * g * mu, 1.5));
	float phase = (0.15 / (4.0 * PI) + 0.85 * hg) * 0.8;
	vec3 col = uLightCol * vec3(1.0, 0.78, 0.5) * shaft * phase * uVolK;
	col += (uFillCol * 0.004 + uLightCol * vec3(0.0016, 0.0011, 0.0007)) * (1.0 - exp(-depth * 0.5)) * uVolK;
	outColor = vec4(col, exp(-depth * 0.06 * uVolK));
}

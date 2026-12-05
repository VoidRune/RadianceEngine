#version 450
#include "Table.glsl"

layout(set = 0, binding = 7) uniform sampler2D Depth;
layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

void main()
{
	vec3 ro = uCamPos, rd = camRay(inUv);
	float z = textureLod(Depth, inUv, 0.0).a;
	float tEnd = z / max(dot(rd, uCamFwd), 1e-3);
	if (rd.y < 0.0) tEnd = min(tEnd, -ro.y / rd.y);
	float t0 = ro.y > uVolH ? (rd.y < 0.0 ? (uVolH - ro.y) / rd.y : 1e9) : 0.0;
	if (t0 >= tEnd) { outColor = vec4(0.0); return; }
	const int N = 32; float dt = (tEnd - t0) / float(N);
	float jit = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
	float acc = 0.0;
	for (int i = 0; i < N; i++)
	{
		vec3 P = ro + rd * (t0 + (float(i) + jit) * dt);
		float dens = exp(-P.y / (0.32 * uVolH)) * (0.55 + 0.45 * vnoise(P * 2.5 + vec3(0.0, -uTime * 0.03, uTime * 0.02)));
		acc += dens * goboRaw(P) * pool(P.xz) * dt;
	}
	float mu = dot(rd, uLightDir), g = 0.6;
	float phase = (1.0 - g * g) / pow(1.0 + g * g - 2.0 * g * mu, 1.5) * 0.08 + 0.02;
	outColor = vec4(uLightCol * vec3(1.0, 0.8, 0.55) * acc * phase * uVolK, 1.0);
}

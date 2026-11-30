#version 450
#include "Fracture.glsl"

layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

float Stars(vec2 p, float cell, float density, float time)
{
	vec2 id = floor(p / cell);
	float h = FractureHash(id + 7.3);
	if (h > density)
		return 0.0;
	vec2 at = (id + 0.5 + (vec2(FractureHash(id + 1.7), FractureHash(id - 4.1)) - 0.5) * 0.7) * cell;
	float d = length(p - at) / cell;
	float twinkle = 0.6 + 0.4 * sin(time * (1.0 + 2.0 * h) + h * 40.0);
	return exp(-d * d * 260.0) * twinkle * (0.4 + 0.6 * FractureHash(id + 9.9));
}

void main()
{
	float time = pc.Params.x;
	vec2 p = FractureSpace(inUv);
	float r = length(p);
	float angle = atan(p.y, p.x);
	vec2 swirl = vec2(cos(angle + 0.25 / (r + 0.35) + time * 0.05), sin(angle + 0.25 / (r + 0.35) + time * 0.05)) * r;
	float nebula = FractureFbm(swirl * 2.2 + vec2(time * 0.03, 0.0));
	float veil = FractureFbm(swirl * 5.0 - nebula * 1.6 + vec2(0.0, time * 0.04));
	vec3 color = vec3(0.01, 0.004, 0.024);
	color += mix(vec3(0.12, 0.02, 0.22), vec3(0.05, 0.08, 0.3), veil) * pow(nebula, 2.4) * 1.4;
	color += vec3(0.16, 0.06, 0.3) * exp(-r * 1.6) * 0.5;
	color += vec3(0.85, 0.8, 1.0) * Stars(p + time * 0.004, 0.035, 0.3, time);
	color += vec3(0.7, 0.75, 1.0) * Stars(p * 1.7 - time * 0.002, 0.03, 0.22, time * 1.3) * 0.6;
	outColor = vec4(color, 1.0);
}

#version 450
#include "Fracture.glsl"

layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

void main()
{
	float time = pc.Params.x;
	float flash = pc.Effects.x;
	float implode = pc.Effects.y;
	vec2 p = FractureSpace(inUv);
	float r = length(p);
	vec3 color = mix(vec3(0.75, 0.62, 1.0), vec3(1.0, 0.97, 1.0), exp(-r * 2.5)) * flash * (0.3 + 1.7 * exp(-r * 2.2));
	float core = pc.Effects.z;
	if (core > 0.0)
	{
		float angle = atan(p.y, p.x) / 6.2831853;
		float rays = pow(FractureNoise(vec2(angle * 46.0, time * 0.35)), 5.0) * exp(-r * 2.2);
		color += mix(vec3(0.62, 0.42, 1.0), vec3(1.0, 0.96, 1.0), exp(-r * 18.0)) * (exp(-r * 7.0) * 1.1 + rays * 0.55) * core;
	}
	if (implode > 0.0)
	{
		float angle = atan(p.y, p.x) / 6.2831853;
		float streaks = pow(FractureNoise(vec2(angle * 70.0, r * 2.0 + time * 7.0)), 7.0) * smoothstep(1.4, 0.08, r);
		float core = exp(-r * mix(4.0, 18.0, implode));
		color += mix(vec3(0.7, 0.5, 1.0), vec3(1.0, 0.9, 0.7), core) * (core * 1.6 + streaks * 0.9) * implode;
	}
	outColor = vec4(color, 1.0);
}

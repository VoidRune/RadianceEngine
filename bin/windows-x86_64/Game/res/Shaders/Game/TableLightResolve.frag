#version 450
#include "Table.glsl"

layout(set = 0, binding = 1) uniform sampler2D Current;
layout(set = 0, binding = 2) uniform sampler2D Previous;
layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

void main()
{
	vec3 current = textureLod(Current, inUv, 0.0).rgb;
	vec3 previous = textureLod(Previous, inUv, 0.0).rgb;
	float blend = 1.0 - exp(-uDt / 0.15);
	outColor = vec4(mix(previous, current, blend), 2.0);
}

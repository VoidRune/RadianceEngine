#version 450
#include "Table.glsl"

layout(set = 0, binding = 1) uniform sampler2D Scene;
layout(set = 0, binding = 2) uniform sampler2D Bloom;
layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

vec3 aces(vec3 x) { return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }

void main()
{
	vec3 c = texture(Scene, inUv).rgb + texture(Bloom, inUv).rgb * 0.06;
	vec2 q = inUv - 0.5; c *= 1.0 - dot(q, q) * 0.9;
	c *= mix(0.42, 1.0, smoothstep(0.03, 0.42, inUv.x));
	c = aces(c);
	c = pow(c, vec3(1.0 / 2.2));
	c += (hash12(gl_FragCoord.xy + fract(uTime) * 100.0) - 0.5) / 128.0;
	outColor = vec4(c, 1.0);
}

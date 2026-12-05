#version 450
#include "Table.glsl"

layout(set = 0, binding = 1) uniform sampler2D Sharp;
layout(set = 0, binding = 2) uniform sampler2D Blur;
layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

void main()
{
	vec4 s = texture(Sharp, inUv);
	float d = s.a - uFocus; float c = abs(clamp(uAperture * max(abs(d) - uDead * uFocus, 0.0) / max(s.a, 1e-3) * (d < 0.0 ? 0.7 : 1.0), 0.0, uMaxCoc));
	vec2 bt = 1.0 / vec2(textureSize(Blur, 0));
	vec4 b = 0.25 * (texture(Blur, inUv + bt * vec2(-0.75, -0.75)) + texture(Blur, inUv + bt * vec2(0.75, -0.75)) + texture(Blur, inUv + bt * vec2(-0.75, 0.75)) + texture(Blur, inUv + bt * vec2(0.75, 0.75)));
	float k = smoothstep(0.4, 4.5, max(c, abs(b.a) * 0.6));
	vec3 col = mix(s.rgb, b.rgb, k);
	col = mix(col, vec3(1.0, 0.72, 0.38) * 1.1, uFlare);
	outColor = vec4(col, 1.0);
}

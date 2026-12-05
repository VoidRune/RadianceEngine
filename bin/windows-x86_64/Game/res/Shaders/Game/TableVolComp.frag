#version 450

layout(set = 0, binding = 1) uniform sampler2D Source;
layout(set = 0, binding = 2) uniform sampler2D Volume;
layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

void main()
{
	vec2 t = 1.0 / vec2(textureSize(Volume, 0)); vec4 v = vec4(0.0); float w = 0.0;
	for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) { float k = (x == 0 ? 2.0 : 1.0) * (y == 0 ? 2.0 : 1.0); v += texture(Volume, inUv + vec2(x, y) * t * 0.75) * k; w += k; }
	v /= w;
	outColor = vec4(texture(Source, inUv).rgb * v.a + v.rgb, 1.0);
}

#version 450

layout(set = 0, binding = 7) uniform sampler2D Depth;
layout(location = 0) in vec3 inColor;
layout(location = 1) in float inZ;
layout(location = 2) in vec2 inQ;
layout(location = 0) out vec4 outColor;

void main()
{
	float r2 = dot(inQ, inQ); if (r2 > 1.0) discard;
	if (texelFetch(Depth, ivec2(gl_FragCoord.xy), 0).a < inZ - 0.01) discard;
	outColor = vec4(inColor * exp(-r2 * 3.5) * 1.6, 0.0);
}

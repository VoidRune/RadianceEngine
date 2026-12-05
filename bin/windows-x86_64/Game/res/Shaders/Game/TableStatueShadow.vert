#version 450
#include "Table.glsl"

layout(location = 0) out vec2 outS;

const vec2 Corners[6] = vec2[](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, 1.0));

void main()
{
	float c = cos(uStatYaw), s = sin(uStatYaw);
	vec3 centre = uStatBase + vec3(0.0, 0.6, 0.0) * uStatS;
	vec2 extent = vec2(0.8 * uStatS) / (2.0 * uLExt.xy) * 1.05;
	vec2 at = lightSpace(centre).xy + Corners[gl_VertexIndex] * extent;
	gl_Position = vec4(at * 2.0 - 1.0, 0.0, 1.0);
	outS = at;
}

#version 450
#include "Table.glsl"

layout(std430, set = 0, binding = 7) readonly buffer DrawBuffer { vec4 Draw[]; };

layout(location = 0) out vec4 outInfo;
layout(location = 1) out vec4 outMat;
layout(location = 2) out vec4 outSN;
layout(location = 3) out vec2 outQ;

const vec2 Corners[6] = vec2[](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, 1.0));

void main()
{
	uint id = uint(gl_InstanceIndex);
	vec4 D0 = Draw[3u * id];
	if (D0.w <= 0.0) { gl_Position = vec4(2.0, 2.0, 2.0, 1.0); outInfo = vec4(0.0); outMat = vec4(0.0); outSN = vec4(0.0); outQ = vec2(0.0); return; }
	vec4 D1 = Draw[3u * id + 1u];
	float h = fract(float(id) * 0.6180339887), h2 = fract(float(id) * 0.7548776662 + 0.3);
	float r = D0.w, elong = 1.0 + 0.7 * fract(h * 11.3);
	vec3 v = D0.xyz - uCamPos; float z = dot(v, uCamFwd);
	float size = clamp(2.0 * r * elong * uPxFocal / z, 1.0, 128.0);
	vec2 corner = Corners[gl_VertexIndex];
	vec2 res = vec2(uPxFocal * 2.0 * uTan.y * uAspect, uPxFocal * 2.0 * uTan.y);
	vec2 ndc = vec2(dot(v, uCamRight) / (z * uTan.x), -dot(v, uCamUp) / (z * uTan.y));
	gl_Position = vec4(ndc + vec2(corner.x, -corner.y) * size / res, clamp((z - uNear) / (uFar - uNear), 0.0, 1.0), 1.0);
	outInfo = vec4(z, r * elong, D1.x, h);
	outMat = vec4(h2, D1.z, elong, D1.y);
	outSN = Draw[3u * id + 2u];
	outQ = corner;
}

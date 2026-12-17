#version 450
#include "Table.glsl"

layout(std430, set = 0, binding = 7) readonly buffer DrawBuffer { vec4 Draw[]; };
layout(std430, set = 0, binding = 9) readonly buffer OrientBuffer { vec4 Orient[]; };
layout(std430, set = 0, binding = 10) readonly buffer VisibleBuffer { uint Visible[]; };

layout(location = 0) out vec2 outQ;
layout(location = 1) flat out vec3 outBase;
layout(location = 2) flat out vec4 outSpec;
layout(location = 3) flat out vec4 outAxis;
layout(location = 4) flat out vec4 outDepth;

const vec2 Corners[6] = vec2[](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, 1.0));

void main()
{
	uint id = Visible[uint(gl_InstanceIndex)];
	vec4 D0 = Draw[3u * id];
	if (D0.w <= 0.0) { gl_Position = vec4(2.0, 2.0, 2.0, 1.0); outQ = vec2(0.0); outBase = vec3(0.0); outSpec = vec4(0.0); outAxis = vec4(0.0); outDepth = vec4(0.0); return; }
	uvec4 L = floatBitsToUint(Draw[3u * id + 2u]);
	vec2 c0 = unpackHalf2x16(L.x), c1 = unpackHalf2x16(L.y), c2 = unpackHalf2x16(L.z), c3 = unpackHalf2x16(L.w);
	float h = fract(float(id) * 0.6180339887);
	float r = D0.w, elong = 1.0 + 0.35 * fract(h * 11.3);
	vec3 v = D0.xyz - uCamPos; float z = dot(v, uCamFwd);
	float px = 2.0 * r * elong * uPxFocal / z;
	float size = clamp(px, 1.0, 128.0);
	vec2 corner = Corners[gl_VertexIndex];
	vec2 res = vec2(uPxFocal * 2.0 * uTan.y * uAspect, uPxFocal * 2.0 * uTan.y);
	vec2 ndc = vec2(dot(v, uCamRight) / (z * uTan.x), -dot(v, uCamUp) / (z * uTan.y));
	gl_Position = vec4(ndc + vec2(corner.x, -corner.y) * size / res, clamp((z - r * elong * 0.88 - uNear) / (uFar - uNear), 0.0, 1.0), 1.0);
	vec3 axis = qrot(Orient[id], vec3(1.0, 0.0, 0.0));
	vec2 ax = vec2(dot(axis, uCamRight), dot(axis, uCamUp));
	float al = length(ax);
	outQ = corner;
	outBase = vec3(c0, c1.x);
	outSpec = vec4(c1.y, c2, c3.x);
	outAxis = vec4(al > 1e-4 ? ax / al : vec2(1.0, 0.0), 1.0 + (elong - 1.0) * al, smoothstep(3.0, 14.0, px));
	outDepth = vec4(z, r * elong * 0.88, c3.y, 6.2831853 * fract(h * 5.77));
}

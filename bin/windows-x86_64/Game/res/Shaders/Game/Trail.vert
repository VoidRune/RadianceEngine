#version 450
#include "Trail.glsl"

layout(std430, set = 0, binding = 0) readonly buffer PointBuffer { TrailPoint Points[]; };
layout(std430, set = 0, binding = 1) readonly buffer StyleBuffer { TrailStyle Styles[]; };

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec4 outColor;
layout(location = 2) out vec2 outAge;
layout(location = 3) flat out uint outTrail;

const vec2 Corners[6] = vec2[](vec2(0.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0), vec2(0.0, -1.0), vec2(1.0, 1.0), vec2(0.0, 1.0));

void main()
{
	TrailPoint a = Points[gl_InstanceIndex];
	if (a.Extra.w > 0.5)
	{
		gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
		return;
	}
	vec2 corner = Corners[gl_VertexIndex];
	TrailPoint p = corner.x > 0.5 ? Points[gl_InstanceIndex + 1] : a;
	vec3 position = p.PositionWidth.xyz;
	float radius = p.PositionWidth.w;
	bool level = uint(Styles[uint(p.Extra.z + 0.5)].Look.x + 0.5) == TrailPlasma;
	float ripple = level ? 0.0 : Styles[uint(p.Extra.z + 0.5)].Pattern.w;
	vec3 side;
	float facing = 1.0;
	if (level)
	{
		vec2 along = p.Tangent.xz;
		along = dot(along, along) > 1e-8 ? normalize(along) : vec2(1.0, 0.0);
		side = vec3(-along.y, 0.0, along.x);
	}
	else if (ripple > 0.0)
	{
		vec2 along = p.Tangent.xz;
		along = dot(along, along) > 1e-8 ? normalize(along) : vec2(1.0, 0.0);
		side = vec3(-along.y, 0.0, along.x);
		float phase = p.Extra.x * 1.7 + pc.Eye.w * 3.2 + Styles[uint(p.Extra.z + 0.5)].Pattern.z * 0.37;
		position += side * (ripple * sin(phase) * (0.3 + 0.7 * p.Extra.y));
		radius *= 1.0 + 0.22 * sin(phase * 1.9 + 1.3);
	}
	else
	{
		vec3 view = normalize(pc.Eye.xyz - position);
		side = cross(p.Tangent.xyz, view);
		facing = length(side);
		side = facing > 1e-4 ? side / facing : pc.Right.xyz;
	}
	float w = (pc.ViewProjection * vec4(position, 1.0)).w;
	float pixel = max(w, 1e-3) / pc.Camera.z;
	float drawn = max(radius, 1.25 * pixel);
	vec4 color = p.Color;
	color.a *= (radius / drawn) * smoothstep(0.04, 0.25, facing);
	outUv = vec2(p.Extra.x, corner.y);
	outColor = color;
	outAge = vec2(p.Extra.y, p.Tangent.w);
	outTrail = uint(p.Extra.z + 0.5);
	gl_Position = pc.ViewProjection * vec4(position + side * (corner.y * drawn), 1.0);
}

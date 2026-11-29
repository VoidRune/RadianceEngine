#version 450
#include "Ashling.glsl"

layout(std430, set = 0, binding = 0) readonly buffer AshlingBuffer { AshlingData Ashlings[]; };

layout(location = 0) out vec3 outWorld;
layout(location = 1) out vec3 outNormal;
layout(location = 2) out vec3 outLocal;
layout(location = 3) out vec2 outCoords;
layout(location = 4) flat out vec4 outInfo;
layout(location = 5) flat out vec4 outMore;

const ivec2 Corners[6] = ivec2[](ivec2(0, 0), ivec2(1, 0), ivec2(1, 1), ivec2(0, 0), ivec2(1, 1), ivec2(0, 1));

vec3 BodyLocal(float a, float v, float t, float seed, float bend, float sweep)
{
	float theta = AshlingTau * a;
	vec2 around = vec2(cos(theta), sin(theta));
	float r;
	float y;
	float s = 0.0;
	if (v < 0.5)
	{
		float phi = AshlingPi * (1.0 - v);
		r = AshlingRadius * sin(phi);
		y = AshlingCore + AshlingLower * cos(phi);
	}
	else
	{
		s = (v - 0.5) * 2.0;
		r = AshlingRadius * pow(cos(s * AshlingPi * 0.5), 1.7);
		y = AshlingCore + s * (AshlingTip - AshlingCore) * (1.0 + 0.07 * sin(t * 3.1 + seed));
	}
	vec3 p = vec3(around.x * r, y, around.y * r);
	float n = AshlingNoise3(p * vec3(7.0, 4.0, 7.0) + vec3(seed, seed * 0.37 - t * 3.4, seed * 1.7));
	p.xz *= 1.0 + (0.1 + 0.5 * s * s) * (n - 0.5) * 2.0;
	float lick = s * s;
	p.x += (bend + 0.05 * sin(t * 2.3 + seed)) * lick;
	p.z -= sweep * lick;
	return p;
}

vec3 ToWorld(vec3 p, AshlingData d)
{
	float squash = max(d.Pose.y, 0.2);
	p.y *= squash;
	p.xz *= inversesqrt(squash);
	float c = cos(d.Pose.z);
	float s = sin(d.Pose.z);
	p = vec3(p.x, p.y * c - p.z * s, p.y * s + p.z * c);
	vec3 forward = vec3(cos(d.Pose.x), 0.0, sin(d.Pose.x));
	vec3 side = vec3(-forward.z, 0.0, forward.x);
	return d.Base.xyz + (side * p.x + vec3(0.0, p.y, 0.0) + forward * p.z) * d.Base.w;
}

vec3 ShellLocal(float a, float v, float t, float seed, float bend, float sweep)
{
	float theta = AshlingTau * a;
	vec2 around = vec2(cos(theta), sin(theta));
	float r;
	float y;
	float s = 0.0;
	if (v < 0.4)
	{
		float phi = AshlingPi * (1.0 - v / 0.8);
		r = AshlingRadius * 1.12 * sin(phi);
		y = AshlingCore + AshlingLower * 1.04 * cos(phi);
	}
	else
	{
		s = (v - 0.4) / 0.6;
		r = AshlingRadius * 1.16 * pow(cos(s * AshlingPi * 0.5), 0.75);
		y = AshlingCore + s * (AshlingTip * 1.32 - AshlingCore);
	}
	vec3 p = vec3(around.x * r, y, around.y * r);
	float crest = smoothstep(0.2, 1.0, s);
	float tongue = 0.65 * AshlingNoise3(vec3(around * 1.3, t * 1.8) + vec3(seed * 0.7, seed * 1.3, seed)) + 0.35 * AshlingNoise3(vec3(around * 2.9, t * 2.9) + vec3(seed, 5.3, seed * 0.4));
	p.y += crest * 0.5 * (tongue - 0.42);
	p.xz *= 1.0 + crest * (0.22 * tongue - 0.12);
	float coarse = AshlingNoise3(vec3(around * 1.7, y * 3.0 - t * 3.4) + vec3(seed, seed * 0.3, seed * 1.9));
	float fine = AshlingNoise3(vec3(around * 3.6, y * 6.5 - t * 5.0) + vec3(seed * 1.7, 3.1, seed));
	float flare = 0.06 + 0.75 * s * s;
	p.xz *= 1.0 + flare * ((coarse - 0.5) * 1.6 + (fine - 0.5) * 0.7);
	p.y += 0.22 * s * (coarse - 0.35);
	float lick = pow(s, 1.5);
	p.x += 1.3 * (bend + 0.18 * (AshlingNoise3(vec3(seed, t * 1.3, 0.5)) - 0.5)) * lick;
	p.z -= 1.3 * (sweep + 0.14 * (AshlingNoise3(vec3(seed + 9.0, t * 1.1, 2.5)) - 0.5)) * lick;
	return p;
}

void main()
{
	AshlingData d = Ashlings[gl_InstanceIndex];
	uint index = uint(gl_VertexIndex);
	float t = pc.Eye.w;
	float seed = d.Look.w;
	float bend = d.Extra.y;
	float sweep = d.Pose.w;
	outInfo = vec4(index < AshlingBodyEnd ? 0.0 : 1.0, d.Look.x, d.Look.y, d.Look.z);
	outMore = vec4(seed, d.Extra.x, 0.0, 0.0);
	vec3 local;
	vec3 world;
	vec3 normal;
	if (index < AshlingBodyEnd)
	{
		uint quad = index / 6u;
		ivec2 corner = Corners[index % 6u];
		float a = float(quad % AshlingSegments + uint(corner.x)) / float(AshlingSegments);
		float v = clamp(float(quad / AshlingSegments + uint(corner.y)) / float(AshlingRings), 0.0005, 0.9995);
		local = BodyLocal(a, v, t, seed, bend, sweep);
		world = ToWorld(local, d);
		vec3 along = ToWorld(BodyLocal(a + 0.01, v, t, seed, bend, sweep), d) - world;
		vec3 up = ToWorld(BodyLocal(a, min(v + 0.01, 1.0), t, seed, bend, sweep), d) - world;
		normal = cross(up, along);
		vec3 center = ToWorld(vec3(0.0, local.y, 0.0), d);
		if (dot(normal, world - center) < 0.0)
			normal = -normal;
		outCoords = vec2(a, v < 0.5 ? 0.0 : (v - 0.5) * 2.0);
	}
	else
	{
		uint quad = (index - AshlingBodyEnd) / 6u;
		ivec2 corner = Corners[(index - AshlingBodyEnd) % 6u];
		float a = float(quad % AshlingShellSegments + uint(corner.x)) / float(AshlingShellSegments);
		float v = clamp(float(quad / AshlingShellSegments + uint(corner.y)) / float(AshlingShellRings), 0.0005, 0.9995);
		local = ShellLocal(a, v, t, seed, bend, sweep);
		world = ToWorld(local, d);
		vec3 along = ToWorld(ShellLocal(a + 0.01, v, t, seed, bend, sweep), d) - world;
		vec3 up = ToWorld(ShellLocal(a, min(v + 0.01, 1.0), t, seed, bend, sweep), d) - world;
		normal = cross(up, along);
		vec3 center = ToWorld(vec3(0.0, local.y, 0.0), d);
		if (dot(normal, world - center) < 0.0)
			normal = -normal;
		outCoords = vec2(a, v < 0.4 ? 0.0 : (v - 0.4) / 0.6);
	}
	outLocal = local;
	outWorld = world;
	outNormal = normal;
	gl_Position = pc.ViewProjection * vec4(world, 1.0);
}

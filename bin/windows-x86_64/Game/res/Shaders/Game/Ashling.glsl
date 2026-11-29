struct AshlingData
{
	vec4 Base;
	vec4 Pose;
	vec4 Look;
	vec4 Extra;
};

layout(push_constant) uniform AshlingConstants
{
	mat4 ViewProjection;
	vec4 Eye;
	vec4 Camera;
	vec4 Screen;
} pc;

const uint AshlingSegments = 32u;
const uint AshlingRings = 24u;
const uint AshlingBodyEnd = AshlingSegments * AshlingRings * 6u;
const uint AshlingShellSegments = 32u;
const uint AshlingShellRings = 18u;
const uint AshlingShellEnd = AshlingBodyEnd + AshlingShellSegments * AshlingShellRings * 6u;

const float AshlingCore = 0.25;
const float AshlingRadius = 0.25;
const float AshlingLower = 0.24;
const float AshlingTip = 0.82;

const float AshlingPi = 3.14159265;
const float AshlingTau = 6.28318531;

float AshlingHash3(vec3 p)
{
	p = fract(p * 0.1031);
	p += dot(p, p.zyx + 31.32);
	return fract((p.x + p.y) * p.z);
}

float AshlingNoise3(vec3 p)
{
	vec3 i = floor(p);
	vec3 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	float a = mix(AshlingHash3(i), AshlingHash3(i + vec3(1.0, 0.0, 0.0)), f.x);
	float b = mix(AshlingHash3(i + vec3(0.0, 1.0, 0.0)), AshlingHash3(i + vec3(1.0, 1.0, 0.0)), f.x);
	float c = mix(AshlingHash3(i + vec3(0.0, 0.0, 1.0)), AshlingHash3(i + vec3(1.0, 0.0, 1.0)), f.x);
	float d = mix(AshlingHash3(i + vec3(0.0, 1.0, 1.0)), AshlingHash3(i + vec3(1.0, 1.0, 1.0)), f.x);
	return mix(mix(a, b, f.y), mix(c, d, f.y), f.z);
}

float AshlingLinearDepth(float z)
{
	float near = pc.Camera.x;
	float far = pc.Camera.y;
	return near * far / (far - z * (far - near));
}

#version 450

struct ModelInstance
{
	vec4 Row0;
	vec4 Row1;
	vec4 Row2;
	vec4 Tint;
	vec4 Shading;
	uvec4 Info;
	vec4 Accent;
	vec4 Flash;
	vec4 Dissolve;
	vec4 Burn;
};

struct ModelVertex
{
	vec4 PositionU;
	vec4 NormalV;
	uvec4 Skin;
};

layout(std430, set = 0, binding = 0) readonly buffer Instances { ModelInstance instances[]; };
layout(std430, set = 0, binding = 1) readonly buffer Vertices { ModelVertex vertices[]; };
layout(std430, set = 0, binding = 2) readonly buffer Palette { mat4 joints[]; };

layout(push_constant) uniform PushConstants
{
	mat4 ViewProjection;
	vec4 Focus;
} pc;

layout(location = 0) out vec3 outNormal;
layout(location = 1) out vec2 outUv;
layout(location = 2) flat out uvec3 outMaterial;
layout(location = 3) out vec4 outTint;
layout(location = 4) out vec3 outShading;
layout(location = 5) flat out vec2 outCut;
layout(location = 6) flat out uint outMirrored;
layout(location = 7) out vec4 outTangent;
layout(location = 8) out vec4 outColor;
layout(location = 9) out vec3 outWorld;
layout(location = 10) flat out vec4 outAccent;
layout(location = 11) flat out uint outFlash;
layout(location = 15) flat out vec3 outCenter;
layout(location = 16) out float outPulse;
#ifdef DISSOLVE
layout(location = 12) out vec3 outLocal;
layout(location = 13) flat out vec4 outDissolve;
layout(location = 14) flat out vec4 outBurn;
#endif

const uint NoPalette = 0xFFFFFFFFu;
const uint MetalFlag = 16777216u;
const float MetalFresh = -0.4;
const float MetalHot = -0.12;
const float MetalCooled = -0.3;
const float MetalRise = 0.4;
const float MetalCoolSpan = 1.5;
const float MetalLead = 0.4;
const float MetalHidden = -0.5;
const float FloodHidden = -0.1;
const float FloodLead = 0.3;
const float HiltLead = 0.3;
const float ForgeHiltLine = 6.2;
const vec2 ForgeCenter = vec2(24.0, 24.0);
const uint HeartbeatFlag = 536870912u;
const float HeartDepth = 3.9;
const float HeartNearFalloff = 0.16;
const float HeartWaveSpeed = 6.5;
const float HeartWaveWidth = 1.3;
const float HeartWaveFade = 0.35;
const float HeartBase = 0.45;
const float HeartNear = 1.1;
const float HeartWave = 1.6;
const float HeartFlash = 1.6;
const uint ShadeFlag = 2147483648u;

float HeartbeatGain(vec3 local, vec4 beat)
{
	float distance = beat.w > 0.0 ? beat.w : length(local + vec3(0.0, HeartDepth, 0.0));
	float near = exp(-distance * HeartNearFalloff);
	float x = (distance - beat.x * HeartWaveSpeed) / HeartWaveWidth;
	float wave = beat.x >= 0.0 ? exp(-x * x) * exp(-beat.x * HeartWaveFade) : 0.0;
	return HeartBase + HeartNear * near + HeartWave * wave * (1.0 + beat.y) + HeartFlash * beat.z * near;
}

float MetalLift(float meters, vec4 pour, vec4 shape, vec3 world)
{
	if (shape.z > 2.5)
		return 0.0;
	bool sheet = shape.z < 0.5;
	float hidden = sheet ? FloodHidden : MetalHidden;
	if (shape.z > 1.5)
		return abs(world.x - ForgeCenter.x) + abs(world.z - ForgeCenter.y) >= shape.w - FloodLead ? MetalHot : hidden;
	float age = pour.w - (pour.x + meters * shape.x);
	if (age < -MetalLead || meters > abs(pour.y) || (pour.y < 0.0 && world.z - ForgeCenter.y < ForgeHiltLine - HiltLead))
		return hidden;
	age = max(age, 0.0);
	if (sheet)
		return 0.0;
	float level = mix(MetalFresh, MetalHot, smoothstep(0.0, MetalRise, age));
	return mix(level, MetalCooled, smoothstep(shape.y - MetalCoolSpan, shape.y, age));
}

vec4 UnpackTangent(uint packed)
{
	int bits = int(packed);
	vec3 t = vec3(bitfieldExtract(bits, 0, 10), bitfieldExtract(bits, 10, 10), bitfieldExtract(bits, 20, 10)) / 511.0;
	return vec4(t, (packed & 0x40000000u) != 0u ? -1.0 : 1.0);
}

void main()
{
	ModelInstance instance = instances[gl_InstanceIndex];
	if (pc.Focus.y > 0.5 && instance.Shading.x >= 0.9)
	{
		gl_Position = vec4(0.0, 0.0, -1.0, 1.0);
		return;
	}
	ModelVertex vertex = vertices[gl_VertexIndex];
	vec3 position = vertex.PositionU.xyz;
	vec3 normal = vertex.NormalV.xyz;
	vec4 tangent = UnpackTangent(vertex.Skin.z);
	if (instance.Info.x != NoPalette)
	{
		uint indices = vertex.Skin.x;
		vec4 weights = unpackUnorm4x8(vertex.Skin.y);
		uint base = instance.Info.x;
		mat4 skin = joints[base + (indices & 0xFFu)] * weights.x
			+ joints[base + ((indices >> 8) & 0xFFu)] * weights.y
			+ joints[base + ((indices >> 16) & 0xFFu)] * weights.z
			+ joints[base + (indices >> 24)] * weights.w;
		position = (skin * vec4(position, 1.0)).xyz;
		normal = mat3(skin) * normal;
		tangent.xyz = mat3(skin) * tangent.xyz;
	}

	vec4 local = vec4(position, 1.0);
	vec3 world = vec3(dot(instance.Row0, local), dot(instance.Row1, local), dot(instance.Row2, local));
	if ((instance.Info.w & MetalFlag) != 0u)
		world.y += MetalLift(vertex.PositionU.w, instance.Accent, instance.Tint, world);
	bool mirrored = determinant(mat3(instance.Row0.xyz, instance.Row1.xyz, instance.Row2.xyz)) < 0.0;
	outNormal = vec3(dot(instance.Row0.xyz, normal), dot(instance.Row1.xyz, normal), dot(instance.Row2.xyz, normal));
	outTangent = vec4(dot(instance.Row0.xyz, tangent.xyz), dot(instance.Row1.xyz, tangent.xyz), dot(instance.Row2.xyz, tangent.xyz), mirrored ? -tangent.w : tangent.w);
	outUv = vec2(vertex.PositionU.w, vertex.NormalV.w);
	outMaterial = instance.Info.yzw;
	if (instance.Info.x != NoPalette)
		outMaterial.z |= 262144u;
	outTint = instance.Tint;
	outShading = vec3(instance.Shading.x, world.y - instance.Shading.y, world.y);
	outCut = instance.Shading.zw;
	outMirrored = mirrored ? 1u : 0u;
	outColor = unpackUnorm4x8(vertex.Skin.w);
	outWorld = world;
	outAccent = instance.Accent;
	outCenter = vec3(instance.Row0.w, instance.Row1.w, instance.Row2.w);
	outPulse = (instance.Info.w & HeartbeatFlag) != 0u ? HeartbeatGain(world - outCenter, instance.Accent) : 1.0;
	outFlash = instance.Flash.a > 0.0 || (instance.Info.w & ShadeFlag) != 0u ? packUnorm4x8(instance.Flash) : 0u;
#ifdef DISSOLVE
	outLocal = vertex.PositionU.xyz * length(vec3(instance.Row0.y, instance.Row1.y, instance.Row2.y));
	outDissolve = instance.Dissolve;
	outBurn = instance.Burn;
#endif
	gl_Position = pc.ViewProjection * vec4(world, 1.0);
}

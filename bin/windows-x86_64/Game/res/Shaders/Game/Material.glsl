#extension GL_EXT_nonuniform_qualifier : require

struct Material
{
	uint Albedo;
	uint Surface;
	uint Normal;
	uint Flags;
	vec4 Color;
	vec4 Params;
	vec4 Extra;
};

#ifndef MATERIAL_BINDING
#define MATERIAL_BINDING 3
#endif
layout(std430, set = 0, binding = MATERIAL_BINDING) readonly buffer Materials { Material materials[]; };
layout(set = 1, binding = 0) uniform sampler2D Textures[];

const uint MaterialAlphaTest = 1u;
const uint MaterialPbr = 2u;
const uint MeshLayered = 4u;
const uint MeshWet = 8u;
const uint MeshVertexTint = 16u;
const uint MeshLavaGlow = 32u;
const uint MaterialSingleSided = 64u;
const uint MeshWater = 128u;
const uint MeshGround = 256u;
const uint MeshSplat = 512u;
const uint MeshVeins = 1024u;
const uint MeshAccentTrim = 2048u;
const uint MeshAccentDye = 4096u;
const uint MeshCrystal = 8192u;
const uint MeshIce = 16384u;
const uint MeshCliff = 32768u;
const uint MeshTwoTone = 65536u;
const uint MeshBright = 131072u;
const uint MeshSkinned = 262144u;
const uint MeshRock = 1048576u;
const uint MeshSeam = 2097152u;
const uint MeshFlow = 4194304u;
const uint MeshObsidian = 8388608u;
const uint MeshMetal = 16777216u;
const uint MeshHeated = 33554432u;
const uint MeshPolished = 67108864u;
const uint MeshHero = 134217728u;
const uint MeshDeep = 268435456u;
const uint MeshHeartbeat = 536870912u;
const uint MeshWorn = 1073741824u;
const uint MaterialTranslucent = 256u;
const uint MaterialIce = 512u;

vec4 SampleAlbedo(Material m, vec2 uv)
{
	return texture(Textures[nonuniformEXT(m.Albedo)], uv * m.Params.z);
}

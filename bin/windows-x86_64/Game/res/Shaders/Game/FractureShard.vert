#version 450

struct ShardVertex
{
	vec4 Clip;
	vec4 Source;
	vec4 Shard;
};

layout(std430, set = 0, binding = 0) readonly buffer Vertices { ShardVertex vertices[]; };

layout(location = 0) out vec2 outUv;
layout(location = 1) out float outRim;
layout(location = 2) flat out vec4 outShard;
layout(location = 3) out vec3 outBary;

void main()
{
	ShardVertex vertex = vertices[gl_VertexIndex];
	outUv = vertex.Source.xy;
	outRim = vertex.Source.z;
	outShard = vertex.Shard;
	int corner = int(vertex.Source.w + 0.5);
	outBary = corner == 0 ? vec3(1.0, 0.0, 0.0) : corner == 1 ? vec3(0.0, 1.0, 0.0) : vec3(0.0, 0.0, 1.0);
	gl_Position = vertex.Clip;
}

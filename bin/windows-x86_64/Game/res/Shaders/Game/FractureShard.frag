#version 450
#include "Fracture.glsl"

layout(set = 0, binding = 1) uniform sampler2D Source;

layout(location = 0) in vec2 inUv;
layout(location = 1) in float inRim;
layout(location = 2) flat in vec4 inShard;
layout(location = 3) in vec3 inBary;
layout(location = 0) out vec4 outColor;

vec3 Sample(vec2 uv)
{
	vec2 split = (uv - pc.Center.xy) * pc.Params.z * 0.03;
	if (pc.Params.z <= 0.0)
		return texture(Source, uv).rgb;
	return vec3(texture(Source, uv + split).r, texture(Source, uv).g, texture(Source, uv - split).b);
}

vec3 Negative(vec3 color, float weight)
{
	vec3 negative = 1.0 - color;
	negative = pow(negative * negative * (3.0 - 2.0 * negative), vec3(1.6));
	float luma = dot(negative, vec3(0.2126, 0.7152, 0.0722));
	negative = mix(negative, vec3(luma), 0.25) * vec3(0.86, 0.78, 1.12);
	return mix(color, negative, weight);
}

void main()
{
	float time = pc.Params.x;
	float lift = clamp(pc.Params.w, 0.0, 1.0);
	float kind = inShard.w;
	if (kind > 0.5 && kind < 1.5)
	{
		float depth = clamp(inRim, 0.0, 1.0);
		float heading = inShard.x * 6.2831853;
		vec2 outward = vec2(cos(heading), sin(heading));
		vec2 inward = -outward * (0.014 + 0.055 * depth);
		vec3 refracted = vec3(texture(Source, inUv + inward).r, texture(Source, inUv + inward * 1.18).g, texture(Source, inUv + inward * 1.36).b);
		vec2 mirror = outward * (0.02 + 0.09 * (1.0 - depth));
		vec3 reflected = 0.5 * (texture(Source, inUv + mirror).rgb + texture(Source, inUv + mirror * 1.35 + vec2(-outward.y, outward.x) * 0.006).rgb);
		float fresnel = mix(0.28, 0.72, pow(1.0 - inShard.z, 2.0));
		vec3 glass = mix(refracted * vec3(0.84, 0.95, 1.06), reflected * vec3(1.05, 0.98, 0.92), fresnel);
		float bevel = exp(-depth / 0.07) + exp(-(1.0 - depth) / 0.07);
		glass *= 0.72 + 0.28 * bevel;
		glass *= 0.75 + 0.5 * inShard.z;
		float glint = smoothstep(0.82, 0.97, FractureNoise(vec2(dot(inUv, vec2(70.0, 45.0)) - time * 2.2, inShard.y * 30.0)));
		glass += vec3(0.9, 0.94, 1.0) * (bevel * 0.1 + glint * 0.1);
		outColor = vec4(glass, 1.0);
		return;
	}

	vec3 color = Negative(Sample(inUv), pc.Params.y * inShard.x);
	float light = 0.82 + 0.36 * inShard.z;
	color *= mix(1.0, light, lift);
	vec2 across = vec2(cos(inShard.y * 6.2831), sin(inShard.y * 6.2831));
	float sheen = exp(-pow((dot(FractureSpace(inUv), across) - (fract(inShard.y * 7.3) - 0.5) * 0.8) / 0.09, 2.0));
	color += vec3(0.8, 0.72, 1.0) * sheen * 0.1 * lift;

	uint mask = uint(inRim + 0.5);
	float edgePx = 1e4;
	for (int i = 0; i < 3; i++)
		if ((mask & (1u << uint(i))) != 0u)
			edgePx = min(edgePx, inBary[i] / max(fwidth(inBary[i]), 1e-5));
	vec2 grain = FractureSpace(inUv);
	float tilt = inShard.y * 6.2831;
	vec2 along = vec2(grain.x * cos(tilt) - grain.y * sin(tilt), grain.x * sin(tilt) + grain.y * cos(tilt));
	float hairline = 1.0 - abs(FractureNoise(along * vec2(2.5, 18.0) + vec2(0.0, FractureNoise(along * 40.0) * 0.35) + inShard.y * 31.0) * 2.0 - 1.0);
	color += vec3(0.85, 0.8, 1.0) * smoothstep(0.965, 0.995, hairline) * step(0.7, fract(inShard.y * 13.7)) * 0.22 * lift;
	float glow = exp(-edgePx / 0.8) * 0.2;
	if (kind > 1.5)
		glow = exp(-edgePx / 0.8) * 0.35 + 0.05;
	color += vec3(0.9, 0.93, 1.0) * glow * lift;

	float residue = pc.Center.w;
	if (residue > 0.0)
	{
		float keep = smoothstep(1.0 - residue, 1.05 - residue, FractureNoise(FractureSpace(inUv) * 26.0 + inShard.y * 13.0));
		color += vec3(0.85, 0.72, 1.0) * exp(-edgePx / 0.6) * 0.35 * residue * keep * (1.0 - lift);
	}
	outColor = vec4(color, 1.0);
}

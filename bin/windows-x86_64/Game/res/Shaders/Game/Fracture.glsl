layout(push_constant) uniform Constants
{
	vec4 Params;
	vec4 Center;
	vec4 Effects;
} pc;

float FractureHash(vec2 p)
{
	vec3 q = fract(vec3(p.xyx) * 0.1031);
	q += dot(q, q.yzx + 33.33);
	return fract((q.x + q.y) * q.z);
}

float FractureNoise(vec2 p)
{
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(FractureHash(i), FractureHash(i + vec2(1.0, 0.0)), f.x), mix(FractureHash(i + vec2(0.0, 1.0)), FractureHash(i + vec2(1.0, 1.0)), f.x), f.y);
}

float FractureFbm(vec2 p)
{
	float value = 0.5 * FractureNoise(p);
	value += 0.25 * FractureNoise(p * 2.03 + vec2(5.2, 1.3));
	value += 0.125 * FractureNoise(p * 4.01 + vec2(1.7, 9.2));
	return value / 0.875;
}

vec2 FractureSpace(vec2 uv)
{
	return (uv - pc.Center.xy) * vec2(pc.Center.z, 1.0);
}

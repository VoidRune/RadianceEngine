#version 450

layout(set = 0, binding = 0) uniform sampler2D Logo;

layout(push_constant) uniform Constants
{
	vec4 Screen;
	vec4 Placement;
	vec4 Reveal;
} pc;

layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

const vec2 LogoSize = vec2(1600.0, 1000.0);
const vec2 Hole = vec2(800.0, 372.0);
const float HoleRadius = 112.0;
const vec2 Spark = vec2(800.0, 230.0);
const float WordTop = 570.0;

float Hash(vec2 p)
{
	vec3 q = fract(vec3(p.xyx) * 0.1031);
	q += dot(q, q.yzx + 33.33);
	return fract((q.x + q.y) * q.z);
}

vec4 Soft(vec2 uv, float lod)
{
	const vec2 taps[6] = vec2[](vec2(1.0, 0.0), vec2(0.5, 0.866), vec2(-0.5, 0.866), vec2(-1.0, 0.0), vec2(-0.5, -0.866), vec2(0.5, -0.866));
	vec2 texel = exp2(lod) / vec2(textureSize(Logo, 0));
	vec4 sum = textureLod(Logo, uv, lod) * 2.0;
	for (int i = 0; i < 6; i++)
		sum += textureLod(Logo, uv + taps[i] * texel, lod);
	return sum * 0.125;
}

float Glow(vec2 p, float radius)
{
	return exp(-dot(p, p) / (2.0 * radius * radius));
}

float Stars(vec2 unit, float scale, float time)
{
	vec2 toHole = unit - Hole;
	float r = max(length(toHole), 1.0);
	float einstein = HoleRadius * 1.3;
	vec2 source = Hole + toHole * (1.0 - einstein * einstein / (r * r));
	const float cell = 38.0;
	vec2 base = floor(source / cell);
	float light = 0.0;
	for (int y = -1; y <= 1; y++)
	{
		for (int x = -1; x <= 1; x++)
		{
			vec2 id = base + vec2(x, y);
			float h = Hash(id);
			if (h > 0.15)
				continue;
			vec2 at = (id + 0.15 + 0.7 * vec2(Hash(id + 3.7), Hash(id + 11.3))) * cell;
			float d = length(source - at) * scale;
			float size = 0.5 + 0.55 * Hash(id + 9.1);
			float twinkle = 0.7 + 0.3 * sin(time * (0.7 + 1.8 * Hash(id + 5.3)) + 40.0 * h);
			light += exp(-d * d / (2.0 * size * size)) * (0.2 + 0.8 * Hash(id + 1.9)) * twinkle;
		}
	}
	return light * smoothstep(HoleRadius * 1.02, HoleRadius * 1.3, r);
}

void main()
{
	vec2 pixel = gl_FragCoord.xy;
	float scale = pc.Placement.z;
	vec2 unit = (pixel - pc.Placement.xy) / scale + LogoSize * 0.5;
	vec2 uv = unit / LogoSize;
	float time = pc.Screen.z;

	vec3 sky = vec3(0.034, 0.020, 0.078) * Glow(unit - Hole, 420.0);
	sky += vec3(0.006, 0.030, 0.040) * Glow(unit - vec2(320.0, 650.0), 360.0);
	sky += vec3(0.040, 0.012, 0.058) * Glow(unit - vec2(1300.0, 280.0), 360.0);
	sky += vec3(0.80, 0.86, 1.0) * Stars(unit, scale, time) * 0.45;
	sky *= pc.Screen.w;

	float word = smoothstep(WordTop - 40.0, WordTop + 40.0, unit.y);
	float reveal = mix(pc.Reveal.x, pc.Reveal.y, word);
	vec4 logo = vec4(0.0);
	vec4 halo = vec4(0.0);
	if (all(greaterThanEqual(uv, vec2(0.0))) && all(lessThanEqual(uv, vec2(1.0))))
	{
		float blur = 1.0 - reveal;
		logo = Soft(uv, blur * blur * 6.0) * smoothstep(0.0, 0.55, reveal);
		halo = Soft(uv, 4.6) * reveal;
	}
	float breathe = 0.85 + 0.15 * sin(time * 1.3);
	vec3 bloom = halo.rgb * 0.36 * breathe * (1.0 - 0.55 * word);

	float slant = unit.x + (unit.y - 700.0) * 0.45;
	float band = exp(-pow((slant - pc.Reveal.w) / 46.0, 2.0));
	vec3 shine = vec3(1.0, 0.96, 1.0) * band * logo.a * word * 0.7;

	vec2 d = unit - Spark;
	float streak = exp(-abs(d.x) * scale / 1.4) * exp(-abs(d.y) / 190.0);
	float horizon = exp(-abs(d.y) * scale / 1.2) * exp(-abs(d.x) / 120.0) * 0.5;
	float core = Glow(d, 15.0) * 1.3 + exp(-length(d) / 70.0) * 0.22;
	vec3 flare = vec3(0.84, 0.94, 1.0) * (streak + horizon + core) * pc.Reveal.z;

	vec3 color = sky * (1.0 - logo.a) + logo.rgb + bloom + shine + flare;
	color *= pc.Placement.w;
	color += (Hash(pixel + fract(time) * 61.0) - 0.5) / 255.0;
	outColor = vec4(max(color, vec3(0.0)), 1.0);
}

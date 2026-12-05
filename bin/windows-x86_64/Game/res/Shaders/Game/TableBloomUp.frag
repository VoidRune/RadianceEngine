#version 450

layout(set = 0, binding = 1) uniform sampler2D Level;
layout(set = 0, binding = 2) uniform sampler2D Lower;
layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

void main()
{
	vec2 t = 1.0 / vec2(textureSize(Lower, 0));
	vec3 s = texture(Lower, inUv).rgb * 4.0;
	s += (texture(Lower, inUv + vec2(t.x, 0.0)).rgb + texture(Lower, inUv - vec2(t.x, 0.0)).rgb + texture(Lower, inUv + vec2(0.0, t.y)).rgb + texture(Lower, inUv - vec2(0.0, t.y)).rgb) * 2.0;
	s += texture(Lower, inUv + t).rgb + texture(Lower, inUv - t).rgb + texture(Lower, inUv + vec2(t.x, -t.y)).rgb + texture(Lower, inUv + vec2(-t.x, t.y)).rgb;
	outColor = vec4(texture(Level, inUv).rgb + s / 16.0, 1.0);
}

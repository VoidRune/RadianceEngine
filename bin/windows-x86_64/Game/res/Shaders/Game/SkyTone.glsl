vec3 SunTone(float heat)
{
	vec3 tone = mix(vec3(0.3, 0.05, 0.0), vec3(1.0, 0.44, 0.07), smoothstep(0.0, 0.5, heat));
	return mix(tone, vec3(1.5, 1.15, 0.7), smoothstep(0.5, 1.25, heat)) * heat;
}

vec3 MoonTone(float heat)
{
	vec3 tone = mix(vec3(0.05, 0.03, 0.34), vec3(0.34, 0.3, 1.1), smoothstep(0.0, 0.5, heat));
	return mix(tone, vec3(1.15, 1.08, 1.5), smoothstep(0.5, 1.25, heat)) * heat;
}

vec3 SkyTone(float sun, float heat)
{
	return mix(MoonTone(heat), SunTone(heat), sun);
}

vec3 HoldTone(vec3 light, float knee)
{
	return light * (knee / (knee + max(light.r, max(light.g, light.b))));
}

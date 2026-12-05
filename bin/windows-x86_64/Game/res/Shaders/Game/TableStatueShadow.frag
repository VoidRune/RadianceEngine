#version 450
#include "Table.glsl"
#include "TableSdf.glsl"

layout(location = 0) in vec2 inS;

void main()
{
	vec3 centre = uStatBase + vec3(0.0, 0.6, 0.0) * uStatS;
	vec2 ab = (inS * 2.0 - 1.0) * uLExt.xy;
	vec3 O = uLr * ab.x + uLu * ab.y + uLightDir * (dot(centre, uLightDir) + uStatS);
	vec3 lo = statLocal(O - uStatBase) / uStatS, ld = statLocal(-uLightDir);
	vec3 q;
	if (!statTrace(lo, ld, 0.005 / uStatS, 90, q)) discard;
	vec3 P = O - uLightDir * length(q - lo) * uStatS;
	gl_FragDepth = clamp(lightSpace(P).z, 0.0, 1.0);
}

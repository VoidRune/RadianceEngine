#version 450

layout(location = 0) in vec2 inQ;

void main()
{
	if (dot(inQ, inQ) > 1.0) discard;
}

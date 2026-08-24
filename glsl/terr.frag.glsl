#version 410 core

uniform vec2 heightrange;

in float height;
in vec2 texcoord;

out vec4 color;

void main()
{
	// normalize height to range 0-1 and use it as color
	float h = (height - heightrange.x) / (heightrange.y - heightrange.x);
	color = vec4(vec3(h), 1.0);
}

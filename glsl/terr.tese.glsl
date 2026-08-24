#version 410 core
layout(quads, fractional_odd_spacing, cw) in;

uniform sampler2D heightmap;
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform float scale;

in vec2 texcoord_tes[];

out float height;
out vec2 texcoord;

void main()
{
	float u = gl_TessCoord.x;
	float v = gl_TessCoord.y;

	vec2 t00 = texcoord_tes[0];
	vec2 t01 = texcoord_tes[1];
	vec2 t10 = texcoord_tes[2];
	vec2 t11 = texcoord_tes[3];

	vec2 t0 = (t01 - t00) * u + t00;
	vec2 t1 = (t11 - t10) * u + t10;
	texcoord = (t1 - t0) * v + t0;

	height = texture(heightmap, texcoord).r * scale;

	vec4 p00 = gl_in[0].gl_Position;
	vec4 p01 = gl_in[1].gl_Position;
	vec4 p10 = gl_in[2].gl_Position;
	vec4 p11 = gl_in[3].gl_Position;

	vec4 uvec = p01 - p00;
	vec4 vvec = p10 - p00;
	vec4 normal = normalize(vec4(cross(vvec.xyz, uvec.xyz), 0.0));

	vec4 p0 = (p01 - p00) * u + p00;
	vec4 p1 = (p11 - p10) * u + p10;
	vec4 p = (p1 - p0) * v + p0 + normal * height;

	gl_Position = projection * view * model * p;
}

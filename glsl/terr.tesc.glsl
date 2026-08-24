#version 410 core

layout(vertices=4) out;

const int MIN_TESS_LEVEL = 2;
const float MIN_DISTANCE = 10;
const float MAX_DISTANCE = 40;

uniform mat4 model;
uniform mat4 view;
uniform int MAX_TESS_LEVEL; // probably 64 on decent hardware

in vec2 texcoord[];
out vec2 texcoord_tes[];

float dst(float z)
{
	float depth = sqrt(abs(z));
	return clamp((depth - MIN_DISTANCE) / (MAX_DISTANCE - MIN_DISTANCE), 0.0, 1.0);
}

void main()
{
	gl_out[gl_InvocationID].gl_Position = gl_in[gl_InvocationID].gl_Position;
	texcoord_tes[gl_InvocationID] = texcoord[gl_InvocationID];

	if(gl_InvocationID == 0) {
		vec4 eyeSpacePos00 = view * model * gl_in[0].gl_Position;
		vec4 eyeSpacePos01 = view * model * gl_in[1].gl_Position;
		vec4 eyeSpacePos10 = view * model * gl_in[2].gl_Position;
		vec4 eyeSpacePos11 = view * model * gl_in[3].gl_Position;

		// "distance" from camera scaled between 0 and 1
		float distance00 = dst(eyeSpacePos00.z);
		float distance01 = dst(eyeSpacePos01.z);
		float distance10 = dst(eyeSpacePos10.z);
		float distance11 = dst(eyeSpacePos11.z);

		float tessLevel0 = mix(MAX_TESS_LEVEL, MIN_TESS_LEVEL, min(distance10, distance00));
		float tessLevel1 = mix(MAX_TESS_LEVEL, MIN_TESS_LEVEL, min(distance00, distance01));
		float tessLevel2 = mix(MAX_TESS_LEVEL, MIN_TESS_LEVEL, min(distance01, distance11));
		float tessLevel3 = mix(MAX_TESS_LEVEL, MIN_TESS_LEVEL, min(distance11, distance10));

		gl_TessLevelOuter[0] = tessLevel0;
		gl_TessLevelOuter[1] = tessLevel1;
		gl_TessLevelOuter[2] = tessLevel2;
		gl_TessLevelOuter[3] = tessLevel3;

		gl_TessLevelInner[0] = max(tessLevel1, tessLevel3);
		gl_TessLevelInner[1] = max(tessLevel0, tessLevel2);
	}
}

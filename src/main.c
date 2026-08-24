#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <GLFW/glfw3.h>

#include <time.h>

#include "types.h"
#include "terr.h"
#include "mtx.h"

const char* filename = "642e0b65-ff58-44f6-a2d2-39fd3c981e80.TERR";

static volatile int screen_width = 1920;
static volatile int screen_height = 1080;

static float last_x = 0.0f;
static float last_y = 0.0f;

static bool use_wireframe = false;

static Mtx44 view;
static Mtx44 view_inv_xyrot; /* for billboards */
static Mtx44 view_inv_yrot;  /* for billboards */
static Mtx44 projection;

static float max_depth = 1000.0f;

static float heading = 0.0f;
static float heading_y = 0.0f;
static float pos_x = 0.0f;
static float pos_y = 0.0f;
static float pos_z = 0.0f;
static float xrot = 0.0f;
static float yrot = 0.0f;

static bool key_forward = false;
static bool key_backward = false;
static bool key_speed = false;
static bool mouse_l = false;

static unsigned long long last_time;

#ifdef NDEBUG
#define	GL_ERROR()
#else
#define	GL_ERROR()	check_error(__FILE__, __LINE__)

void check_error(const char* filename, unsigned int line)
{
	GLenum error = glGetError();
	switch(error) {
		case GL_NO_ERROR:
			break;
		case GL_INVALID_ENUM:
			printf("%s:%u: Error: GL_INVALID_ENUM\n", filename, line);
			break;
		case GL_INVALID_VALUE:
			printf("%s:%u: Error: GL_INVALID_VALUE\n", filename, line);
			break;
		case GL_INVALID_OPERATION:
			printf("%s:%u: Error: GL_INVALID_OPERATION\n", filename, line);
			break;
		case GL_INVALID_FRAMEBUFFER_OPERATION:
			printf("%s:%u: Error: GL_INVALID_FRAMEBUFFER_OPERATION\n", filename, line);
			break;
		case GL_OUT_OF_MEMORY:
			printf("%s:%u: Error: GL_OUT_OF_MEMORY\n", filename, line);
			exit(1);
			break;
		case GL_STACK_UNDERFLOW:
			printf("%s:%u: Error: GL_STACK_UNDERFLOW\n", filename, line);
			break;
		case GL_STACK_OVERFLOW:
			printf("%s:%u: Error: GL_STACK_OVERFLOW\n", filename, line);
			break;
		default:
			printf("%s:%u: Unknown error 0x%X\n", filename, line, error);
			break;
	}
}
#endif

static unsigned long long get_time(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (unsigned long long) t.tv_sec * 1000000uLL + t.tv_nsec / 1000uLL;
}

static float sin_deg(float deg) {
	return sin(deg * M_PI / 180.0f);
}

static float cos_deg(float deg) {
	return cos(deg * M_PI / 180.0f);
}

static void move_forward(float distance)
{
	pos_x -= distance * (float)sin_deg(heading) * cos_deg(heading_y) * 0.05f;
	pos_y -= distance * (float)sin_deg(heading_y) * 0.05f;
	pos_z -= distance * (float)cos_deg(heading) * cos_deg(heading_y) * 0.05f;
}

static void move_backward(float distance)
{
	pos_x += distance * (float)sin_deg(heading) * cos_deg(heading_y) * 0.05f;
	pos_y += distance * (float)sin_deg(heading_y) * 0.05f;
	pos_z += distance * (float)cos_deg(heading) * cos_deg(heading_y) * 0.05f;
}

static void error_handler(int error, const char* description)
{
	printf("Error 0x%X: %s\n", error, description);
}

static void resize_handler(GLFWwindow* window, int width, int height)
{
	(void) window;

	screen_width = width;
	screen_height = height;
	glViewport(0, 0, width, height);

	float aspect = width / (float) height;
	MTX44Perspective(&projection, 80.0f, aspect, 0.5f, max_depth);
}

static void key_handler(GLFWwindow* window, int key, int scancode, int action, int modifiers)
{
	(void) scancode;
	(void) modifiers;

	if(action == GLFW_PRESS) {
		switch(key) {
			case GLFW_KEY_ESCAPE:
				glfwSetWindowShouldClose(window, true);
				break;
			case GLFW_KEY_ENTER:
				use_wireframe = !use_wireframe;
				break;
			case GLFW_KEY_SPACE:
				key_speed = true;
				break;
			case GLFW_KEY_UP:
				key_forward = true;
				break;
			case GLFW_KEY_DOWN:
				key_backward = true;
				break;
			default:
				/* nothing */
				break;
		}
	} else if(action == GLFW_RELEASE) {
		switch(key) {
			case GLFW_KEY_SPACE:
				key_speed = false;
				break;
			case GLFW_KEY_UP:
				key_forward = false;
				break;
			case GLFW_KEY_DOWN:
				key_backward = false;
				break;
			default:
				/* nothing */
				break;
		}
	}
}

static void mouse_handler(GLFWwindow* window, double xpos, double ypos)
{
	(void) window;

	static bool first = true;
	if(first) {
		last_x = xpos;
		last_y = ypos;
		first = false;
	}

	float dx = xpos - last_x;
	float dy = ypos - last_y;

	if(mouse_l && (dx || dy)) {
		heading -= fmodf(dx / 5.0f, 360.0f);
		if(heading > 360)       heading -= 360;
		if(heading < 0)         heading += 360;
		heading_y += fmodf(dy / 5.0f, 360.0f);
		if(heading_y > 360)     heading_y -= 360;
		if(heading_y < 0)       heading_y += 360;
		xrot = heading_y;
		yrot = heading;
	}

	last_x = xpos;
	last_y = ypos;
}

static void mouse_button_handler(GLFWwindow* window, int button, int action, int modifiers)
{
	(void) window;
	(void) modifiers;

	if(action == GLFW_PRESS) {
		switch(button) {
			case GLFW_MOUSE_BUTTON_1:
				mouse_l = true;
				break;
		}
	} else if(action == GLFW_RELEASE) {
		switch(button) {
			case GLFW_MOUSE_BUTTON_1:
				mouse_l = false;
				break;
		}
	}
}

static void scroll_handler(GLFWwindow* window, double xoffset, double yoffset)
{
	(void) window;
	(void) xoffset;
	(void) yoffset;
}

static void process(void)
{
	unsigned long long now = get_time();
	float dt = (now - last_time) / 1000000.0f;
	last_time = now;

	float distance = dt * 64.0f;

	distance *= 20.0f;

	if(key_speed) {
		distance *= 10.0f;
	}
	if(key_forward) {
		move_forward(distance);
	} else if(key_backward) {
		move_backward(distance);
	}
}

int main(int argc, char** argv)
{
	const char* heightmap_filename = NULL;

	if(argc == 2) {
		filename = argv[1];
	} else if(argc == 3) {
		filename = argv[1];
		heightmap_filename = argv[2];
	} else if(argc != 1) {
		printf("Usage: %s [file.terr [file.bmp]]\n", *argv);
		return 1;
	}

	glfwSetErrorCallback(error_handler);

	if(!glfwInit()) {
		printf("Failed to initialize GLFW\n");
		return 1;
	}

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
	glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);

	glfwWindowHint(GLFW_AUTO_ICONIFY, 0);

	GLFWwindow* window = glfwCreateWindow(1920, 1080, "Sol Valley", NULL, NULL);
	if(!window) {
		printf("Failed to create GLFW window\n");
		glfwTerminate();
		return 1;
	}

	glfwMakeContextCurrent(window);
	glfwSwapInterval(1);

	glfwSetFramebufferSizeCallback(window, resize_handler);
	glfwSetKeyCallback(window, key_handler);
	glfwSetCursorPosCallback(window, mouse_handler);
	glfwSetMouseButtonCallback(window, mouse_button_handler);
	glfwSetScrollCallback(window, scroll_handler);

#ifdef DEBUG
	const unsigned char* gl_vendor = glGetString(GL_VENDOR);
	const unsigned char* gl_renderer = glGetString(GL_RENDERER);
	const unsigned char* gl_version = glGetString(GL_VERSION);
	const unsigned char* gl_glsl_version = glGetString(GL_SHADING_LANGUAGE_VERSION);

	printf("GL Vendor:    %s\n", gl_vendor);
	printf("GL Renderer:  %s\n", gl_renderer);
	printf("GL Version:   %s\n", gl_version);
	printf("GLSL Version: %s\n", gl_glsl_version);

	int num_ext = 0;
	glGetIntegerv(GL_NUM_EXTENSIONS, &num_ext);
	for(int i = 0; i < num_ext; i++) {
		if(!strcmp((const char*) glGetStringi(GL_EXTENSIONS, i), "GL_ARB_compatibility")) {
			printf("GL Compatiblity Profile\n");
			break;
		}
	}

	int max_tess_level;
	glGetIntegerv(GL_MAX_TESS_GEN_LEVEL, &max_tess_level);
	printf("Max tessellation generation level: %d\n", max_tess_level);
#endif

	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glEnable(GL_BLEND);

	glDepthFunc(GL_LEQUAL);
	glEnable(GL_DEPTH_TEST);

	glEnable(GL_CULL_FACE);
	glCullFace(GL_BACK);
	glFrontFace(GL_CCW);

	/* clear to not entirely black so we can still see black lines */
	glClearColor(0.1, 0.1, 0.1, 0.0);

	TERR* terr = TERROpen(filename);
	if(!terr) {
		printf("Failed to load TERR file\n");
		return 1;
	}

	if(heightmap_filename) {
		TERRDump(terr, heightmap_filename);
	}

	max_depth = terr->lod_params->screen_size_scale;

	/* recompute the projection matrix */
	resize_handler(window, screen_width, screen_height);

	last_time = get_time();

	while(!glfwWindowShouldClose(window)) {
		GL_ERROR();

		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		process();

		/* view matrix */
		Mtx44 trans, rotx, roty, rot, inv_rotx;
		MTX44Trans(&trans, -pos_x, -pos_y, -pos_z);
		MTX44RotRad(&rotx, 'x', xrot / 180.0 * M_PI);
		MTX44RotRad(&roty, 'y', (360.0f - yrot) / 180.0 * M_PI);
		MTX44Concat(&rotx, &roty, &rot);
		MTX44Concat(&rot, &trans, &view);

		/* inverse matrices for billboards */
		MTX44RotRad(&inv_rotx, 'x', -xrot / 180.0 * M_PI);
		MTX44RotRad(&view_inv_yrot, 'y', -(360.0f - yrot) / 180.0 * M_PI);
		MTX44Concat(&view_inv_yrot, &inv_rotx, &view_inv_xyrot);

		/* when wireframe is active, culling should be disabled */
		glPolygonMode(GL_FRONT_AND_BACK, use_wireframe ? GL_LINE : GL_FILL);
		(use_wireframe ? glDisable : glEnable)(GL_CULL_FACE);

		TERRDraw(terr, &projection, &view);

		glfwSwapBuffers(window);
		glfwPollEvents();
	}

	glfwDestroyWindow(window);
	glfwTerminate();

	TERRClose(terr);

	return 0;
}

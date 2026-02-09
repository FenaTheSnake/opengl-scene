#define GLAD_GL_IMPLEMENTATION
#include <glad/gl.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#define RAYMATH_IMPLEMENTATION
#define RAYMATH_DISABLE_CPP_OPERATORS
#include "raymath.h"

#include <stdlib.h>
#include <stddef.h>
#include <stdio.h>

#include <stdbool.h>
#include <assert.h>

#include "dynarray.h"
#include "model.h"
#include "object.h"

#define MSAA_SAMPLES 8

typedef struct rl_float16 {
	float v[16];
} rl_float16;
#define rlMatrixToFloat(mat) (rlMatrixToFloatV(mat).v)

static rl_float16 rlMatrixToFloatV(Matrix mat)
{
	rl_float16 result = { 0 };

	result.v[0] = mat.m0;
	result.v[1] = mat.m1;
	result.v[2] = mat.m2;
	result.v[3] = mat.m3;
	result.v[4] = mat.m4;
	result.v[5] = mat.m5;
	result.v[6] = mat.m6;
	result.v[7] = mat.m7;
	result.v[8] = mat.m8;
	result.v[9] = mat.m9;
	result.v[10] = mat.m10;
	result.v[11] = mat.m11;
	result.v[12] = mat.m12;
	result.v[13] = mat.m13;
	result.v[14] = mat.m14;
	result.v[15] = mat.m15;

	return result;
}

void APIENTRY glDebugOutput(GLenum source,
	GLenum type,
	unsigned int id,
	GLenum severity,
	GLsizei length,
	const char* message,
	const void* userParam)
{
	// ignore non-significant error/warning codes
	if (id == 131169 || id == 131185 || id == 131218 || id == 131204) return;

	printf("---------------\n");
	printf("Debug message (%d): %s\n", id, message);

	switch (source)
	{
	case GL_DEBUG_SOURCE_API:             printf("Source: API"); break;
	case GL_DEBUG_SOURCE_WINDOW_SYSTEM:   printf("Source: Window System"); break;
	case GL_DEBUG_SOURCE_SHADER_COMPILER: printf("Source: Shader Compiler"); break;
	case GL_DEBUG_SOURCE_THIRD_PARTY:     printf("Source: Third Party"); break;
	case GL_DEBUG_SOURCE_APPLICATION:     printf("Source: Application"); break;
	case GL_DEBUG_SOURCE_OTHER:           printf("Source: Other"); break;
	} printf("\n");

	switch (type)
	{
	case GL_DEBUG_TYPE_ERROR:               printf("Type: Error"); break;
	case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR: printf("Type: Deprecated Behaviour"); break;
	case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR:  printf("Type: Undefined Behaviour"); break;
	case GL_DEBUG_TYPE_PORTABILITY:         printf("Type: Portability"); break;
	case GL_DEBUG_TYPE_PERFORMANCE:         printf("Type: Performance"); break;
	case GL_DEBUG_TYPE_MARKER:              printf("Type: Marker"); break;
	case GL_DEBUG_TYPE_PUSH_GROUP:          printf("Type: Push Group"); break;
	case GL_DEBUG_TYPE_POP_GROUP:           printf("Type: Pop Group"); break;
	case GL_DEBUG_TYPE_OTHER:               printf("Type: Other"); break;
	} printf("\n");

	switch (severity)
	{
	case GL_DEBUG_SEVERITY_HIGH:         printf("Severity: high"); break;
	case GL_DEBUG_SEVERITY_MEDIUM:       printf("Severity: medium"); break;
	case GL_DEBUG_SEVERITY_LOW:          printf("Severity: low"); break;
	case GL_DEBUG_SEVERITY_NOTIFICATION: printf("Severity: notification"); break;
	} printf("\n");
	printf("\n");
}

static void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
	if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
		glfwSetWindowShouldClose(window, GLFW_TRUE);
}

bool firstMouse = true;
float lastX, lastY;
float yaw = -60.0f, pitch = -35.0f;

float zoom = 0.5f;
float target_zoom = 0.5f;

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
	target_zoom = Clamp(target_zoom - yoffset * 0.05f, 0.05f, 15.0f);
}

void mouse_callback(GLFWwindow* window, double xpos, double ypos)
{
	if (firstMouse)
	{
		lastX = xpos;
		lastY = ypos;
		firstMouse = false;
	}

	float xoffset = xpos - lastX;
	float yoffset = lastY - ypos;
	lastX = xpos;
	lastY = ypos;

	float sensitivity = 0.1f;
	xoffset *= sensitivity;
	yoffset *= sensitivity;

	yaw += xoffset;
	pitch += yoffset;

	if (pitch > 89.0f)
		pitch = 89.0f;
	if (pitch < -89.0f)
		pitch = -89.0f;
	
}

void error_callback(int error, const char* description)
{
	fprintf(stderr, "Error: %s\n", description);
}

char* load_shader(const char* name) {
	FILE* f;
	char path[256];
	sprintf_s(path, 256, "shaders\\%s", name);

	fopen_s(&f, path, "rb");
	if (!f) {
		fprintf(stderr, "[IO] shader file \"%s\" couldn't be open.\n", path);
		return 0;
	}
	fseek(f, 0L, SEEK_END);
	long file_size = ftell(f);
	rewind(f);

	char* shader = (char*)malloc(file_size + 1);
	fread(shader, 1, file_size, f);
	shader[file_size] = '\0';

	return shader;
}

Shader create_shader(const char* name) {
	char vpath[256];
	sprintf_s(vpath, 256, "%s.vert", name);
	char fpath[256];
	sprintf_s(fpath, 256, "%s.frag", name);

	char* v = load_shader(vpath);
	char* f = load_shader(fpath);

	GLuint vs = glCreateShader(GL_VERTEX_SHADER);
	glShaderSource(vs, 1, &v, NULL);
	glCompileShader(vs);

	int params = -1;
	glGetShaderiv(vs, GL_COMPILE_STATUS, &params);

	if (params != GL_TRUE) {
		int max_length = 2048, actual_length = 0;
		char slog[2048];
		glGetShaderInfoLog(vs, max_length, &actual_length, slog);
		fprintf(stderr, "[GL] ERROR: Vertex Shader index %u did not compile.\n%s\n", vs, slog);
		return (Shader) { -1 };
	}

	GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
	glShaderSource(fs, 1, &f, NULL);
	glCompileShader(fs);

	params = -1;
	glGetShaderiv(vs, GL_COMPILE_STATUS, &params);

	if (params != GL_TRUE) {
		int max_length = 2048, actual_length = 0;
		char slog[2048];
		glGetShaderInfoLog(vs, max_length, &actual_length, slog);
		fprintf(stderr, "[GL] ERROR: Fragment Shader index %u did not compile.\n%s\n", vs, slog);
		return (Shader) { -1 };
	}

	GLuint shader_program = glCreateProgram();
	glAttachShader(shader_program, fs);
	glAttachShader(shader_program, vs);
	glLinkProgram(shader_program);

	glGetProgramiv(shader_program, GL_LINK_STATUS, &params);
	if (params != GL_TRUE) {
		int max_length = 2048, actual_length = 0;
		char plog[2048];
		glGetProgramInfoLog(shader_program, max_length, &actual_length, plog);
		fprintf(stderr, "[GL] ERROR: Could not link shader program GL index %u.\n%s\n", shader_program, plog);
		return (Shader) { -1 };
	}

	glDeleteShader(vs);
	glDeleteShader(fs);

	Shader shader = { .id = shader_program };
	shader.modelLoc = glGetUniformLocation(shader_program, "model");
	shader.viewLoc = glGetUniformLocation(shader_program, "view");
	shader.projLoc = glGetUniformLocation(shader_program, "projection");

	return shader;
}

GLFWwindow* window;
int win_w, win_h;

Matrix model, view, projection, cameraView, lightSpaceMatrix;
Shader pbr_shader, skybox_shader, water_shader, screen_quad_shader, blur_shader, depth_shader, sunray_shader, pbr_animated_shader, particle_shader;
Object skybox;
Object *water_surface, *obj, *obj2, *whale, *whale2, *whale3, *whale4, *whale5, *whale6;

DArr objects;

Vector3 cameraPos, cameraFront, cameraUp;

unsigned int depthMap;

// true = main pass; false = depth pass
void render_scene(bool mainPass) {
	double time = glfwGetTime();


	for (int i = 0; i < objects.size; i++) {
		Object* c = DARR_GETP(objects, Object, i);

		// do not render water and sunrays in depth shader so they do not participate in the shadow map
		if (!mainPass && 
			(c->model->shader.id == water_shader.id || c->model->shader.id == sunray_shader.id)) continue;

		// apply objects' transformations
		model = QuaternionToMatrix(c->rotation);
		model = MatrixMultiply(model, MatrixScale(c->scale.x, c->scale.y, c->scale.z));
		model = MatrixMultiply(model, MatrixTranslate(c->position.x, c->position.y, c->position.z));

		if (mainPass) {
			glUseProgram(c->model->shader.id);
			glUniformMatrix4fv(c->model->shader.modelLoc, 1, GL_FALSE, rlMatrixToFloat(model));
			glUniformMatrix4fv(c->model->shader.viewLoc, 1, GL_FALSE, rlMatrixToFloat(view));
			glUniformMatrix4fv(c->model->shader.projLoc, 1, GL_FALSE, rlMatrixToFloat(projection));

			if (c->model->shader.id == water_shader.id) {
				glUniform3f(glGetUniformLocation(c->model->shader.id, "iResolution"), 1.f * win_w, 1.f * win_h, 0.0f);
				glUniform1f(glGetUniformLocation(c->model->shader.id, "iTime"), time);
				glDepthMask(GL_FALSE);
			}
			else if (c->model->shader.id == pbr_shader.id || c->model->shader.id == pbr_animated_shader.id) {
				glUniformMatrix4fv(glGetUniformLocation(c->model->shader.id, "light_space_matrix"), 1, GL_FALSE, rlMatrixToFloat(lightSpaceMatrix));
				glUniform3f(glGetUniformLocation(c->model->shader.id, "camPos"), cameraPos.x, cameraPos.y, cameraPos.z);
				//glUniform3f(glGetUniformLocation(c->model->shader.id, "albedo"), 0.6f, 0.2f, 0.1f);
				//glUniform1f(glGetUniformLocation(c->model->shader.id, "metallicMultiplier"), 0.0f);
				//glUniform1f(glGetUniformLocation(c->model->shader.id, "roughnessMultiplier"), 0.8f);
				glUniform1f(glGetUniformLocation(c->model->shader.id, "ao"), 1.0f);
				glUniform3f(glGetUniformLocation(c->model->shader.id, "lightPositions[0]"), 0.0f, 100.0f, 0.0f);
				glUniform3f(glGetUniformLocation(c->model->shader.id, "lightColors[0]"), 620000.0f, 790000.7f, 420000.1f);
				glUniform1f(glGetUniformLocation(c->model->shader.id, "iTime"), time);


				glActiveTexture(GL_TEXTURE7);
				glBindTexture(GL_TEXTURE_2D, depthMap);
				glUniform1i(glGetUniformLocation(c->model->shader.id, "shadowMap"), 7);
			}
			else if (c->model->shader.id == sunray_shader.id) {
				//glDisable(GL_CULL_FACE);
			}

			model_draw(c->model, c->model->shader.id);
			glDepthMask(GL_TRUE);
			//glEnable(GL_CULL_FACE);
		}
		else
		{
			glUseProgram(depth_shader.id);
			glUniformMatrix4fv(glGetUniformLocation(depth_shader.id, "model"), 1, GL_FALSE, rlMatrixToFloat(model));
			glUniformMatrix4fv(glGetUniformLocation(depth_shader.id, "light_space_matrix"), 1, GL_FALSE, rlMatrixToFloat(lightSpaceMatrix));
			//glUniformMatrix4fv(glGetUniformLocation(depth_shader.id, "lightSpaceMatrix"), 1, GL_FALSE, rlMatrixToFloat(MatrixMultiply(view, projection)));

			model_draw(c->model, depth_shader.id);
		}
	}
}

int main() {

	// GRAPHICS INIT ==================================================================

	if (!glfwInit())
	{
		fprintf(stderr, "ERROR: GLFW init failed.\n");
		return 1;
	}
	glfwSetErrorCallback(error_callback);

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
	glfwWindowHint(GLFW_SAMPLES, MSAA_SAMPLES);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
	glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, true);

	bool full_screen = true;

	GLFWmonitor* mon = NULL;
	int win_w = 800, win_h = 600;

	if (full_screen) {
		mon = glfwGetPrimaryMonitor();

		const GLFWvidmode* mode = glfwGetVideoMode(mon);

		// Hinting these properties lets us use "borderless full screen" mode.
		glfwWindowHint(GLFW_RED_BITS, mode->redBits);
		glfwWindowHint(GLFW_GREEN_BITS, mode->greenBits);
		glfwWindowHint(GLFW_BLUE_BITS, mode->blueBits);
		glfwWindowHint(GLFW_REFRESH_RATE, mode->refreshRate);

		win_w = mode->width;  // Use our 'desktop' resolution for window size
		win_h = mode->height; // to get a 'full screen borderless' window.
	}

	window = glfwCreateWindow(win_w, win_h, "d e e p  d i v e", mon, NULL);
	if (!window)
	{
		fprintf(stderr, "[GLFW] Window creation failed.\n");
		glfwTerminate();
		return 2;
	}

	glfwMakeContextCurrent(window);
	glfwSetKeyCallback(window, key_callback);
	glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
	glfwSetCursorPosCallback(window, mouse_callback);
	glfwSetScrollCallback(window, scroll_callback);



	int version_glad = gladLoadGL((GLADloadfunc)glfwGetProcAddress);
	if (version_glad == 0) {
		fprintf(stderr, "[GLAD] Failed to initialize OpenGL context.\n");
		glfwTerminate();
		return 3;
	}

	if (!GLAD_GL_VERSION_4_3) {
		fprintf(stderr, "[GLAD] OpenGL 4.3 required.\n");
		glfwTerminate();
		return 4;
	}

	printf("Loaded OpenGL %i.%i\n", GLAD_VERSION_MAJOR(version_glad), GLAD_VERSION_MINOR(version_glad));

	printf("Renderer: %s.\n", glGetString(GL_RENDERER));
	printf("OpenGL version supported %s.\n", glGetString(GL_VERSION));

	glEnable(GL_MULTISAMPLE);
	glEnable(GL_DEPTH_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glEnable(GL_CULL_FACE);
	glCullFace(GL_BACK);
	glFrontFace(GL_CCW);

	// debug context
	int flags; glGetIntegerv(GL_CONTEXT_FLAGS, &flags);
	if (flags & GL_CONTEXT_FLAG_DEBUG_BIT)
	{
		glEnable(GL_DEBUG_OUTPUT);
		glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
		glDebugMessageCallback(glDebugOutput, 0);
		glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DONT_CARE, 0, 0, GL_TRUE);
	}

	init_model_globals();
	srand(time(NULL));

	// SCENE INIT ==================================================================

	pbr_shader = create_shader("pbr");
	skybox_shader = create_shader("perspective2");
	water_shader = create_shader("water3");
	screen_quad_shader = create_shader("screen_quad");
	blur_shader = create_shader("gaussian_blur");
	depth_shader = create_shader("simple_depth");
	sunray_shader = create_shader("sunray");
	pbr_animated_shader = create_shader("pbr_animated");
	particle_shader = create_shader("particle");
	if (pbr_shader.id == -1 || skybox_shader.id == -1 || water_shader.id == -1 || screen_quad_shader.id == -1 || blur_shader.id == -1 || depth_shader.id == -1 || sunray_shader.id == -1 || pbr_animated_shader.id == -1 || particle_shader.id == -1) {
		fprintf(stderr, "FATAL: Shaders compilation failed, aborting.\n");
		return 8;
	}

	glUseProgram(screen_quad_shader.id);
	glUniform1i(glGetUniformLocation(screen_quad_shader.id, "screenTexture"), 0);
	glUniform1i(glGetUniformLocation(screen_quad_shader.id, "bloomTexture"), 1);
	glUseProgram(blur_shader.id);
	glUniform1i(glGetUniformLocation(blur_shader.id, "screenTexture"), 0);


	Model* skybox_model = model_load_from_file("models/skybox/skybox_inv.gltf");
	skybox_model->shader = skybox_shader;
	Model* cube_model = model_load_from_file("models/ball/ball.gltf");
	cube_model->shader = pbr_shader;
	Model* water_model = model_load_from_file("models/water-surface/water-surface2.gltf");
	water_model->shader = water_shader;
	Model* whale_model = model_load_from_file("models/whale/whale.gltf");
	whale_model->shader = pbr_animated_shader;
	Model* sunray_model = model_load_from_file("models/sunray/sunray.gltf");
	sunray_model->shader = sunray_shader;
	Model* diver_model = model_load_from_file("models/diver/diver.gltf");
	diver_model->shader = pbr_animated_shader;
	assert(cube_model&& skybox_model && water_model && whale_model && sunray_model && diver_model);

	objects = darr_alloc(sizeof(Object), 8);
	skybox = (Object){ .model = skybox_model, .position = {.0f, .0f, .0f}, .scale = {1.0f, 1.0f, 1.0f}};

	Object water_obj_template = { .model = water_model, .position = {0.0f, 60.0f, 0.0f}, .scale = {1.0f, 1.0f, 1.0f} };
	DARR_APPEND(objects, water_obj_template);
	water_surface = DARR_GETP(objects, Object, objects.size-1);

	Object obj_template = { .model = diver_model, .position = {0.0f, 0.0f, 0.0f}, .scale = {0.1f, 0.1f, 0.1f} };
	DARR_APPEND(objects, obj_template);
	obj = DARR_GETP(objects, Object, objects.size - 1);


	Object whale_template = { .model = whale_model, .position = {10.0f, 0.0f, 0.0f}, .scale = {0.1f, 0.1f, 0.1f} };
	DARR_APPEND(objects, whale_template);
	whale = DARR_GETP(objects, Object, objects.size - 1);
	DARR_APPEND(objects, whale_template);
	whale2 = DARR_GETP(objects, Object, objects.size - 1);
	DARR_APPEND(objects, whale_template);
	whale3 = DARR_GETP(objects, Object, objects.size - 1);
	Object little_whale_template = { .model = whale_model, .position = {10.0f, 0.0f, 0.0f}, .scale = {0.05f, 0.05f, 0.05f} };
	DARR_APPEND(objects, little_whale_template);
	whale5 = DARR_GETP(objects, Object, objects.size - 1);
	DARR_APPEND(objects, whale_template);
	whale6 = DARR_GETP(objects, Object, objects.size - 1);
	Object big_whale_template = { .model = whale_model, .position = {10.0f, 0.0f, 0.0f}, .scale = {0.3f, 0.3f, 0.3f} };
	DARR_APPEND(objects, big_whale_template);
	whale4 = DARR_GETP(objects, Object, objects.size - 1);

	/*Object sunray_template = { .model = sunray_model, .position = {0.0f, 5.0f, 0.0f}, .scale = {1.0f, 1.0f, 1.0f} };
	DARR_APPEND(objects, sunray_template);*/
	/*Object obj_template2 = { .model = cube_model, .position = {0.2f, 3.0f, -0.1f} };
	DARR_APPEND(objects, obj_template2);
	obj2 = DARR_GETP(objects, Object, objects.size - 1);*/

	/*for (int i = 0; i < 5; i++) {
		Object c = { .model = cube_model, .position = {rand() % 1000 * 0.01f, rand() % 1000 * 0.01f, rand() % 1000 * 0.01f}};
		DARR_APPEND(objects, c);
	}*/

	glfwGetFramebufferSize(window, &win_w, &win_h);
	glViewport(0, 0, win_w, win_h);

	double prev_s = glfwGetTime();  // Set the initial 'previous time'.
	double title_countdown_s = 0.1;

	float rotation = 0.0f;
	model = MatrixRotate((Vector3) { 1.0f, 0.0f, 0.0f }, -55.0f * DEG2RAD);
	view = MatrixTranslate(0.0f, 0.0f, -3.0f);
	projection = MatrixPerspective(90.0f * DEG2RAD, win_w / win_h, 0.1f, 1000.0f);

	cameraPos = (Vector3){ 0.0f, 0.0f, 3.0f };
	cameraFront = (Vector3){ 0.0f, 0.0f, -1.0f };
	cameraUp = (Vector3){ 0.0f, 1.0f, 0.0f };

	glBindTexture(GL_TEXTURE_2D, 0);

	// DEPTH MAP FOR SHADOWS
	const unsigned int SHADOW_WIDTH = 4096, SHADOW_HEIGHT = 4096;

	unsigned int depthMapFBO = 0;
	glGenFramebuffers(1, &depthMapFBO);

	depthMap = 0;
	glGenTextures(1, &depthMap);
	glBindTexture(GL_TEXTURE_2D, depthMap);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT,
		SHADOW_WIDTH, SHADOW_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
	float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
	glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

	glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthMap, 0);
	glDrawBuffer(GL_NONE);
	glReadBuffer(GL_NONE);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	// SCREEN FRAMEBUFFERS FOR MULTIPASS RENDER ====

	unsigned int screen_framebuffer = 0;
	glGenFramebuffers(1, &screen_framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, screen_framebuffer);

	unsigned int colorBuffers[2];
	glGenTextures(2, colorBuffers);
	for (unsigned int i = 0; i < 2; i++) {
		//glBindTexture(GL_TEXTURE_2D, colorBuffers[i]);
		glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, colorBuffers[i]);

		//glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, win_w, win_h, 0, GL_RGB, GL_FLOAT, NULL);
		glTexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE, MSAA_SAMPLES, GL_RGB16F, win_w, win_h, GL_TRUE);

		/*glTexParameteri(GL_TEXTURE_2D_MULTISAMPLE, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D_MULTISAMPLE, GL_TEXTURE_MAG_FILTER, GL_LINEAR);*/
		glTexParameteri(GL_TEXTURE_2D_MULTISAMPLE, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D_MULTISAMPLE, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

		//glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_TEXTURE_2D, colorBuffers[i], 0);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_TEXTURE_2D_MULTISAMPLE, colorBuffers[i], 0);
	}

	unsigned int attachments_first_color[1] = { GL_COLOR_ATTACHMENT0};
	unsigned int attachments_second_color[1] = { GL_COLOR_ATTACHMENT1 };
	unsigned int attachments_both_colors[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
	glDrawBuffers(2, attachments_both_colors);

	unsigned int rbo;
	glGenRenderbuffers(1, &rbo);
	glBindRenderbuffer(GL_RENDERBUFFER, rbo);
	//glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, win_w, win_h);
	glRenderbufferStorageMultisample(GL_RENDERBUFFER, MSAA_SAMPLES, GL_DEPTH24_STENCIL8, win_w, win_h);
	glBindRenderbuffer(GL_RENDERBUFFER, 0);

	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rbo);

	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
		printf("Framebuffer is not complete!\n");
	}

	unsigned int msaa_to_screen_framebuffer = 0;
	glGenFramebuffers(1, &msaa_to_screen_framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, msaa_to_screen_framebuffer);

	unsigned int screenTextures[2];
	glGenTextures(2, screenTextures);
	for (int i = 0; i < 2; i++) {

		glBindTexture(GL_TEXTURE_2D, screenTextures[i]);

		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, win_w, win_h, 0, GL_RGB, GL_FLOAT, NULL);

		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_TEXTURE_2D, screenTextures[i], 0);
	}
	glDrawBuffers(2, attachments_both_colors);

	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
		printf("MSAA2SCREEN Framebuffer is not complete!\n");
	}

	/*unsigned int msaa_to_screen_bloom_framebuffer = 0;
	glGenFramebuffers(1, &msaa_to_screen_bloom_framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, msaa_to_screen_bloom_framebuffer);

	unsigned int bloomTexture;
	glGenTextures(1, &bloomTexture);

	glBindTexture(GL_TEXTURE_2D, bloomTexture);

	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, win_w, win_h, 0, GL_RGB, GL_FLOAT, NULL);

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, bloomTexture, 0);

	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
		printf("MSAA2SCREENBLOOM Framebuffer is not complete!\n");
	}*/

	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	// PING PONG FBOS FOR PERFOMANT GAUSSIAN BLUR =====

	unsigned int pingpongFBO[2];
	unsigned int pingpongBuffer[2];
	glGenFramebuffers(2, pingpongFBO);
	glGenTextures(2, pingpongBuffer);
	for (unsigned int i = 0; i < 2; i++)
	{
		glBindFramebuffer(GL_FRAMEBUFFER, pingpongFBO[i]);
		glBindTexture(GL_TEXTURE_2D, pingpongBuffer[i]);
		//glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, pingpongBuffer[i]);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, win_w, win_h, 0, GL_RGBA, GL_FLOAT, NULL);
		//glTexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE, MSAA_SAMPLES, GL_RGB16F, win_w, win_h, GL_TRUE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, pingpongBuffer[i], 0);
		//glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D_MULTISAMPLE, pingpongBuffer[i], 0);
	}

	// SCREEN QUAD FOR FINAL PASS RENDER ====

	float screen_quad_verts[] = {
		//  p.x		p.y		uv.x	uv.y
			-1.0f,	-1.0f,	0.0f,	0.0f,
			1.0f,	-1.0f,	1.0f,	0.0f,
			1.0f,	1.0f,	1.0f,	1.0f,
			-1.0f,	1.0f,	0.0f,	1.0f
	};
	unsigned int screen_quad_indices[] = {
		0, 1, 2, 2, 3, 0
	};
	//Mesh screen_quad = mesh_create(screen_quad_verts, 4, screen_quad_indices, 6, 0, 0);
	unsigned int sqVAO = 0, sqVBO = 0, sqEBO = 0;

	glGenVertexArrays(1, &sqVAO);
	glGenBuffers(1, &sqVBO);
	glGenBuffers(1, &sqEBO);

	glBindVertexArray(sqVAO);
	glBindBuffer(GL_ARRAY_BUFFER, sqVBO);

	glBufferData(GL_ARRAY_BUFFER, sizeof(screen_quad_verts), screen_quad_verts, GL_STATIC_DRAW);

	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sqEBO);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(screen_quad_indices), screen_quad_indices, GL_STATIC_DRAW);

	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));

	float particle_verts[] = {
		//  p.x		p.y		uv.x	uv.y
			-0.05f,	-0.05f,	0.0f,	0.0f,
			0.05f,	-0.05f,	1.0f,	0.0f,
			0.05f,	0.05f,	1.0f,	1.0f,
			-0.05f,	0.05f,	0.0f,	1.0f
	};
	unsigned int particle_indices[] = {
		0, 1, 2, 2, 3, 0
	};

	Vector2 tr[100];
	int index = 0;
	float offset = 0.1f;
	for (int y = -10; y < 10; y += 2) {
		for (int x = -10; x < 10; x += 2) {
			Vector2 translation;
			translation.x = (float)x / 10.0f + offset;
			translation.y = (float)y / 10.0f + offset;
			tr[index++] = translation;
		}
	}

	unsigned int amount = 1000;
	Matrix* modelMatrices;
	modelMatrices = (Matrix*)malloc(sizeof(Matrix) * amount);

	//float radius = 50.0f;
	//float offset = 2.5f;
	//for (unsigned int i = 0; i < amount; i++) {
	//	Matrix m = MatrixIdentity();
	//	float angle = (float)i / (float)amount * 360.0f;
	//	float displacement = (rand() % (int)(2 * offset * 100)) / 100.0f - offset;
	//	float x = sin(angle) * radius + displacement;
	//	displacement = (rand() % (int)(2 * offset * 100)) / 100.0f - offset;
	//	float y = displacement * 0.4f; // keep height of field smaller compared to width of x and z
	//	displacement = (rand() % (int)(2 * offset * 100)) / 100.0f - offset;
	//	float z = cos(angle) * radius + displacement;
	//	model = MatrixMultiply(model, MatrixTranslate(x,y,z));

	//	// 2. scale: scale between 0.05 and 0.25f
	//	float scale = (rand() % 20) / 100.0f + 0.05;
	//	model = MatrixMultiply(model, MatrixScale(scale, scale, scale));

	//	// 3. rotation: add random rotation around a (semi)randomly picked rotation axis vector
	//	float rotAngle = (rand() % 360);
	//	model = MatrixMultiply(model, MatrixRotate((Vector3) { 0.4f, 0.6f, 0.8f }, rotAngle));

	//	// 4. now add to list of matrices
	//	modelMatrices[i] = model;
	//}

	unsigned int particleVAO = 0, particleVBO = 0, particleEBO = 0;

	glGenVertexArrays(1, &particleVAO);
	glGenBuffers(1, &particleVBO);
	glGenBuffers(1, &particleEBO);

	glBindVertexArray(particleVAO);
	glBindBuffer(GL_ARRAY_BUFFER, particleVBO);

	glBufferData(GL_ARRAY_BUFFER, sizeof(particle_verts), particle_verts, GL_STATIC_DRAW);

	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, particleEBO);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(particle_indices), particle_indices, GL_STATIC_DRAW);

	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));

	/*unsigned int particle_instanceVBO = 0;
	glGenBuffers(1, &particle_instanceVBO);
	glBindBuffer(GL_ARRAY_BUFFER, particle_instanceVBO);
	glBufferData(GL_ARRAY_BUFFER, sizeof(Matrix) * amount, &modelMatrices[0], GL_STATIC_DRAW);

	for (unsigned int i = 0; i < 100; i++) {
		
	}

	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	glVertexAttribDivisor(2, 1);*/

	glBindVertexArray(0);

	float exposure = -1.0f;
	float target_exposure = 1.2f;
	float exposure_check_timer = 0.75f;

	// MAIN LOOP ==============================================================
	while (!glfwWindowShouldClose(window))
	{	
		double time			= glfwGetTime();
		double elapsed_s	= time - prev_s;
		prev_s				= time;

		title_countdown_s -= elapsed_s;
		if (title_countdown_s <= 0.0 && elapsed_s > 0.0) {
			double fps = 1.0 / elapsed_s;

			char tmp[256];
			sprintf_s(tmp, 256, "d e e p  d i v e | FPS %.2lf", fps);
			glfwSetWindowTitle(window, tmp);
			title_countdown_s = 0.1;
		}

		glfwPollEvents();

		//glfwGetFramebufferSize(window, &win_w, &win_h);

		// CONTROLS, CAMERA, OTHER UPDATES ========================

		const float cameraSpeed = (2.5f + ((glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) ? 4.0f : 0.0f)) * elapsed_s;
		if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) {
			cameraPos = Vector3Add(cameraPos, Vector3Scale(cameraFront, cameraSpeed));
		}
		if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) {
			cameraPos = Vector3Subtract(cameraPos, Vector3Scale(cameraFront, cameraSpeed));
		}
		if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) {
			cameraPos = Vector3Subtract(cameraPos, Vector3Scale(Vector3Normalize(Vector3CrossProduct(cameraFront, cameraUp)), cameraSpeed));
		}
		if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) {
			cameraPos = Vector3Add(cameraPos, Vector3Scale(Vector3Normalize(Vector3CrossProduct(cameraFront, cameraUp)), cameraSpeed));
		}

		if (glfwGetKey(window, GLFW_KEY_I) == GLFW_PRESS) {
			exposure -= 0.1 * elapsed_s;
		}
		if (glfwGetKey(window, GLFW_KEY_O) == GLFW_PRESS) {
			exposure += 0.1 * elapsed_s;
		}

		exposure = Lerp(exposure, target_exposure, target_exposure < exposure ? 0.01 : 0.005);

		if (exposure_check_timer > 0.0f) {
			exposure_check_timer -= elapsed_s;
		}
		else {
			exposure_check_timer = 1.0f;
			if (pitch > 75.0f) {
				target_exposure = 0.33f;
			}
			else {
				target_exposure = 1.2f;
			}
		}

		Vector3 direction;
		direction.x = cos(yaw * DEG2RAD) * cos(-pitch * DEG2RAD);
		direction.z = sin(yaw * DEG2RAD) * cos(-pitch * DEG2RAD);
		direction.y = sin(-pitch * DEG2RAD);

		// WASD CAMERA
		/*cameraFront = Vector3Normalize(direction);
		cameraView = MatrixLookAt(cameraPos, Vector3Add(cameraPos, cameraFront), cameraUp);*/

		// ORBITAL CAMERA
		zoom = Lerp(zoom, target_zoom, 0.1f);

		cameraPos = Vector3Scale(Vector3Normalize(direction), 4.5f * zoom);
		cameraView = MatrixLookAt(cameraPos, Vector3Normalize(Vector3Scale(cameraPos, -1)), cameraUp);

		//water_surface->position.x = cameraPos.x;
		//water_surface->position.y = cameraPos.y + 60.0f;
		//water_surface->position.z = cameraPos.z;

		static Vector3 prev_pos = { .0f, .0f, .0f }, prev_pos2 = { .0f, .0f, .0f }, prev_pos3 = { .0f, .0f, .0f }, prev_pos4 = { .0f, .0f, .0f }, prev_pos5 = { .0f, .0f, .0f }, prev_pos6 = { .0f, .0f, .0f };
		whale->position.x = sin(time * 0.15f + 0.22f) * 8.0f;
		whale->position.y = cos(time * 0.06f + 2.66f) * 1.0f + 28.0f;
		whale->position.z = cos(time * 0.15f + 0.22f) * 8.0f;

		whale->rotation = QuaternionFromMatrix(MatrixInvert(MatrixLookAt(prev_pos, whale->position, 
																		//Vector3Normalize((Vector3) { sin(time*0.02+2.44f), cos(time * 0.02 + 5.254f), cos(time * 0.04+0.254f)}))));
			Vector3Normalize((Vector3) { 0.0f, 1.0f, 0.0f }))));
		prev_pos = whale->position;

		whale2->position.x = sin(time * 0.1f + 2.16f) * 7.8f;
		whale2->position.y = cos(time * 0.025f + 14.96f) * 1.0f + 56.0f;
		whale2->position.z = cos(time * 0.1f + 2.16f) * 7.8f;

		whale2->rotation = QuaternionFromMatrix(MatrixInvert(MatrixLookAt(prev_pos2, whale2->position,
			//Vector3Normalize((Vector3) { sin(time * 0.02 + 2.14f), cos(time * 0.02 + 5.454f), cos(time * 0.04 + 0.462f) }))));
			//Vector3Normalize((Vector3) { sin(time * 0.001 + 0.14f), cos(time * 0.002 + 5.454f), cos(time * 0.004 + 0.462f) }))));
			Vector3Normalize((Vector3) { 0.0f, 1.0f, 0.0f }))));
		prev_pos2 = whale2->position;

		whale3->position.x = sin(time * 0.07f + 18.72f) * 5.0f;
		whale3->position.y = cos(time * 0.095f + 5.12f) * 1.0f + 70.0f;
		whale3->position.z = cos(time * 0.07f + 18.72f) * 5.0f;

		whale3->rotation = QuaternionFromMatrix(MatrixInvert(MatrixLookAt(prev_pos3, whale3->position,
			//Vector3Normalize((Vector3) { sin(time * 0.02 + 2.44f), cos(time * 0.02 + 5.254f), cos(time * 0.04 + 0.254f) }))));
			//Vector3Normalize((Vector3) { sin(time * 0.001 + 0.14f), cos(time * 0.002 + 5.454f), cos(time * 0.004 + 0.462f) }))));
			Vector3Normalize((Vector3) { 0.0f, 1.0f, 0.0f }))));
		prev_pos3 = whale3->position;

		whale4->position.x = sin(time * 0.025f + 4.62f) * 12.0f;
		whale4->position.y = cos(time * 0.03f + 2.81f) * 1.0f - 15.0f;
		whale4->position.z = cos(time * 0.035f + 5.19f) * 10.0f;

		whale4->rotation = QuaternionFromMatrix(MatrixInvert(MatrixLookAt(prev_pos4, whale4->position,
			//Vector3Normalize((Vector3) { sin(time * 0.02 + 2.44f), cos(time * 0.02 + 5.254f), cos(time * 0.04 + 0.254f) }))));
			Vector3Normalize((Vector3) { sin(time * 0.001 + 0.14f), cos(time * 0.002 + 5.454f), cos(time * 0.004 + 0.462f) }))));
			//Vector3Normalize((Vector3) { 0.0f, 1.0f, 0.0f }))));
		prev_pos4 = whale4->position;

		whale5->position.x = sin(time * 0.04f + 8.2f) * 3.0f;
		whale5->position.y = cos(time * 0.095f + 5.12f) * 1.0f + 80.0f;
		whale5->position.z = cos(time * 0.04f + 8.2f) * 3.0f;
		whale5->rotation = QuaternionFromMatrix(MatrixInvert(MatrixLookAt(prev_pos5, whale5->position,
			Vector3Normalize((Vector3) { 0.0f, 1.0f, 0.0f }))));
		prev_pos5 = whale5->position;

		whale6->position.x = sin(time * 0.08f + 3.2f) * 12.0f;
		whale6->position.y = cos(time * 0.095f + 5.12f) * 4.0f + 1.0f;
		whale6->position.z = cos(time * 0.08f + 3.2f) * 12.0f;
		whale6->rotation = QuaternionFromMatrix(MatrixInvert(MatrixLookAt(prev_pos6, whale6->position,
			Vector3Normalize((Vector3) { 0.0f, 1.0f, 0.0f }))));
		prev_pos6 = whale6->position;


		// RENDERING ========================================================
		
		// DEPTH MAP PASS (SHADOWS)
		glEnable(GL_DEPTH_TEST);

		glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
		glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
		glClear(GL_DEPTH_BUFFER_BIT);
		
		projection = MatrixOrtho(-12.0f, 12.0f, -12.0f, 12.0f, 1.0f, 120.0f);
		//projection = MatrixPerspective(45.0f * DEG2RAD, 1.0f * SHADOW_WIDTH / SHADOW_HEIGHT, 1.0f, 100.0f);
		view = MatrixLookAt((Vector3) { 0.01f, 80.0f, 0.01f }, (Vector3) { 0.0f, 0.0f, 0.0f }, (Vector3) { 0.0f, 1.0f, 0.0f });
		lightSpaceMatrix = MatrixMultiply(view, projection);

		glCullFace(GL_FRONT);
		render_scene(false);
		glCullFace(GL_BACK);

		// MAIN PASS (SCENE)

		glViewport(0, 0, win_w, win_h);

		glBindFramebuffer(GL_FRAMEBUFFER, screen_framebuffer);
		
		glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);


		glDepthMask(GL_FALSE);
		projection = MatrixPerspective(45.0f * DEG2RAD, 1.0f * win_w / win_h, 0.1f, 300.0f);
		view = cameraView;

		glUseProgram(skybox.model->shader.id);
		model = MatrixIdentity();
		glUniformMatrix4fv(skybox.model->shader.modelLoc, 1, GL_FALSE, rlMatrixToFloat(model));
		glUniformMatrix4fv(skybox.model->shader.viewLoc, 1, GL_FALSE, rlMatrixToFloat(MatrixMultiply(MatrixIdentity(), MatrixRotateXYZ((Vector3) { -pitch * DEG2RAD, yaw* DEG2RAD, 0.0f }))));
		glUniformMatrix4fv(skybox.model->shader.projLoc, 1, GL_FALSE, rlMatrixToFloat(projection));

		model_draw(skybox.model, skybox.model->shader.id);

		glDepthMask(GL_TRUE);

		glfwGetFramebufferSize(window, &win_w, &win_h);
		glViewport(0, 0, win_w, win_h);
		render_scene(true);

		glUseProgram(particle_shader.id);
		model = MatrixIdentity();
		glUniformMatrix4fv(glGetUniformLocation(particle_shader.id, "model"), 1, GL_FALSE, rlMatrixToFloat(model));
		glUniformMatrix4fv(glGetUniformLocation(particle_shader.id, "view"), 1, GL_FALSE, rlMatrixToFloat(view));
		glUniformMatrix4fv(glGetUniformLocation(particle_shader.id, "projection"), 1, GL_FALSE, rlMatrixToFloat(projection));
		/*char n[256];
		for (int i = 0; i < 100; i++) {
			sprintf_s(n, 256, "offsets[%d]", i);
			glUniform2f(glGetUniformLocation(particle_shader.id, n), tr[i].x, tr[i].y);
		}*/

		/*glBindVertexArray(particleVAO);
		glDrawElementsInstanced(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0, 100);*/


		// FINAL PASS (POST PROCESS)

		// BLOOM

		glBindFramebuffer(GL_READ_FRAMEBUFFER, screen_framebuffer);
		glReadBuffer(GL_COLOR_ATTACHMENT0);
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, msaa_to_screen_framebuffer);
		glDrawBuffers(1, attachments_first_color);
		glBlitFramebuffer(0, 0, win_w, win_h, 0, 0, win_w, win_h, GL_COLOR_BUFFER_BIT, GL_NEAREST);

		glBindFramebuffer(GL_READ_FRAMEBUFFER, screen_framebuffer);
		//glReadBuffer(GL_COLOR_ATTACHMENT1);		// bloom only bright pixels (only the sun in this case)
		glReadBuffer(GL_COLOR_ATTACHMENT0);			// bloom entire scene (I accidentaly found it more suitable in this particular scene)
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, msaa_to_screen_framebuffer);
		glDrawBuffers(1, attachments_second_color);
		glBlitFramebuffer(0, 0, win_w, win_h, 0, 0, win_w, win_h, GL_COLOR_BUFFER_BIT, GL_NEAREST);

		glDrawBuffers(2, attachments_both_colors);

		glUseProgram(blur_shader.id);
		bool horizontal = true, first_iter = true;
		int amount = 10;
		for (unsigned int i = 0; i < amount; i++) {
			glBindFramebuffer(GL_FRAMEBUFFER, pingpongFBO[horizontal]);
			glActiveTexture(GL_TEXTURE0);
			glUniform1i(glGetUniformLocation(blur_shader.id, "horizontal"), horizontal);
			//glBindTexture(GL_TEXTURE_2D, first_iter ? colorBuffers[1] : pingpongBuffer[!horizontal]);
			//glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, first_iter ? colorBuffers[1] : pingpongBuffer[!horizontal]);
			glBindTexture(GL_TEXTURE_2D, first_iter ? screenTextures[1] : pingpongBuffer[!horizontal]);

			glBindVertexArray(sqVAO);
			glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);

			horizontal = !horizontal;
			if(first_iter) first_iter = false;
		}

		// RENDER


		/*glBindFramebuffer(GL_READ_FRAMEBUFFER, pingpongFBO[!horizontal]);
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, msaa_to_screen_bloom_framebuffer);
		glBlitFramebuffer(0, 0, win_w, win_h, 0, 0, win_w, win_h, GL_COLOR_BUFFER_BIT, GL_NEAREST);*/

		glBindFramebuffer(GL_FRAMEBUFFER, 0);

		glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);

		glUseProgram(screen_quad_shader.id);
		glDisable(GL_DEPTH_TEST);
		//glUniform1f(glGetUniformLocation(screen_quad_shader.id, "exposure"), sin(time * 0.1) );

		glActiveTexture(GL_TEXTURE0);
		if (glfwGetKey(window, GLFW_KEY_P) == GLFW_PRESS) {
			glBindTexture(GL_TEXTURE_2D, depthMap);
		}
		else {
			//glBindTexture(GL_TEXTURE_2D, colorBuffers[0]);
			glBindTexture(GL_TEXTURE_2D, screenTextures[0]);

		}
		glActiveTexture(GL_TEXTURE1);
		glBindTexture(GL_TEXTURE_2D, pingpongBuffer[!horizontal]);
		//glBindTexture(GL_TEXTURE_2D, screenTextures[0]);
		//glBindTexture(GL_TEXTURE_2D, bloomTexture);

		glUniform1f(glGetUniformLocation(screen_quad_shader.id, "exposure"), exposure );
		glUniform1i(glGetUniformLocation(screen_quad_shader.id, "bloomTexture"), 1);

		glBindVertexArray(sqVAO);
		glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
		//mesh_draw(screen_quad, screen_quad_shader.id);

		glfwSwapBuffers(window);
	}
	
	//glDeleteProgram(shader);
	glfwDestroyWindow(window);
	glfwTerminate();
}


#pragma once
#include <glad/gl.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#define RAYMATH_DISABLE_CPP_OPERATORS
#include "raymath.h"

#define MAX_MESHES 16
#define MAX_TEXTURES 32

typedef struct {
	Vector3 pos;
	Vector3 normal;
	Vector2 uv;
} Vertex;

typedef struct {
	unsigned int id;
	char type[32];
	char path[256];
} Texture;

typedef struct {
	float			*vertices;
	unsigned int	*indices;
	Texture			*textures;
	int vcount, icount, tcount;

	unsigned int VAO, VBO, EBO;
} Mesh;

Mesh mesh_create(Vertex* vertices, int vcount, unsigned int* indices, int icount, Texture* textures, int tcount);
Mesh mesh_create_nocopy(Vertex* vertices, int vcount, unsigned int* indices, int icount, Texture* textures, int tcount);
void mesh_setup(Mesh* mesh);

typedef struct {
	unsigned int id;
	int modelLoc;
	int viewLoc;
	int projLoc;
} Shader;

typedef struct {
	Mesh* meshes;
	int mesh_count;
	char* dir;
	Shader shader;
} Model;

Model* model_load_from_file(char* name);

void mesh_draw(Mesh mesh, unsigned int shader);
void model_draw(Model* model, unsigned int shader);

void init_model_globals();

//typedef struct {
//	float* positions;
//	float* normals;
//	float* uvs;
//	int vertices_count;
//
//	GLuint shader;
//	int s_modelLoc;
//	int s_viewLoc;
//	int s_projLoc;
//
//	GLuint vao;
//	GLuint vbos[3];
//
//	int buffer_size;
//} Model;
//
//Model* model_create(float* positions, float* normals, float* uvs, int count, GLuint shader);
//void model_render(Model* model, float* modelMat, float* viewMat, float* projectionMat);
//void model_load_from_file(char* name);
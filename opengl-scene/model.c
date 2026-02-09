#include "model.h"

#include <stdlib.h>
#include <memory.h>
#include <assert.h>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include <stdbool.h>

#include <assimp/cimport.h>
#include <assimp/mesh.h>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

#include "dynarray.h"

#define MAX_TEXTURES_LOADED 256

DArr textures_loaded = { .a = 0, .capacity = 16, .elem_size = sizeof(Texture), .size = 0};

unsigned int TextureFromFile(const char* path, const char* dir, bool gamma) {
	char filename[256];
	sprintf_s(filename, 256, "%s/%s", dir, path);

	unsigned int textureID;
	glGenTextures(1, &textureID);

	int width, height, nrComponents;
	unsigned char* data = stbi_load(filename, &width, &height, &nrComponents, 0);
	if (data) {
		GLenum format;
		if (nrComponents == 1) format = GL_RED;
		else if (nrComponents == 3) format = GL_RGB;
		else if (nrComponents == 4) format = GL_RGBA;

		glBindTexture(GL_TEXTURE_2D, textureID);
		glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
		glGenerateMipmap(GL_TEXTURE_2D);

		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

		stbi_image_free(data);
	}
	else {
		printf("Texture failed to load: %s\n", path);
		stbi_image_free(data);
	}

	return textureID;
}

Mesh mesh_create(Vertex* vertices, int vcount, unsigned int* indices, int icount, Texture* textures, int tcount) {
	Mesh mesh = { 0 };

	mesh.vertices = (void*)malloc(vcount * sizeof(Vertex));
	assert(mesh.vertices);
	memcpy(mesh.vertices, vertices, vcount * sizeof(Vertex));
	mesh.vcount = vcount;
	mesh.indices = (void*)malloc(icount * sizeof(unsigned int));
	assert(mesh.indices);
	memcpy(mesh.indices, indices, icount * sizeof(unsigned int));
	mesh.icount = icount;
	if (textures) {
		mesh.textures = (void*)malloc(tcount * sizeof(Texture));
		assert(mesh.textures);
		memcpy(mesh.textures, textures, tcount * sizeof(Texture));
		mesh.tcount = tcount;
	}

	mesh_setup(&mesh);

	return mesh;
}

Mesh mesh_create_nocopy(Vertex* vertices, int vcount, unsigned int* indices, int icount, Texture* textures, int tcount) {
	Mesh mesh = { 0 };

	mesh.vertices = vertices;
	mesh.vcount = vcount;
	mesh.indices = indices;
	mesh.icount = icount;
	if (textures) {
		mesh.textures = textures;
		mesh.tcount = tcount;
	}

	mesh_setup(&mesh);

	return mesh;
}

void mesh_setup(Mesh* mesh) {
	glGenVertexArrays(1, &(mesh->VAO));
	glGenBuffers(1, &(mesh->VBO));
	glGenBuffers(1, &(mesh->EBO));

	glBindVertexArray(mesh->VAO);
	glBindBuffer(GL_ARRAY_BUFFER, mesh->VBO);

	glBufferData(GL_ARRAY_BUFFER, mesh->vcount * sizeof(Vertex), mesh->vertices, GL_STATIC_DRAW);

	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh->EBO);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, mesh->icount * sizeof(unsigned int), mesh->indices, GL_STATIC_DRAW);

	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, uv));

	glBindVertexArray(0);
}

Texture* loadMaterialTextures(Model *model, struct aiMaterial* mat, enum aiTextureType type, char* typeName, int* out_count) {
	Texture* textures = (Texture*)malloc(aiGetMaterialTextureCount(mat, type) * sizeof(Texture));
	assert(textures);

	for (unsigned int i = 0; i < aiGetMaterialTextureCount(mat, type); i++) {
		struct aiString str;
		aiGetMaterialTexture(mat, type, i, &str, 0, 0, 0, 0, 0, 0);
		bool skip = false;
		for (unsigned int j = 0; j < textures_loaded.size; j++) {
			Texture t = DARR_GET(textures_loaded, Texture, j);
			printf("texture %s %d\n", t.path, type);
			if (strcmp(t.path, str.data) == 0) {
				textures[i] = t;
				skip = true;
				break;
			}
		}

		if (!skip) {
			Texture t;
			t.id = TextureFromFile(str.data, model->dir, false);
			strcpy_s(t.type, 32, typeName);
			strcpy_s(t.path, 256, str.data);
			textures[i] = t;
			DARR_APPEND(textures_loaded, t);
		}
	}
	*out_count = aiGetMaterialTextureCount(mat, type);
	return textures;
}

Mesh processMesh(Model *model, struct aiMesh* mesh, const struct aiScene* scene) {
	Vertex* vertices = (Vertex*)malloc(mesh->mNumVertices * sizeof(Vertex));
	assert(vertices);
	int vcount = 0;
	
	Texture* textures = (Texture*)malloc(MAX_TEXTURES * sizeof(Texture));
	assert(textures);
	int tcount = 0;

	for (unsigned int i = 0; i < mesh->mNumVertices; i++) {
		Vertex v = { 0 };
		v.pos.x = mesh->mVertices[i].x;
		v.pos.y = mesh->mVertices[i].y;
		v.pos.z = mesh->mVertices[i].z;

		v.normal.x = mesh->mNormals[i].x;
		v.normal.y = mesh->mNormals[i].y;
		v.normal.z = mesh->mNormals[i].z;

		if (mesh->mTextureCoords[0]) {
			v.uv.x = mesh->mTextureCoords[0][i].x;
			v.uv.y = mesh->mTextureCoords[0][i].y;
		}

		vertices[vcount++] = v;
	}

	int icount = 0;

	for (unsigned int i = 0; i < mesh->mNumFaces; i++) {
		struct aiFace face = mesh->mFaces[i];
		for (unsigned int j = 0; j < face.mNumIndices; j++) {
			icount++;
		}
	}

	unsigned int* indices = (unsigned int*)malloc(icount * sizeof(unsigned int));
	assert(indices);

	int iter = 0;
	for (unsigned int i = 0; i < mesh->mNumFaces; i++) {
		struct aiFace face = mesh->mFaces[i];
		for (unsigned int j = 0; j < face.mNumIndices; j++) {
			indices[iter++] = face.mIndices[j];
		}
	}

	if (mesh->mMaterialIndex >= 0) {
		struct aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];
		int c = 0;
		Texture* diffuseMaps = loadMaterialTextures(model, material, aiTextureType_BASE_COLOR, "texture_albedo", &c);
		for (unsigned int i = 0; i < c; i++) {
			textures[tcount++] = diffuseMaps[i];
			printf("diffuseMaps %s %s\n", diffuseMaps[i].path, diffuseMaps[i].type);
		}
		Texture* specularMaps = loadMaterialTextures(model, material, aiTextureType_GLTF_METALLIC_ROUGHNESS, "texture_metallic", &c);
		for (unsigned int i = 0; i < c; i++) {
			textures[tcount++] = specularMaps[i];
			printf("specularMaps %s %s\n", specularMaps[i].path, specularMaps[i].type);
		}
	}

	return mesh_create_nocopy(vertices, vcount, indices, icount, textures, tcount);
}


void processNode(Model* model, struct aiNode* node, const struct aiScene* scene) {
	for (unsigned int i = 0; i < node->mNumMeshes; i++) {
		model->meshes[model->mesh_count++] = processMesh(model, scene->mMeshes[node->mMeshes[i]], scene);
	}
	for (unsigned int i = 0; i < node->mNumChildren; i++) {
		processNode(model, node->mChildren[i], scene);
	}
}

Model* model_load_from_file(char* name) {
	const struct aiScene* s = aiImportFile(name, aiProcess_Triangulate | aiProcess_FlipUVs);

	if (!s || s->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !s->mRootNode) {
		printf("[ASSIMP] Error loading %s:\n\t%s\n", name, aiGetErrorString());
		return 0;
	}

	Model* model = (Model*)calloc(1, sizeof(Model));
	assert(model);
	model->meshes = (Mesh*)calloc(1, sizeof(Mesh) * s->mNumMeshes);

	int lastSlash = -1;
	for (unsigned int i = 0; name[i] != '\0'; i++) {
		if (name[i] == '/') lastSlash = i;
	}
	assert(lastSlash != -1);

	model->dir = (char*)malloc(256 * sizeof(char));
	strncpy_s(model->dir, 256, name, lastSlash);

	processNode(model, s->mRootNode, s);

	printf("MODEL LOADED FROM FILE %s\n\tmeshcount: %d\n\tmesh0 vao: %d\n\tmesh0 vbo: %d\n\tmesh0 ebo: %d\n\tmesh0 vcount: %d\n\tmesh0 icount: %d\n\tmesh0 tcount: %d\n", name,
		model->mesh_count,
		model->meshes[0].VAO,
		model->meshes[0].VBO, model->meshes[0].EBO,
		model->meshes[0].vcount, model->meshes[0].icount, model->meshes[0].tcount);

	return model;
}

void mesh_draw(Mesh mesh, unsigned int shader) {
	unsigned int diffuseNr = 1;
	unsigned int specularNr = 1;
	unsigned int normalNr = 1;
	unsigned int heightNr = 1;

	for (unsigned int i = 0; i < mesh.tcount; i++) {
		glActiveTexture(GL_TEXTURE0 + i);

		int number;
		char name[256];
		strcpy_s(name, 256, mesh.textures[i].type);
		if (strcmp(name, "texture_albedo")) {
			number = diffuseNr;
			diffuseNr += 1;
		}
		else if (strcmp(name, "texture_metallic")) {
			number = specularNr;
			specularNr += 1;
		}
		else if (strcmp(name, "texture_normal")) {
			number = normalNr;
			normalNr += 1;
		}
		else if (strcmp(name, "texture_height")) {
			number = heightNr;
			heightNr += 1;
		}

		char n[256];
		sprintf_s(n, 256, "%s%d", name, number);
		glUniform1i(glGetUniformLocation(shader, n), i);
		glBindTexture(GL_TEXTURE_2D, mesh.textures[i].id);
	}

	//glUseProgram(shader);

	glBindVertexArray(mesh.VAO);
	glDrawElements(GL_TRIANGLES, (unsigned int)mesh.icount, GL_UNSIGNED_INT, 0);
	glBindVertexArray(0);

	//glActiveTexture(GL_TEXTURE0);
}

void model_draw(Model* model, unsigned int shader) {
	for (unsigned int i = 0; i < model->mesh_count; i++) {
		mesh_draw(model->meshes[i], shader);
	}
}

void init_model_globals() {
	textures_loaded = darr_alloc(sizeof(Texture), 16);
}
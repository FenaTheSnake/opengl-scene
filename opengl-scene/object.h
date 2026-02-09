#pragma once
#include "model.h"

typedef struct {
	Model* model;

	Vector3 position;
	Quaternion rotation;
	Vector3 scale;

} Object;
#include "dynarray.h"

#include <corecrt_malloc.h>
#include "memory.h"
#include <assert.h>

DArr darr_alloc(size_t elem_size, size_t initial_size) {
	DArr arr = { 0 };
	arr.elem_size = elem_size;
	arr.capacity = initial_size;

	arr.a = (void*)malloc(initial_size * elem_size);

	return arr;
}

void* darr_get(DArr* darr, size_t i) {
	assert(i < darr->size);
	return (void*)((size_t)darr->a + i * darr->elem_size);
}

void darr_append(DArr* darr, void* elem) {
	if (darr->size == darr->capacity) {
		darr->capacity *= 2;
		void* new_p = (void*)malloc(darr->capacity * darr->elem_size);
		assert(new_p);

		memcpy(new_p, darr->a, darr->size * darr->elem_size);
		free(darr->a);
		darr->a = new_p;
	}

	memcpy((void*)(((size_t)darr->a) + darr->size * darr->elem_size), elem, darr->elem_size);
	darr->size += 1;
}
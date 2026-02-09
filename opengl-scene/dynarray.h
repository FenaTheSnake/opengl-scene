#pragma once


//#if defined(_WIN64)
//typedef unsigned long long psize;
//#elif defined(_WIN32)
//typedef unsigned int psize;
//#else
//#error unsupported architecture
//#endif

#define DARR_GET(DARR, TYPE, i) (*(TYPE*)darr_get(&(DARR), i))
#define DARR_GETP(DARR, TYPE, i) ((TYPE*)darr_get(&(DARR), i))
#define DARR_APPEND(DARR, elem) darr_append(&(DARR), (void*) & elem)


// my dynamic array (verybad but it works ok?)
typedef struct {
	void* a;

	size_t elem_size;
	size_t capacity;
	size_t size;
} DArr;

DArr darr_alloc(size_t elem_size, size_t initial_size);
void* darr_get(DArr* darr, size_t i);
void darr_append(DArr* darr, void* elem);
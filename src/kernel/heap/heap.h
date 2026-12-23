#ifndef HEAP
#define HEAP

#include "types.h"
#include "system.h"

void *malloc(uint32_t size);
void *alligned_malloc(uint32_t size, uint32_t alignment);
void *realloc(void *ptr, uint32_t size);
void free(void *ptr);
void heap_init();

void heap_check_integrity(void);

// TODO эта функция + проверка кучи на целостность обходом
// mcritical
size_t heap_memory_get_size_left();

#endif
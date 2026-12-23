#include "_heap_seglists.h"
#include "_heap_blk.h"
#include "heap.h"

#include "ram.h"
#include "task.h"
#include "pow2.h"

// TODO mcritical дописать и протестировать

#define SEGLISTS_COUNT 30
list_node_t *_seglists_container[SEGLISTS_COUNT];

static seglists_t _seglists_inst;
seglists_t *seglists = &_seglists_inst;

static inline blk_t *void_blk_create_add(byte_t *start_addr, byte_t *end_addr)
{
    blk_t *void_blk = void_blk_create(start_addr, end_addr);
    seglists_add(seglists, void_blk, SEGLISTS_COUNT);
    return void_blk;
}

static inline void void_blk_erase_destroy(blk_t *void_blk)
{
    seglists_erase(seglists, void_blk, SEGLISTS_COUNT);
    blk_destroy(void_blk);
}

// объединение узла с соседними (по адресам) пустотными (если такие есть)
static inline void void_blk_try_merge(blk_t *void_blk)
{
    bool_t found = false;

    byte_t *new_start_addr = (byte_t *)void_blk;
    byte_t *new_end_addr = (byte_t *)blk_get_next(void_blk);

    blk_t *prev = blk_get_prev(void_blk);
    if (prev->signature == VOID_SIG)
    {
        found = true;
        seglists_erase(seglists, prev, SEGLISTS_COUNT);
        new_start_addr = (byte_t *)prev;
    }

    blk_t *next = blk_get_next(void_blk);
    if (next->signature == VOID_SIG)
    {
        found = true;
        seglists_erase(seglists, next, SEGLISTS_COUNT);
        new_end_addr = (byte_t *)blk_get_next(next);
    }

    if (found)
    {
        seglists_erase(seglists, void_blk, SEGLISTS_COUNT);
        void_blk_create_add(new_start_addr, new_end_addr);
    }
}

static inline blk_t *find_void_blk(size_t size)
{
    size_t id = id_of(size);
    if (unlikely(id >= SEGLISTS_COUNT))
        return NULL;

    //+1 чтобы любой блок подходил
    for (size_t i = id + 1; i < SEGLISTS_COUNT; ++i)
    {
        list_node_t *n = seglists->roots[i];
        if (n == NULL)
            continue;

        blk_t *void_blk = container_of(n, blk_t, node);

        ASSERT(void_blk->size >= size);

        return void_blk;
    }

    // если не нашлось больших то ищем где в теории могут быть (редко доходим сюда)
    list_node_t *n = seglists->roots[id];
    while (n != NULL)
    {
        blk_t *void_blk = container_of(n, blk_t, node);
        if (void_blk->size >= size)
            return void_blk;

        n = n->right;
    }

    return NULL;
}

static inline blk_t *alloc_from_void_blk(blk_t *void_blk, size_t size)
{
    ASSERT(void_blk->size >= size);

    byte_t *old_end = (byte_t *)blk_get_next(void_blk);
    byte_t *old_start = (byte_t *)void_blk;

    void_blk_erase_destroy(void_blk);

    // поместятся 2 блока с учетом служебных полей и правый имеет место внутри
    if (old_end - old_start >= size + blk_size_ttl(0) + blk_size_ttl(1))
    {
        byte_t *data_end = old_start + blk_size_ttl(size);
        data_blk_create(old_start, data_end);
        void_blk_create_add(data_end, old_end);
    }
    else
    {
        data_blk_create(old_start, old_end);
    }

    return (blk_t *)old_start;
}

void heap_init()
{
    seglists_init(seglists, _seglists_container, SEGLISTS_COUNT);

    byte_t *last_blk_addr = (byte_t *)KHEAP_END - blk_size_ttl(0);

    // заградительные вечные блоки
    data_blk_create((byte_t *)KHEAP_START, (byte_t *)KHEAP_START + blk_size_ttl(0));
    data_blk_create((byte_t *)last_blk_addr, (byte_t *)KHEAP_END);

    void_blk_create_add((byte_t *)KHEAP_START + blk_size_ttl(0), last_blk_addr);
}

void *malloc(size_t size)
{
    TASK_LOCKED_FUNCTION;

    if (unlikely(size == 0))
    {
        return NULL;
    }

    blk_t *void_blk = find_void_blk(size);
    if (void_blk == NULL)
        return NULL;

    blk_t *data_blk = alloc_from_void_blk(void_blk, size);

    return data_blk_get_ptr(data_blk);
}

void free(void *ptr)
{
    TASK_LOCKED_FUNCTION;

    if (unlikely(ptr == NULL))
        return;

    blk_t *data_blk = data_blk_of(ptr);

    if (unlikely(data_blk->signature != DATA_SIG))
    {
        if (data_blk->signature == VOID_SIG)
            PANIC("DOUBLE FREE");
        else
            PANIC("NO SIGNATURES FOUND");
    }

    byte_t *old_start = (byte_t *)data_blk;
    byte_t *old_end = (byte_t *)blk_get_next(data_blk);

    blk_destroy(data_blk);

    blk_t *void_blk = void_blk_create_add(old_start, old_end);
    void_blk_try_merge(void_blk);
}

void *realloc(void *ptr, size_t size)
{
    TASK_LOCKED_FUNCTION;

    if (ptr == NULL)
        return malloc(size);
    if (size == 0)
    {
        free(ptr);
        return NULL;
    }

    blk_t *data_blk = data_blk_of(ptr);

    // TODO пока работает лишь в сторону увеличения размера
    // это несоответствие стандартам С
    if (data_blk->size >= size)
    {
        return ptr;
    }

    blk_t *next_blk = blk_get_next(data_blk);

    if (next_blk->signature == DATA_SIG || data_blk->size + blk_size_ttl(next_blk->size) < size)
    {
        void *new_ptr = malloc(size);
        if (!new_ptr)
            return NULL;
        memcpy(new_ptr, ptr, data_blk->size);
        free(ptr);
        return new_ptr;
    }

    // next_blk->signature == VOID_SIG

    byte_t *new_start = (byte_t *)data_blk;
    byte_t *new_end = (byte_t *)blk_get_next(data_blk) + size - data_blk->size;

    byte_t *next_end = (byte_t *)blk_get_next(next_blk);

    blk_destroy(data_blk);
    seglists_erase(seglists, next_blk, SEGLISTS_COUNT);
    blk_destroy(next_blk);

    if (next_end - new_end > blk_size_ttl(1))
    {
        data_blk_create(new_start, new_end);
        void_blk_create_add(new_end, next_end);
    }
    else
    {
        data_blk_create(new_start, next_end);
    }

    return ptr;
}

void *alligned_malloc(size_t size, size_t alignment)
{
    TASK_LOCKED_FUNCTION;

    if (size == 0 || alignment == 0)
    {
        return NULL;
    }

    if (unlikely(!is_pow2(alignment)))
    {
        PANIC("BAD ALLIGNMENT");
    }

    byte_t *_ptr = malloc(size + alignment - 1);

    if (!_ptr)
    {
        return NULL;
    }

    // TODO это временное решение. нужно выделять пустотные блоки

    blk_t *data_blk = data_blk_of(_ptr);

    byte_t *new_start = (byte_t *)(((size_t)_ptr + alignment - 1) & ~(alignment - 1)) - sizeof(header_t);

    byte_t *new_end = (byte_t *)blk_get_next(data_blk);

    blk_t *prev = blk_get_prev(data_blk);

    blk_destroy(data_blk);
    if (prev->signature == VOID_SIG)
    {
        seglists_erase(seglists, prev, SEGLISTS_COUNT);
        blk_expand(prev, new_start);
        seglists_add(seglists, prev, SEGLISTS_COUNT);
    }
    else
    {
        blk_expand(prev, new_start);
    }

    blk_t *new_data_blk = data_blk_create(new_start, new_end);

    return data_blk_get_ptr(new_data_blk);
}

#include "konsole.h"
void heap_check_integrity(void)
{
    blk_t *i = (blk_t *)KHEAP_START;

    while ((byte_t *)i != (byte_t *)KHEAP_END)
    {
        blk_check(i);

        konsole_printf("sig: %x size: %d \n", i->signature, i->size);

        i = blk_get_next(i);
    }
}
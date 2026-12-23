// segregated lists for heap

#include "_heap_blk.h"
#include "list.h"
#include "pow2.h"

#include "container_of.h"

typedef struct
{
    list_node_t **roots;
} seglists_t;

static inline size_t id_of(size_t void_blk_size)
{
    return log2_ceil(void_blk_size);
}

static inline void seglists_init(seglists_t *this, list_node_t **container, size_t count)
{
    this->roots = container;

    for (size_t i = 0; i < count; ++i)
    {
        this->roots[i] = NULL;
    }
}

static inline void seglists_add(seglists_t *this, blk_t *void_blk, size_t count)
{
    size_t id = id_of(void_blk->size);
    ASSERT(id < count);
    list_add_begin(&this->roots[id_of(void_blk->size)], &void_blk->node);
}

static inline void seglists_erase(seglists_t *this, blk_t *void_blk, size_t count)
{
    size_t id = id_of(void_blk->size);
    ASSERT(id < count);
    list_erase(&this->roots[id_of(void_blk->size)], &void_blk->node);
}

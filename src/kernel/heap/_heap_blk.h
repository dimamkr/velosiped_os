#ifndef HEAP
#define HEAP

#include "types.h"
#include "system.h"
#include "list.h"

#define DATA_SIG 0x600DB10C
#define VOID_SIG 0xDEFEC8ED

typedef struct
{
    size_t signature;
    size_t size; // размер
    list_node_t node;
} header_t;

typedef struct
{
    size_t size;
    size_t signature;
} footer_t;

typedef header_t blk_t;

static inline footer_t *header_get_footer(header_t *this)
{
    return (footer_t *)((byte_t *)this + sizeof(header_t) + this->size);
}

static inline header_t *footer_get_header(footer_t *this)
{
    return (header_t *)((byte_t *)this - this->size - sizeof(header_t));
}

static void blk_check(blk_t *this)
{
    header_t *hdr = (header_t *)this;
    size_t hdr_sig = hdr->signature;
    ASSERT(hdr_sig == VOID_SIG || hdr_sig == DATA_SIG);

    footer_t *ftr = header_get_footer(hdr);
    ASSERT(ftr->signature == hdr_sig);
    ASSERT(hdr->size == ftr->size);
}

static inline void blk_destroy(blk_t *this)
{
    header_t *hdr = (header_t *)this;
    hdr->signature = 0x0;

    footer_t *ftr = header_get_footer(hdr);
    ftr->signature = 0x0;
}

static inline blk_t *blk_get_next(blk_t *this)
{
    return (blk_t *)((byte_t *)this + sizeof(header_t) + this->size + sizeof(footer_t));
}

static inline blk_t *blk_get_prev(blk_t *this)
{
    return (blk_t *)footer_get_header((footer_t *)((byte_t *)this - sizeof(footer_t)));
}

static inline size_t blk_size_ttl(size_t blk_size)
{
    return sizeof(header_t) + blk_size + sizeof(footer_t);
}

static inline void *data_blk_get_ptr(blk_t *data_blk)
{
    return (byte_t *)data_blk + sizeof(header_t);
}

static inline blk_t *data_blk_of(void *ptr)
{
    return (blk_t *)((byte_t *)ptr - sizeof(header_t));
}

// нужно убедиться что свободное место есть
static inline blk_t *data_blk_create(byte_t *start_addr, byte_t *end_addr)
{
    ASSERT(!(end_addr < start_addr || end_addr - start_addr < blk_size_ttl(0)));

    size_t size = end_addr - start_addr - blk_size_ttl(0);

    header_t *hdr = (header_t *)start_addr;
    hdr->signature = DATA_SIG;
    hdr->size = size;

    footer_t *ftr = header_get_footer(hdr);
    ftr->signature = DATA_SIG;
    ftr->size = size;

    return (blk_t *)start_addr;
}

// нужно убедиться что свободное место есть
static inline blk_t *void_blk_create(byte_t *start_addr, byte_t *end_addr)
{
    ASSERT(!(end_addr < start_addr || end_addr - start_addr < blk_size_ttl(0)));

    size_t size = end_addr - start_addr - blk_size_ttl(0);

    header_t *hdr = (header_t *)start_addr;
    hdr->signature = VOID_SIG;
    hdr->size = size;

    list_node_init(&hdr->node);

    footer_t *ftr = header_get_footer(hdr);
    ftr->signature = VOID_SIG;
    ftr->size = size;

    return (blk_t *)start_addr;
}

static inline void blk_expand(blk_t *this, byte_t *new_end)
{
    size_t new_size = new_end - (byte_t *)this - blk_size_ttl(0);
    ASSERT(this->size <= new_size);

    header_t *hdr = (header_t *)this;

    footer_t *ftr = header_get_footer(hdr);
    ftr->signature = 0x0;

    hdr->size = new_size;

    footer_t *new_ftr = header_get_footer(hdr);
    new_ftr->signature = hdr->signature;
    new_ftr->size = new_size;
}

#endif
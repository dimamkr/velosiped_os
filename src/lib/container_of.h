#ifndef CONTAINER_OF
#define CONTAINER_OF

#define container_of(cont_ptr, parent_type, cont_membr)                                            \
    ({                                                                                             \
        const typeof((((parent_type *)0)->cont_membr)) *__ptr_check = cont_ptr; /*проверка типов*/ \
        (parent_type *)((uint8_t *)__ptr_check - __builtin_offsetof(parent_type, cont_membr));     \
    })

#endif
#ifndef HASHMAP_H
#define HASHMAP_H

#include <stdint.h>
#include <stddef.h>

/* Open-addressing hash map: OSM node id (int64) -> compact graph index (int32).
 * Used so that graph arrays can be indexed 0..N-1 instead of by huge OSM ids. */
typedef struct {
    int64_t *keys;
    int32_t *vals;
    size_t   cap;    /* always a power of two */
    size_t   size;
} HashMap;

int     hm_init(HashMap *m, size_t initial_cap);
void    hm_free(HashMap *m);
/* Returns existing value for key, or inserts key with value `new_val` and returns it. */
int32_t hm_get_or_insert(HashMap *m, int64_t key, int32_t new_val);
/* Returns value or -1 if not found. */
int32_t hm_get(const HashMap *m, int64_t key);

#endif

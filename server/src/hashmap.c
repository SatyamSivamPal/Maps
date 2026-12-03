#include "hashmap.h"
#include <stdlib.h>

#define EMPTY_KEY INT64_MIN

static size_t hash64(int64_t k) {
    uint64_t x = (uint64_t)k;
    x ^= x >> 33; x *= 0xff51afd7ed558ccdULL;
    x ^= x >> 33; x *= 0xc4ceb9fe1a85ec53ULL;
    x ^= x >> 33;
    return (size_t)x;
}

static int alloc_table(HashMap *m, size_t cap) {
    m->keys = malloc(cap * sizeof *m->keys);
    m->vals = malloc(cap * sizeof *m->vals);
    if (!m->keys || !m->vals) { free(m->keys); free(m->vals); return -1; }
    for (size_t i = 0; i < cap; i++) m->keys[i] = EMPTY_KEY;
    m->cap = cap;
    m->size = 0;
    return 0;
}

int hm_init(HashMap *m, size_t initial_cap) {
    size_t cap = 1024;
    while (cap < initial_cap) cap <<= 1;
    return alloc_table(m, cap);
}

void hm_free(HashMap *m) {
    free(m->keys); free(m->vals);
    m->keys = NULL; m->vals = NULL; m->cap = m->size = 0;
}

static void insert_raw(HashMap *m, int64_t key, int32_t val) {
    size_t mask = m->cap - 1, i = hash64(key) & mask;
    while (m->keys[i] != EMPTY_KEY) i = (i + 1) & mask;
    m->keys[i] = key; m->vals[i] = val; m->size++;
}

static int grow(HashMap *m) {
    HashMap n;
    if (alloc_table(&n, m->cap * 2) != 0) return -1;
    for (size_t i = 0; i < m->cap; i++)
        if (m->keys[i] != EMPTY_KEY) insert_raw(&n, m->keys[i], m->vals[i]);
    hm_free(m);
    *m = n;
    return 0;
}

int32_t hm_get_or_insert(HashMap *m, int64_t key, int32_t new_val) {
    if ((m->size + 1) * 10 > m->cap * 7)           /* keep load factor < 0.7 */
        if (grow(m) != 0) return -1;
    size_t mask = m->cap - 1, i = hash64(key) & mask;
    while (m->keys[i] != EMPTY_KEY) {
        if (m->keys[i] == key) return m->vals[i];
        i = (i + 1) & mask;
    }
    m->keys[i] = key; m->vals[i] = new_val; m->size++;
    return new_val;
}

int32_t hm_get(const HashMap *m, int64_t key) {
    size_t mask = m->cap - 1, i = hash64(key) & mask;
    while (m->keys[i] != EMPTY_KEY) {
        if (m->keys[i] == key) return m->vals[i];
        i = (i + 1) & mask;
    }
    return -1;
}

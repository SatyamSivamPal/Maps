#include "dijkstra.h"
#include <math.h>
#include <stdlib.h>

/* Binary min-heap with lazy deletion (stale entries are skipped on pop). */
typedef struct { double d; int32_t v; } HeapItem;
typedef struct { HeapItem *a; size_t n, cap; } Heap;

static int heap_push(Heap *h, double d, int32_t v) {
    if (h->n == h->cap) {
        size_t nc = h->cap ? h->cap * 2 : 1024;
        HeapItem *p = realloc(h->a, nc * sizeof *p);
        if (!p) return -1;
        h->a = p; h->cap = nc;
    }
    size_t i = h->n++;
    while (i > 0) {
        size_t parent = (i - 1) / 2;
        if (h->a[parent].d <= d) break;
        h->a[i] = h->a[parent];
        i = parent;
    }
    h->a[i] = (HeapItem){d, v};
    return 0;
}

static HeapItem heap_pop(Heap *h) {
    HeapItem top = h->a[0], last = h->a[--h->n];
    size_t i = 0;
    for (;;) {
        size_t l = 2 * i + 1, r = l + 1, m = i;
        double md = last.d;
        if (l < h->n && h->a[l].d < md) { m = l; md = h->a[l].d; }
        if (r < h->n && h->a[r].d < md) { m = r; }
        if (m == i) break;
        h->a[i] = h->a[m];
        i = m;
    }
    if (h->n) h->a[i] = last;
    return top;
}

int dijkstra_route(const Graph *g, int32_t src, int32_t dst, Route *out) {
    *out = (Route){.distance_m = -1.0};
    int32_t n = g->num_nodes;
    if (src < 0 || dst < 0 || src >= n || dst >= n) return -1;

    double  *dist = malloc((size_t)n * sizeof *dist);
    int32_t *prev = malloc((size_t)n * sizeof *prev);
    Heap h = {0};
    int ret = -1;
    if (!dist || !prev) goto done;
    for (int32_t i = 0; i < n; i++) { dist[i] = INFINITY; prev[i] = -1; }

    dist[src] = 0.0;
    if (heap_push(&h, 0.0, src)) goto done;

    while (h.n) {
        HeapItem it = heap_pop(&h);
        if (it.d > dist[it.v]) continue;   /* stale */
        if (it.v == dst) break;            /* target settled: done early */
        for (int64_t e = g->adj_off[it.v]; e < g->adj_off[it.v + 1]; e++) {
            int32_t to = g->adj_to[e];
            double nd = it.d + g->adj_w[e];
            if (nd < dist[to]) {
                dist[to] = nd;
                prev[to] = it.v;
                if (heap_push(&h, nd, to)) goto done;
            }
        }
    }

    ret = 0;
    if (isinf(dist[dst])) goto done;       /* unreachable */

    int32_t len = 0;
    for (int32_t v = dst; v != -1; v = prev[v]) len++;
    out->nodes = malloc((size_t)len * sizeof *out->nodes);
    if (!out->nodes) { ret = -1; goto done; }
    int32_t i = len;
    for (int32_t v = dst; v != -1; v = prev[v]) out->nodes[--i] = v;
    out->length = len;
    out->distance_m = dist[dst];

done:
    free(dist); free(prev); free(h.a);
    return ret;
}

void route_free(Route *r) {
    free(r->nodes);
    *r = (Route){.distance_m = -1.0};
}

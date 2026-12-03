/*
 * Streaming OSM PBF -> road graph, using the readosm C library.
 *
 * readosm decodes the PBF one fileblock at a time and hands every
 * node/way to a callback, so the file is never loaded into memory whole.
 *
 * Because a way only stores node *ids* (no coordinates), we do two passes:
 *   Pass 1: ways only  -> keep routable highways, assign each used node a
 *                         compact index, remember edges (u_idx, v_idx, dir).
 *   Pass 2: nodes only -> store lat/lon for the nodes we marked in pass 1.
 * Then edge weights (haversine meters) are computed and a CSR graph is built.
 */
#include "osm_parser.h"
#include "hashmap.h"

#include <readosm.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { int32_t u, v; } RawEdge;

typedef struct {
    HashMap  ids;        /* OSM node id -> index */
    int64_t *osm_id;     /* index -> OSM node id */
    size_t   osm_id_cap;
    RawEdge *edges;
    size_t   n_edges, edges_cap;
    double  *lat, *lon;
    int32_t  nodes_found;
    int      oom;
} BuildCtx;

/* Road types a car can drive on. Edit this list for walking/cycling profiles. */
static const char *ROUTABLE[] = {
    "motorway", "motorway_link", "trunk", "trunk_link", "primary", "primary_link",
    "secondary", "secondary_link", "tertiary", "tertiary_link", "unclassified",
    "residential", "living_street", "service", "road", NULL
};

static int is_routable(const char *hw) {
    for (int i = 0; ROUTABLE[i]; i++)
        if (strcmp(hw, ROUTABLE[i]) == 0) return 1;
    return 0;
}

static int32_t node_index(BuildCtx *c, int64_t osm_id) {
    int32_t next = (int32_t)c->ids.size;
    int32_t idx = hm_get_or_insert(&c->ids, osm_id, next);
    if (idx < 0) { c->oom = 1; return -1; }
    if (idx == next) {                         /* newly inserted */
        if ((size_t)next >= c->osm_id_cap) {
            size_t nc = c->osm_id_cap ? c->osm_id_cap * 2 : 1 << 16;
            int64_t *p = realloc(c->osm_id, nc * sizeof *p);
            if (!p) { c->oom = 1; return -1; }
            c->osm_id = p; c->osm_id_cap = nc;
        }
        c->osm_id[next] = osm_id;
    }
    return idx;
}

static int push_edge(BuildCtx *c, int32_t u, int32_t v) {
    if (c->n_edges == c->edges_cap) {
        size_t nc = c->edges_cap ? c->edges_cap * 2 : 1 << 16;
        RawEdge *p = realloc(c->edges, nc * sizeof *p);
        if (!p) { c->oom = 1; return -1; }
        c->edges = p; c->edges_cap = nc;
    }
    c->edges[c->n_edges++] = (RawEdge){u, v};
    return 0;
}

/* ---------- Pass 1: ways ---------- */
static int on_way(const void *user, const readosm_way *way) {
    BuildCtx *c = (BuildCtx *)user;
    const char *highway = NULL, *oneway = NULL, *junction = NULL;

    for (int i = 0; i < way->tag_count; i++) {
        const readosm_tag *t = &way->tags[i];
        if      (strcmp(t->key, "highway")  == 0) highway  = t->value;
        else if (strcmp(t->key, "oneway")   == 0) oneway   = t->value;
        else if (strcmp(t->key, "junction") == 0) junction = t->value;
    }
    if (!highway || !is_routable(highway) || way->node_ref_count < 2)
        return READOSM_OK;

    /* direction: 0 = both, 1 = forward only, -1 = backward only */
    int dir = 0;
    if (oneway) {
        if (!strcmp(oneway, "yes") || !strcmp(oneway, "1") || !strcmp(oneway, "true")) dir = 1;
        else if (!strcmp(oneway, "-1") || !strcmp(oneway, "reverse"))               dir = -1;
    } else if (!strcmp(highway, "motorway") ||
               (junction && (!strcmp(junction, "roundabout") || !strcmp(junction, "circular")))) {
        dir = 1;
    }

    int32_t prev = node_index(c, way->node_refs[0]);
    for (int i = 1; i < way->node_ref_count; i++) {
        int32_t cur = node_index(c, way->node_refs[i]);
        if (prev < 0 || cur < 0) return READOSM_ABORT;
        if (dir >= 0 && push_edge(c, prev, cur)) return READOSM_ABORT;
        if (dir <= 0 && push_edge(c, cur, prev)) return READOSM_ABORT;
        prev = cur;
    }
    return READOSM_OK;
}

/* ---------- Pass 2: nodes ---------- */
static int on_node(const void *user, const readosm_node *node) {
    BuildCtx *c = (BuildCtx *)user;
    int32_t idx = hm_get(&c->ids, node->id);
    if (idx >= 0) {
        c->lat[idx] = node->latitude;
        c->lon[idx] = node->longitude;
        c->nodes_found++;
    }
    return READOSM_OK;
}

static int run_pass(const char *path, BuildCtx *c,
                    readosm_node_callback nf, readosm_way_callback wf) {
    const void *h = NULL;
    int rc = readosm_open(path, &h);
    if (rc != READOSM_OK) {
        fprintf(stderr, "readosm_open('%s') failed: %d\n", path, rc);
        readosm_close(h);
        return -1;
    }
    rc = readosm_parse(h, c, nf, wf, NULL);
    readosm_close(h);
    if (rc != READOSM_OK || c->oom) {
        fprintf(stderr, "readosm_parse failed: %d%s\n", rc, c->oom ? " (out of memory)" : "");
        return -1;
    }
    return 0;
}

int osm_build_graph(const char *path, Graph *g) {
    BuildCtx c = {0};
    int ret = -1;
    if (hm_init(&c.ids, 1 << 20) != 0) return -1;

    fprintf(stderr, "[pass 1] reading ways...\n");
    if (run_pass(path, &c, NULL, on_way) != 0) goto done;
    int32_t n = (int32_t)c.ids.size;
    fprintf(stderr, "[pass 1] %d road nodes, %zu directed edges\n", n, c.n_edges);

    c.lat = malloc((size_t)n * sizeof *c.lat);
    c.lon = malloc((size_t)n * sizeof *c.lon);
    if (n && (!c.lat || !c.lon)) goto done;

    fprintf(stderr, "[pass 2] reading node coordinates...\n");
    if (run_pass(path, &c, on_node, NULL) != 0) goto done;
    if (c.nodes_found != n)
        fprintf(stderr, "[pass 2] warning: %d of %d nodes missing coordinates\n",
                n - c.nodes_found, n);

    /* ---------- build CSR ---------- */
    g->num_nodes = n;
    g->num_edges = (int64_t)c.n_edges;
    g->adj_off = calloc((size_t)n + 1, sizeof *g->adj_off);
    g->adj_to  = malloc(c.n_edges * sizeof *g->adj_to);
    g->adj_w   = malloc(c.n_edges * sizeof *g->adj_w);
    if (!g->adj_off || (c.n_edges && (!g->adj_to || !g->adj_w))) goto done;

    for (size_t e = 0; e < c.n_edges; e++) g->adj_off[c.edges[e].u + 1]++;
    for (int32_t i = 0; i < n; i++) g->adj_off[i + 1] += g->adj_off[i];

    int64_t *fill = malloc(((size_t)n + 1) * sizeof *fill);
    if (!fill) goto done;
    memcpy(fill, g->adj_off, ((size_t)n + 1) * sizeof *fill);
    for (size_t e = 0; e < c.n_edges; e++) {
        int32_t u = c.edges[e].u, v = c.edges[e].v;
        int64_t pos = fill[u]++;
        g->adj_to[pos] = v;
        g->adj_w[pos]  = (float)haversine_m(c.lat[u], c.lon[u], c.lat[v], c.lon[v]);
    }
    free(fill);

    g->osm_id = c.osm_id; c.osm_id = NULL;
    g->lat = c.lat;       c.lat = NULL;
    g->lon = c.lon;       c.lon = NULL;
    ret = 0;

done:
    if (ret != 0) graph_free(g);
    hm_free(&c.ids);
    free(c.osm_id); free(c.edges); free(c.lat); free(c.lon);
    return ret;
}

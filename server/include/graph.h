#ifndef GRAPH_H
#define GRAPH_H

#include <stdint.h>

/* Road graph in CSR (compressed sparse row) form.
 * Edges of node u are adj_to[adj_off[u] .. adj_off[u+1]-1]. */
typedef struct {
    int32_t  num_nodes;
    int64_t  num_edges;
    int64_t *osm_id;   /* [num_nodes] original OSM node id   */
    double  *lat;      /* [num_nodes]                         */
    double  *lon;      /* [num_nodes]                         */
    int64_t *adj_off;  /* [num_nodes + 1]                     */
    int32_t *adj_to;   /* [num_edges] target node index       */
    float   *adj_w;    /* [num_edges] length in meters        */
} Graph;

void    graph_free(Graph *g);
double  haversine_m(double lat1, double lon1, double lat2, double lon2);
/* Index of the graph node closest to (lat, lon), or -1 if graph is empty. */
int32_t graph_nearest_node(const Graph *g, double lat, double lon);

#endif

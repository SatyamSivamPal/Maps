#include "graph.h"
#include <math.h>
#include <stdlib.h>

#define EARTH_RADIUS_M 6371000.0
#define DEG2RAD(d) ((d) * M_PI / 180.0)

double haversine_m(double lat1, double lon1, double lat2, double lon2) {
    double dlat = DEG2RAD(lat2 - lat1), dlon = DEG2RAD(lon2 - lon1);
    double a = sin(dlat / 2) * sin(dlat / 2) +
               cos(DEG2RAD(lat1)) * cos(DEG2RAD(lat2)) * sin(dlon / 2) * sin(dlon / 2);
    return 2.0 * EARTH_RADIUS_M * atan2(sqrt(a), sqrt(1.0 - a));
}

int32_t graph_nearest_node(const Graph *g, double lat, double lon) {
    int32_t best = -1;
    double best_d = INFINITY;
    for (int32_t i = 0; i < g->num_nodes; i++) {
        if (g->adj_off[i] == g->adj_off[i + 1]) continue; /* skip nodes with no exits */
        double d = haversine_m(lat, lon, g->lat[i], g->lon[i]);
        if (d < best_d) { best_d = d; best = i; }
    }
    return best;
}

void graph_free(Graph *g) {
    free(g->osm_id); free(g->lat); free(g->lon);
    free(g->adj_off); free(g->adj_to); free(g->adj_w);
    *g = (Graph){0};
}

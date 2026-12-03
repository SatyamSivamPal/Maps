#include "osm_parser.h"
#include "dijkstra.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    if (argc != 6) {
        fprintf(stderr, "usage: %s <map.osm.pbf> <src_lat> <src_lon> <dst_lat> <dst_lon>\n", argv[0]);
        return 1;
    }
    double slat = atof(argv[2]), slon = atof(argv[3]);
    double dlat = atof(argv[4]), dlon = atof(argv[5]);

    Graph g = {0};
    if (osm_build_graph(argv[1], &g) != 0) return 1;

    int32_t src = graph_nearest_node(&g, slat, slon);
    int32_t dst = graph_nearest_node(&g, dlat, dlon);
    if (src < 0 || dst < 0) { fprintf(stderr, "graph is empty\n"); graph_free(&g); return 1; }

    Route r;
    if (dijkstra_route(&g, src, dst, &r) != 0) { graph_free(&g); return 1; }

    /* JSON output so the client can draw the route directly */
    if (r.distance_m < 0) {
        printf("{\"found\":false}\n");
    } else {
        printf("{\"found\":true,\"distance_m\":%.1f,\"path\":[", r.distance_m);
        for (int32_t i = 0; i < r.length; i++)
            printf("%s[%.7f,%.7f]", i ? "," : "", g.lat[r.nodes[i]], g.lon[r.nodes[i]]);
        printf("]}\n");
    }

    route_free(&r);
    graph_free(&g);
    return 0;
}

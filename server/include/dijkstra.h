#ifndef DIJKSTRA_H
#define DIJKSTRA_H

#include "graph.h"

typedef struct {
    double   distance_m;  /* < 0 if no route */
    int32_t *nodes;       /* path node indices, source..target */
    int32_t  length;
} Route;

int  dijkstra_route(const Graph *g, int32_t src, int32_t dst, Route *out);
void route_free(Route *r);

#endif

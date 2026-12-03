#ifndef OSM_PARSER_H
#define OSM_PARSER_H

#include "graph.h"

/* Streams an .osm.pbf file (block by block, never loading it whole)
 * and builds a routable road graph. Returns 0 on success. */
int osm_build_graph(const char *pbf_path, Graph *out);

#endif

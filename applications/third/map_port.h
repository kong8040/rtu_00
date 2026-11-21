
#ifndef _MAP_PORT_H_
#define _MAP_PORT_H_

#include "hashmap.h"

int put_data_to_map(map_t *map, char *key, void *data);
int get_data_from_map(map_t *map, char *key, void *data);
void init_map(map_t *map);

#endif
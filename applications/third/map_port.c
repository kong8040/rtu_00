
#include <stdio.h>

#include "hashmap.h"

#define MAX_MAP_NUM 512

int put_data_to_map(map_t *map, char *key, void *data)
{
    if(map == NULL || key == NULL || data == NULL)
    {
        return -1;
    }
    int ret = hashmap_get(*map, key, data);
    if(ret == MAP_OK)
    {
        return -2;
    }

    int len = hashmap_length(*map);
    if(len > MAX_MAP_NUM) return -3;
    hashmap_put(*map, key, data);
    return 0;
}

int get_data_from_map(map_t *map, char *key, void *data)
{
    if(map == NULL || key == NULL || data == NULL)
    {
        return -1;
    }
    int ret = hashmap_get(*map, key, data);
    if(ret != MAP_OK) return -2;

    return 0;
}

void init_map(map_t *map)
{
    map = hashmap_new();
}
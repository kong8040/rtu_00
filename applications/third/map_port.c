
#include <stdio.h>

#include "hashmap.h"

#define MAX_MAP_NUM 512

/* hashmap_put keeps the key pointer, it does not copy the string.
 * The key must stay valid for as long as it is in the map. */
int put_data_to_map(map_t *map, char *key, void *data)
{
    any_t old;

    if(map == NULL || *map == NULL || key == NULL || data == NULL)
    {
        return -1;
    }
    if(hashmap_get(*map, key, &old) == MAP_OK)
    {
        return -2;
    }

    if(hashmap_length(*map) >= MAX_MAP_NUM) return -3;
    if(hashmap_put(*map, key, data) != MAP_OK) return -4;
    return 0;
}

/* data is an any_t *, the stored pointer is written to it */
int get_data_from_map(map_t *map, char *key, void *data)
{
    if(map == NULL || *map == NULL || key == NULL || data == NULL)
    {
        return -1;
    }
    int ret = hashmap_get(*map, key, data);
    if(ret != MAP_OK) return -2;

    return 0;
}

void init_map(map_t *map)
{
    if(map == NULL) return;
    *map = hashmap_new();
}


#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "third/hashmap.h"
#include "sys/mutex.h"
#include "data.h"
#include "data_pool.h"

#define MAX_POOL_NUM 512
static map_t pool;

int get_hash_item(char *key, void **item)
{
    if(key == NULL)
    {
        return -1;
    }
    int ret = hashmap_get(pool, key, item);
    if(ret != MAP_OK) return -2;
    return 0;
}
int insert_data_to_pool(char *key, data_t *data)
{
    int len = hashmap_length(pool);
    if(len > MAX_POOL_NUM) return -1;

    take_mutex(DATA_POOL_MUTEX);
    hashmap_put(pool, key, data);
    release_mutex(DATA_POOL_MUTEX);

    return 0;
}
int set_data_to_pool(char *key, data_t *data)
{
    if(key == NULL || data == NULL)
    {
        return -1;
    }
    data_t *item;
    int ret = hashmap_get(pool, key, (void*)&item);
    if(ret != MAP_OK)
    {
        return -2;
    }

    data->type = item->type;
    //set
    take_mutex(DATA_POOL_MUTEX);
    item->status = data->status;
    if(data->status > 0)
    {
        if(item->type == STRING_TYPE)
        {
            strcpy( (void*)item->s_data.str, (void*)data->s_data.str);
        }
        else 
        {
            memcpy((void*)&item->n_data, (void*)&data->n_data, sizeof(numerical_data_t));
        }
    }
    time(&item->time);
    release_mutex(DATA_POOL_MUTEX);
    return 0;
}
int get_data_from_pool(char *key, data_t *data)
{
    if(key == NULL || data == NULL)
    {
        return -1;
    }

    data_t *item; 
    take_mutex(DATA_POOL_MUTEX);
    int ret = hashmap_get(pool, key, (void*)&item);
    memcpy(data, item, sizeof(data_t));
    release_mutex(DATA_POOL_MUTEX);

    if(ret != MAP_OK) return -2;
    return 0;
}

void init_data_pool()
{
    pool = hashmap_new();
    init_mutex(DATA_POOL_MUTEX);
}

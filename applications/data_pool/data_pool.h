
#ifndef _DATA_POOL_H_
#define _DATA_POOL_H_

#include "data.h"

int get_hash_item(char *key, void **item);
int insert_data_to_pool(char *key, data_t *data);
int set_data_to_pool(char *key, data_t *data);
int get_data_from_pool(char *key, data_t *data);
void init_data_pool();

#endif
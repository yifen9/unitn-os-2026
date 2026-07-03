#ifndef RST_RESOURCES_H
#define RST_RESOURCES_H

#include "model.h"

int resources_load(resource_pool_t *pool, const char *path);
void resources_destroy(resource_pool_t *pool);
int resource_index_by_name(const resource_pool_t *pool, const char *name);

int pool_try_acquire(restaurant_t *world, const dish_t *dish);
void pool_release(restaurant_t *world, const dish_t *dish);
int pool_mark_cleaning(restaurant_t *world, int resource_index);
void pool_finish_cleaning(restaurant_t *world, int resource_index);
long dirty_penalty(int streak, int clean_time);

#endif

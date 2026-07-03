#ifndef RST_COOK_H
#define RST_COOK_H

#include "model.h"

int cook_init(cook_t *cook, restaurant_t *world, int id, uint64_t seed);
void cook_destroy(cook_t *cook);
int cook_enqueue(cook_t *cook, int customer_id, int dish_index, long dish_time);
long cook_workload(cook_t *cook);
void cook_request_stop(cook_t *cook);
void *cook_main(void *arg);

#endif

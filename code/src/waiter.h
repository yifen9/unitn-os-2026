#ifndef RST_WAITER_H
#define RST_WAITER_H

#include "model.h"

void waiter_init(waiter_t *waiter, restaurant_t *world, int id, uint64_t seed);
void *waiter_main(void *arg);

#endif

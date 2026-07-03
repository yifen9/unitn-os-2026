#ifndef RST_CUSTOMER_H
#define RST_CUSTOMER_H

#include "model.h"

int customer_init(customer_t *customer, restaurant_t *world, int id, uint64_t seed);
void customer_destroy(customer_t *customer);
void *customer_main(void *arg);

#endif

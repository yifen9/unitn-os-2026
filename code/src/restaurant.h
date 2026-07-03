#ifndef RST_RESTAURANT_H
#define RST_RESTAURANT_H

#include "model.h"

enum { WAITER_SHUTDOWN = 0, WAITER_SERVE = 1, WAITER_SCHEDULE = 2, WAITER_IDLE = 3 };

int restaurant_init(restaurant_t *world, const config_t *cfg);
void restaurant_destroy(restaurant_t *world);

void sim_sleep(const restaurant_t *world, long minutes);
uint64_t derive_seed(restaurant_t *world);

void restaurant_customer_started(restaurant_t *world);
void restaurant_customer_finished(restaurant_t *world, int left_unserved);

void restaurant_submit_order(restaurant_t *world, int customer_id);
void restaurant_report_done(restaurant_t *world, int customer_id);
int restaurant_waiter_wait(restaurant_t *world, int *customer_out);

void restaurant_request_shutdown(restaurant_t *world);
int restaurant_is_shutting_down(restaurant_t *world);

void restaurant_print_summary(restaurant_t *world);
void restaurant_dump_status(restaurant_t *world);

#endif

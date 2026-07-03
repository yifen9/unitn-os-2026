#include "customer.h"
#include "errors.h"
#include "restaurant.h"
#include "score.h"
#include "scoring.h"

#include <stdio.h>

int customer_init(customer_t *customer, restaurant_t *world, int id, uint64_t seed)
{
    customer->id = id;
    customer->world = world;
    rng_seed(&customer->rng, seed);

    customer->order_size = rng_between(&customer->rng, 1, RST_MAX_ORDER);
    customer->total_price = 0;
    customer->total_time = 0;
    for (int i = 0; i < customer->order_size; i++) {
        int dish_index = (int)rng_below(&customer->rng, (uint32_t)world->menu.count);
        customer->dishes[i] = dish_index;
        customer->total_price += world->menu.items[dish_index].price;
        customer->total_time += world->menu.items[dish_index].time;
    }

    customer->patience_budget =
        (long)customer->total_time + rng_between(&customer->rng, 1, RST_PATIENCE_SLACK);
    customer->patience = customer->patience_budget;
    customer->elapsed = 0;
    customer->served_count = 0;
    customer->served = 0;
    customer->left = 0;
    pthread_mutex_init(&customer->lock, NULL);
    pthread_cond_init(&customer->changed, NULL);

    printf("[order] id=%d price=%d time=%d patience=%ld dishes=", customer->id,
           customer->total_price, customer->total_time, customer->patience_budget);
    for (int i = 0; i < customer->order_size; i++) {
        printf("%s%d", i == 0 ? "" : ";", customer->dishes[i]);
    }
    printf("\n");
    fflush(stdout);
    return RST_OK;
}

void customer_destroy(customer_t *customer)
{
    pthread_mutex_destroy(&customer->lock);
    pthread_cond_destroy(&customer->changed);
}

void *customer_main(void *arg)
{
    customer_t *c = (customer_t *)arg;
    restaurant_t *world = c->world;

    restaurant_submit_order(world, c->id);

    long deadline = 2 * c->patience_budget;
    pthread_mutex_lock(&c->lock);
    while (!c->served && c->patience > 0 && c->elapsed < deadline) {
        pthread_mutex_unlock(&c->lock);
        sim_sleep(world, 1);
        pthread_mutex_lock(&c->lock);
        c->patience -= 1;
        c->elapsed += 1;
    }
    int served = c->served;
    long time_to_serve = c->elapsed;
    int served_count = c->served_count;
    if (!served) {
        c->left = 1;
    }
    pthread_mutex_unlock(&c->lock);

    if (served) {
        score_add(&world->score,
                  served_contribution(c->total_price, time_to_serve, c->patience_budget));
    } else {
        score_add(&world->score, -leave_penalty(c->total_price, c->patience_budget, served_count));
    }

    restaurant_customer_finished(world, served ? 0 : 1);
    return NULL;
}

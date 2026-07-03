#include "waiter.h"
#include "cook.h"
#include "restaurant.h"

void waiter_init(waiter_t *waiter, restaurant_t *world, int id, uint64_t seed)
{
    waiter->id = id;
    waiter->world = world;
    rng_seed(&waiter->rng, seed);
}

static int pick_cook(restaurant_t *world)
{
    int best = 0;
    long best_load = cook_workload(&world->cooks[0]);
    for (int i = 1; i < world->cook_count; i++) {
        long load = cook_workload(&world->cooks[i]);
        if (load < best_load) {
            best_load = load;
            best = i;
        }
    }
    return best;
}

static void schedule_order(waiter_t *waiter, int customer_id)
{
    restaurant_t *world = waiter->world;
    customer_t *c = world->customers[customer_id];
    for (int i = 0; i < c->order_size; i++) {
        int dish_index = c->dishes[i];
        long dish_time = world->menu.items[dish_index].time;
        int target = pick_cook(world);
        cook_enqueue(&world->cooks[target], customer_id, dish_index, dish_time);
    }
}

static void serve_done(waiter_t *waiter, int customer_id)
{
    restaurant_t *world = waiter->world;
    customer_t *c = world->customers[customer_id];
    pthread_mutex_lock(&c->lock);
    if (!c->served && !c->left) {
        c->served_count++;
        if (c->served_count >= c->order_size) {
            c->served = 1;
        }
        pthread_cond_signal(&c->changed);
    }
    pthread_mutex_unlock(&c->lock);
}

static void entertain(waiter_t *waiter)
{
    restaurant_t *world = waiter->world;
    pthread_mutex_lock(&world->stat_lock);
    int spawned = world->spawned;
    pthread_mutex_unlock(&world->stat_lock);
    if (spawned == 0) {
        return;
    }
    int target = (int)rng_below(&waiter->rng, (uint32_t)spawned);
    customer_t *c = world->customers[target];
    if (c == NULL) {
        return;
    }
    pthread_mutex_lock(&c->lock);
    if (!c->served && !c->left && rng_unit(&waiter->rng) < RST_ENTERTAIN_PROB) {
        int swing = rng_between(&waiter->rng, -RST_ENTERTAIN_SWING, RST_ENTERTAIN_SWING);
        c->patience += swing;
        pthread_cond_signal(&c->changed);
    }
    pthread_mutex_unlock(&c->lock);
}

void *waiter_main(void *arg)
{
    waiter_t *waiter = (waiter_t *)arg;
    restaurant_t *world = waiter->world;
    while (!restaurant_is_shutting_down(world)) {
        int customer_id = -1;
        int action = restaurant_waiter_wait(world, &customer_id);
        if (action == WAITER_SERVE) {
            serve_done(waiter, customer_id);
        } else if (action == WAITER_SCHEDULE) {
            schedule_order(waiter, customer_id);
        } else {
            entertain(waiter);
        }
    }
    return NULL;
}

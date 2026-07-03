#include "cook.h"
#include "errors.h"
#include "resources.h"
#include "restaurant.h"

#include <stdlib.h>
#include <time.h>

int cook_init(cook_t *cook, restaurant_t *world, int id, uint64_t seed)
{
    cook->id = id;
    cook->world = world;
    rng_seed(&cook->rng, seed);
    cook->qcap = world->cfg.total_customers * RST_MAX_ORDER + 1;
    cook->queue = calloc((size_t)cook->qcap, sizeof(assignment_t));
    if (cook->queue == NULL) {
        return RST_ALLOC_FAILURE;
    }
    cook->qhead = 0;
    cook->qtail = 0;
    cook->qcount = 0;
    cook->queue_time = 0;
    cook->stop = 0;
    pthread_mutex_init(&cook->lock, NULL);
    pthread_cond_init(&cook->work, NULL);
    return RST_OK;
}

void cook_destroy(cook_t *cook)
{
    free(cook->queue);
    cook->queue = NULL;
    pthread_mutex_destroy(&cook->lock);
    pthread_cond_destroy(&cook->work);
}

int cook_enqueue(cook_t *cook, int customer_id, int dish_index, long dish_time)
{
    pthread_mutex_lock(&cook->lock);
    if (cook->qcount == cook->qcap) {
        pthread_mutex_unlock(&cook->lock);
        return RST_RESOURCE_UNAVAILABLE;
    }
    cook->queue[cook->qtail].customer_id = customer_id;
    cook->queue[cook->qtail].dish_index = dish_index;
    cook->qtail = (cook->qtail + 1) % cook->qcap;
    cook->qcount++;
    cook->queue_time += dish_time;
    pthread_cond_signal(&cook->work);
    pthread_mutex_unlock(&cook->lock);
    return RST_OK;
}

long cook_workload(cook_t *cook)
{
    pthread_mutex_lock(&cook->lock);
    long workload = cook->queue_time;
    pthread_mutex_unlock(&cook->lock);
    return workload;
}

void cook_request_stop(cook_t *cook)
{
    pthread_mutex_lock(&cook->lock);
    cook->stop = 1;
    pthread_cond_broadcast(&cook->work);
    pthread_mutex_unlock(&cook->lock);
}

static int cook_stopped(cook_t *cook)
{
    pthread_mutex_lock(&cook->lock);
    int stop = cook->stop;
    pthread_mutex_unlock(&cook->lock);
    return stop;
}

static int cook_peek(cook_t *cook, assignment_t *out)
{
    pthread_mutex_lock(&cook->lock);
    while (cook->qcount == 0 && !cook->stop) {
        pthread_cond_wait(&cook->work, &cook->lock);
    }
    if (cook->stop) {
        pthread_mutex_unlock(&cook->lock);
        return 0;
    }
    *out = cook->queue[cook->qhead];
    pthread_mutex_unlock(&cook->lock);
    return 1;
}

static void cook_pop(cook_t *cook, long dish_time)
{
    pthread_mutex_lock(&cook->lock);
    cook->qhead = (cook->qhead + 1) % cook->qcap;
    cook->qcount--;
    cook->queue_time -= dish_time;
    pthread_mutex_unlock(&cook->lock);
}

static void cook_wait_for_release(restaurant_t *world)
{
    pthread_mutex_lock(&world->pool.lock);
    struct timespec deadline;
    clock_gettime(CLOCK_REALTIME, &deadline);
    deadline.tv_nsec += 20000000L;
    if (deadline.tv_nsec >= 1000000000L) {
        deadline.tv_nsec -= 1000000000L;
        deadline.tv_sec += 1;
    }
    pthread_cond_timedwait(&world->pool.released, &world->pool.lock, &deadline);
    pthread_mutex_unlock(&world->pool.lock);
}

static int cook_acquire(cook_t *cook, const dish_t *dish)
{
    while (!cook_stopped(cook)) {
        if (pool_try_acquire(cook->world, dish) == RST_OK) {
            return 1;
        }
        cook_wait_for_release(cook->world);
    }
    return 0;
}

static void cook_clean(cook_t *cook, const dish_t *dish)
{
    if (rng_unit(&cook->rng) >= RST_CLEAN_PROB) {
        return;
    }
    restaurant_t *world = cook->world;
    pthread_mutex_lock(&world->sink.lock);
    for (int i = 0; i < dish->req_count; i++) {
        int index = dish->reqs[i].resource_index;
        if (pool_mark_cleaning(world, index) == RST_OK) {
            sim_sleep(world, world->pool.items[index].clean_time);
            pool_finish_cleaning(world, index);
        }
    }
    pthread_mutex_unlock(&world->sink.lock);
}

void *cook_main(void *arg)
{
    cook_t *cook = (cook_t *)arg;
    restaurant_t *world = cook->world;

    assignment_t current;
    while (cook_peek(cook, &current)) {
        const dish_t *dish = &world->menu.items[current.dish_index];
        if (!cook_acquire(cook, dish)) {
            break;
        }
        sim_sleep(world, dish->time);
        pool_release(world, dish);
        cook_pop(cook, dish->time);
        cook_clean(cook, dish);
        restaurant_report_done(world, current.customer_id);
    }
    return NULL;
}

#include "restaurant.h"
#include "errors.h"
#include "menu.h"
#include "resources.h"
#include "score.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

int restaurant_init(restaurant_t *world, const config_t *cfg)
{
    memset(world, 0, sizeof(*world));
    world->cfg = *cfg;

    int rc = resources_load(&world->pool, cfg->resources_file);
    if (rc != RST_OK) {
        return rc;
    }
    rc = menu_load(&world->menu, cfg->menu_file, &world->pool);
    if (rc != RST_OK) {
        resources_destroy(&world->pool);
        return rc;
    }

    score_init(&world->score);
    pthread_mutex_init(&world->sink.lock, NULL);
    pthread_mutex_init(&world->rng_lock, NULL);
    pthread_mutex_init(&world->waiter_lock, NULL);
    pthread_cond_init(&world->waiter_cv, NULL);
    pthread_mutex_init(&world->stat_lock, NULL);
    rng_seed(&world->rng, cfg->seed);

    world->customer_cap = cfg->total_customers;
    world->customers = calloc((size_t)world->customer_cap, sizeof(customer_t *));

    world->pending_cap = cfg->total_customers + 1;
    world->pending = calloc((size_t)world->pending_cap, sizeof(int));

    world->done_cap = cfg->total_customers * RST_MAX_ORDER + 1;
    world->done = calloc((size_t)world->done_cap, sizeof(assignment_t));

    if (world->customers == NULL || world->pending == NULL || world->done == NULL) {
        restaurant_destroy(world);
        return RST_ALLOC_FAILURE;
    }

    if (sem_init(&world->capacity, 0, (unsigned)cfg->max_customers) != 0) {
        restaurant_destroy(world);
        return RST_SYSTEM_ERROR;
    }
    world->capacity_ready = 1;
    return RST_OK;
}

void restaurant_destroy(restaurant_t *world)
{
    menu_destroy(&world->menu);
    resources_destroy(&world->pool);
    score_destroy(&world->score);
    pthread_mutex_destroy(&world->sink.lock);
    pthread_mutex_destroy(&world->rng_lock);
    pthread_mutex_destroy(&world->waiter_lock);
    pthread_cond_destroy(&world->waiter_cv);
    pthread_mutex_destroy(&world->stat_lock);
    if (world->capacity_ready) {
        sem_destroy(&world->capacity);
        world->capacity_ready = 0;
    }
    free(world->customers);
    free(world->pending);
    free(world->done);
    world->customers = NULL;
    world->pending = NULL;
    world->done = NULL;
}

void sim_sleep(const restaurant_t *world, long minutes)
{
    if (minutes <= 0) {
        return;
    }
    double micros = (double)minutes * (double)RST_MINUTE_US / world->cfg.game_speed;
    long remaining = (long)micros;
    if (remaining <= 0) {
        remaining = 1;
    }
    while (remaining > 0) {
        long chunk = remaining > 500000 ? 500000 : remaining;
        usleep((useconds_t)chunk);
        remaining -= chunk;
    }
}

uint64_t derive_seed(restaurant_t *world)
{
    pthread_mutex_lock(&world->rng_lock);
    uint64_t seed = rng_next(&world->rng);
    pthread_mutex_unlock(&world->rng_lock);
    return seed;
}

void restaurant_customer_started(restaurant_t *world)
{
    pthread_mutex_lock(&world->stat_lock);
    world->spawned++;
    world->active++;
    pthread_mutex_unlock(&world->stat_lock);
}

void restaurant_customer_finished(restaurant_t *world, int left_unserved)
{
    pthread_mutex_lock(&world->stat_lock);
    world->active--;
    world->finished++;
    if (left_unserved) {
        world->left_unserved++;
    }
    pthread_mutex_unlock(&world->stat_lock);
    sem_post(&world->capacity);
}

void restaurant_submit_order(restaurant_t *world, int customer_id)
{
    pthread_mutex_lock(&world->waiter_lock);
    world->pending[world->p_tail] = customer_id;
    world->p_tail = (world->p_tail + 1) % world->pending_cap;
    world->p_count++;
    pthread_cond_signal(&world->waiter_cv);
    pthread_mutex_unlock(&world->waiter_lock);
}

void restaurant_report_done(restaurant_t *world, int customer_id)
{
    pthread_mutex_lock(&world->waiter_lock);
    world->done[world->d_tail].customer_id = customer_id;
    world->d_tail = (world->d_tail + 1) % world->done_cap;
    world->d_count++;
    pthread_cond_signal(&world->waiter_cv);
    pthread_mutex_unlock(&world->waiter_lock);
}

void restaurant_request_shutdown(restaurant_t *world)
{
    pthread_mutex_lock(&world->stat_lock);
    world->shutting_down = 1;
    pthread_mutex_unlock(&world->stat_lock);
}

int restaurant_is_shutting_down(restaurant_t *world)
{
    pthread_mutex_lock(&world->stat_lock);
    int value = world->shutting_down;
    pthread_mutex_unlock(&world->stat_lock);
    return value;
}

int restaurant_waiter_wait(restaurant_t *world, int *customer_out)
{
    pthread_mutex_lock(&world->waiter_lock);
    if (world->d_count > 0) {
        *customer_out = world->done[world->d_head].customer_id;
        world->d_head = (world->d_head + 1) % world->done_cap;
        world->d_count--;
        pthread_mutex_unlock(&world->waiter_lock);
        return WAITER_SERVE;
    }
    if (world->p_count > 0) {
        *customer_out = world->pending[world->p_head];
        world->p_head = (world->p_head + 1) % world->pending_cap;
        world->p_count--;
        pthread_mutex_unlock(&world->waiter_lock);
        return WAITER_SCHEDULE;
    }

    struct timespec deadline;
    clock_gettime(CLOCK_REALTIME, &deadline);
    deadline.tv_nsec += 50000000L;
    if (deadline.tv_nsec >= 1000000000L) {
        deadline.tv_nsec -= 1000000000L;
        deadline.tv_sec += 1;
    }
    pthread_cond_timedwait(&world->waiter_cv, &world->waiter_lock, &deadline);
    pthread_mutex_unlock(&world->waiter_lock);
    return WAITER_IDLE;
}

void restaurant_print_summary(restaurant_t *world)
{
    pthread_mutex_lock(&world->stat_lock);
    int active = world->active;
    int spawned = world->spawned;
    pthread_mutex_unlock(&world->stat_lock);
    long score = score_get(&world->score);
    double percent = world->cfg.total_customers > 0
                         ? 100.0 * (double)spawned / (double)world->cfg.total_customers
                         : 0.0;
    printf("[summary] score=%ld in_restaurant=%d spawned=%.0f%%\n", score, active, percent);
    fflush(stdout);
}

void restaurant_dump_status(restaurant_t *world)
{
    pthread_mutex_lock(&world->stat_lock);
    int active = world->active;
    int spawned = world->spawned;
    int left = world->left_unserved;
    pthread_mutex_unlock(&world->stat_lock);
    long score = score_get(&world->score);

    printf("===== restaurant status =====\n");
    printf("score: %ld\n", score);
    printf("customers in restaurant: %d\n", active);
    printf("customers left unserved: %d\n", left);
    printf("customers spawned: %d / %d\n", spawned, world->cfg.total_customers);

    for (int i = 0; i < world->cook_count; i++) {
        pthread_mutex_lock(&world->cooks[i].lock);
        int qcount = world->cooks[i].qcount;
        pthread_mutex_unlock(&world->cooks[i].lock);
        printf("cook %d queue length: %d\n", world->cooks[i].id, qcount);
    }

    pthread_mutex_lock(&world->pool.lock);
    for (int i = 0; i < world->pool.count; i++) {
        resource_t *r = &world->pool.items[i];
        printf("resource %s: free=%d dirty=%d total=%d\n", r->name, r->clean_free, r->dirty_free,
               r->total);
    }
    pthread_mutex_unlock(&world->pool.lock);
    printf("=============================\n");
    fflush(stdout);
}

#include "config.h"
#include "cook.h"
#include "customer.h"
#include "errors.h"
#include "restaurant.h"
#include "score.h"
#include "waiter.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static volatile sig_atomic_t g_status_requested = 0;

static void handle_sigusr1(int signum)
{
    (void)signum;
    g_status_requested = 1;
}

static void *monitor_main(void *arg)
{
    restaurant_t *world = (restaurant_t *)arg;
    int ticks = 0;
    while (!restaurant_is_shutting_down(world)) {
        usleep(50000);
        if (g_status_requested) {
            g_status_requested = 0;
            restaurant_dump_status(world);
        }
        ticks++;
        if (ticks >= 40) {
            ticks = 0;
            restaurant_print_summary(world);
        }
    }
    return NULL;
}

static int write_pid_file(void)
{
    FILE *fp = fopen(RST_PID_PATH, "w");
    if (fp == NULL) {
        return RST_SYSTEM_ERROR;
    }
    fprintf(fp, "%d\n", (int)getpid());
    fclose(fp);
    return RST_OK;
}

static int start_cooks(restaurant_t *world)
{
    world->cooks = calloc((size_t)world->cfg.num_cooks, sizeof(cook_t));
    if (world->cooks == NULL) {
        return RST_ALLOC_FAILURE;
    }
    world->cook_count = 0;
    for (int i = 0; i < world->cfg.num_cooks; i++) {
        int rc = cook_init(&world->cooks[i], world, i, derive_seed(world));
        if (rc != RST_OK) {
            return rc;
        }
        if (pthread_create(&world->cooks[i].thread, NULL, cook_main, &world->cooks[i]) != 0) {
            cook_destroy(&world->cooks[i]);
            return RST_SYSTEM_ERROR;
        }
        world->cook_count++;
    }
    return RST_OK;
}

static int start_waiters(restaurant_t *world)
{
    world->waiters = calloc((size_t)world->cfg.num_waiters, sizeof(waiter_t));
    if (world->waiters == NULL) {
        return RST_ALLOC_FAILURE;
    }
    world->waiter_count = 0;
    for (int i = 0; i < world->cfg.num_waiters; i++) {
        waiter_init(&world->waiters[i], world, i, derive_seed(world));
        if (pthread_create(&world->waiters[i].thread, NULL, waiter_main, &world->waiters[i]) != 0) {
            return RST_SYSTEM_ERROR;
        }
        world->waiter_count++;
    }
    return RST_OK;
}

static void stop_workers(restaurant_t *world)
{
    restaurant_request_shutdown(world);
    for (int i = 0; i < world->cook_count; i++) {
        cook_request_stop(&world->cooks[i]);
    }
    for (int i = 0; i < world->cook_count; i++) {
        pthread_join(world->cooks[i].thread, NULL);
        cook_destroy(&world->cooks[i]);
    }
    for (int i = 0; i < world->waiter_count; i++) {
        pthread_join(world->waiters[i].thread, NULL);
    }
    free(world->cooks);
    free(world->waiters);
    world->cooks = NULL;
    world->waiters = NULL;
    world->cook_count = 0;
    world->waiter_count = 0;
}

static int spawn_customers(restaurant_t *world)
{
    rng_t arrivals;
    rng_seed(&arrivals, derive_seed(world));
    int total = world->cfg.total_customers;
    for (int id = 0; id < total; id++) {
        sem_wait(&world->capacity);
        customer_t *c = calloc(1, sizeof(customer_t));
        if (c == NULL) {
            return RST_ALLOC_FAILURE;
        }
        customer_init(c, world, id, derive_seed(world));
        world->customers[id] = c;
        restaurant_customer_started(world);
        if (pthread_create(&c->thread, NULL, customer_main, c) != 0) {
            world->customers[id] = NULL;
            customer_destroy(c);
            free(c);
            return RST_SYSTEM_ERROR;
        }
        if (id < total - 1) {
            sim_sleep(world, rng_between(&arrivals, 1, RST_ARRIVAL_MAX_MIN));
        }
    }
    return RST_OK;
}

static void shutdown_world(restaurant_t *world, pthread_t monitor_thread)
{
    for (int id = 0; id < world->cfg.total_customers; id++) {
        if (world->customers[id] != NULL) {
            pthread_join(world->customers[id]->thread, NULL);
        }
    }
    restaurant_request_shutdown(world);
    pthread_join(monitor_thread, NULL);
    stop_workers(world);
}

int main(void)
{
    config_t cfg;
    int rc = config_load(&cfg);
    if (rc != RST_OK) {
        fprintf(stderr, "configuration error: %s\n", rst_strerror(rc));
        return 1;
    }

    restaurant_t world;
    rc = restaurant_init(&world, &cfg);
    if (rc != RST_OK) {
        fprintf(stderr, "initialization error: %s\n", rst_strerror(rc));
        return 1;
    }

    if (write_pid_file() != RST_OK) {
        fprintf(stderr, "pid file error: %s\n", rst_strerror(RST_SYSTEM_ERROR));
        restaurant_destroy(&world);
        return 1;
    }

    signal(SIGUSR1, handle_sigusr1);

    rc = start_cooks(&world);
    if (rc == RST_OK) {
        rc = start_waiters(&world);
    }
    if (rc != RST_OK) {
        fprintf(stderr, "startup error: %s\n", rst_strerror(rc));
        stop_workers(&world);
        restaurant_destroy(&world);
        unlink(RST_PID_PATH);
        return 1;
    }

    pthread_t monitor_thread;
    pthread_create(&monitor_thread, NULL, monitor_main, &world);

    rc = spawn_customers(&world);
    if (rc != RST_OK) {
        fprintf(stderr, "spawn error: %s\n", rst_strerror(rc));
    }

    shutdown_world(&world, monitor_thread);

    pthread_mutex_lock(&world.stat_lock);
    int served = world.finished - world.left_unserved;
    int left = world.left_unserved;
    pthread_mutex_unlock(&world.stat_lock);
    printf("[final] score=%ld served=%d left=%d\n", score_get(&world.score), served, left);
    fflush(stdout);

    for (int id = 0; id < world.cfg.total_customers; id++) {
        if (world.customers[id] != NULL) {
            customer_destroy(world.customers[id]);
            free(world.customers[id]);
        }
    }
    restaurant_destroy(&world);
    unlink(RST_PID_PATH);
    return 0;
}

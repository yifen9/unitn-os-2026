#ifndef RST_MODEL_H
#define RST_MODEL_H

#include <pthread.h>
#include <semaphore.h>
#include <stdint.h>

#include "rng.h"

#define RST_MAX_NAME 64
#define RST_MAX_PATH 256
#define RST_MAX_REQS 12
#define RST_MAX_ORDER 6
#define RST_MINUTE_US 100000L
#define RST_ENTERTAIN_PROB 0.35
#define RST_ENTERTAIN_SWING 6
#define RST_PATIENCE_SLACK 40
#define RST_CLEAN_PROB 0.30
#define RST_ARRIVAL_MAX_MIN 10
#define RST_PID_PATH "/tmp/restaurant.pid"

typedef struct {
    int num_cooks;
    int num_waiters;
    int max_customers;
    int total_customers;
    char menu_file[RST_MAX_PATH];
    char resources_file[RST_MAX_PATH];
    double game_speed;
    uint64_t seed;
} config_t;

typedef struct {
    int resource_index;
    int quantity;
} requirement_t;

typedef struct {
    char name[RST_MAX_NAME];
    int price;
    int time;
    requirement_t reqs[RST_MAX_REQS];
    int req_count;
} dish_t;

typedef struct {
    dish_t *items;
    int count;
} menu_t;

typedef struct {
    char name[RST_MAX_NAME];
    int total;
    int clean_free;
    int dirty_free;
    int in_use;
    int cleaning;
    int clean_time;
    int dirty_streak;
} resource_t;

typedef struct {
    resource_t *items;
    int count;
    pthread_mutex_t lock;
    pthread_cond_t released;
} resource_pool_t;

typedef struct {
    long value;
    pthread_mutex_t lock;
} score_t;

typedef struct {
    pthread_mutex_t lock;
} sink_t;

struct restaurant;

typedef struct {
    int customer_id;
    int dish_index;
} assignment_t;

typedef struct {
    int id;
    struct restaurant *world;
    rng_t rng;
    assignment_t *queue;
    int qcap;
    int qhead;
    int qtail;
    int qcount;
    long queue_time;
    int stop;
    pthread_mutex_t lock;
    pthread_cond_t work;
    pthread_t thread;
} cook_t;

typedef struct {
    int id;
    struct restaurant *world;
    rng_t rng;
    pthread_t thread;
} waiter_t;

typedef struct {
    int id;
    struct restaurant *world;
    rng_t rng;
    int dishes[RST_MAX_ORDER];
    int order_size;
    int total_price;
    int total_time;
    long patience_budget;
    long patience;
    long elapsed;
    int served_count;
    int served;
    int left;
    pthread_mutex_t lock;
    pthread_cond_t changed;
    pthread_t thread;
} customer_t;

typedef struct restaurant {
    config_t cfg;
    menu_t menu;
    resource_pool_t pool;
    score_t score;
    sink_t sink;

    rng_t rng;
    pthread_mutex_t rng_lock;

    cook_t *cooks;
    int cook_count;
    waiter_t *waiters;
    int waiter_count;

    customer_t **customers;
    int customer_cap;

    int *pending;
    int pending_cap;
    int p_head;
    int p_tail;
    int p_count;

    assignment_t *done;
    int done_cap;
    int d_head;
    int d_tail;
    int d_count;

    pthread_mutex_t waiter_lock;
    pthread_cond_t waiter_cv;

    sem_t capacity;
    int capacity_ready;

    int spawned;
    int active;
    int finished;
    int left_unserved;
    pthread_mutex_t stat_lock;

    int shutting_down;
} restaurant_t;

#endif

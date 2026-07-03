#include "resources.h"
#include "csv.h"
#include "errors.h"
#include "score.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

int resource_index_by_name(const resource_pool_t *pool, const char *name)
{
    for (int i = 0; i < pool->count; i++) {
        if (strcmp(pool->items[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

static int parse_int(const char *text, int *out)
{
    char *end = NULL;
    long value = strtol(text, &end, 10);
    if (end == text || *end != '\0' || value < 0) {
        return RST_MALFORMED_FILE;
    }
    *out = (int)value;
    return RST_OK;
}

int resources_load(resource_pool_t *pool, const char *path)
{
    FILE *fp = NULL;
    int rc = csv_open(path, &fp);
    if (rc != RST_OK) {
        return rc;
    }

    csv_row_t header;
    if (csv_next(fp, &header) != RST_OK || header.field_count != 3 ||
        strcmp(header.fields[0], "resource") != 0 || strcmp(header.fields[1], "quantity") != 0 ||
        strcmp(header.fields[2], "clean_time") != 0) {
        fclose(fp);
        return RST_MALFORMED_FILE;
    }

    int cap = 8;
    pool->items = calloc((size_t)cap, sizeof(resource_t));
    if (pool->items == NULL) {
        fclose(fp);
        return RST_ALLOC_FAILURE;
    }
    pool->count = 0;
    pthread_mutex_init(&pool->lock, NULL);
    pthread_cond_init(&pool->released, NULL);

    csv_row_t row;
    while (csv_next(fp, &row) == RST_OK) {
        if (row.field_count != 3) {
            fclose(fp);
            resources_destroy(pool);
            return RST_MALFORMED_FILE;
        }
        if (pool->count == cap) {
            cap *= 2;
            resource_t *grown = realloc(pool->items, (size_t)cap * sizeof(resource_t));
            if (grown == NULL) {
                fclose(fp);
                resources_destroy(pool);
                return RST_ALLOC_FAILURE;
            }
            pool->items = grown;
        }
        resource_t *r = &pool->items[pool->count];
        memset(r, 0, sizeof(*r));
        if (strlen(row.fields[0]) >= RST_MAX_NAME) {
            fclose(fp);
            resources_destroy(pool);
            return RST_MALFORMED_FILE;
        }
        strcpy(r->name, row.fields[0]);
        int quantity = 0;
        int clean_time = 0;
        if (parse_int(row.fields[1], &quantity) != RST_OK ||
            parse_int(row.fields[2], &clean_time) != RST_OK || quantity <= 0) {
            fclose(fp);
            resources_destroy(pool);
            return RST_MALFORMED_FILE;
        }
        r->total = quantity;
        r->clean_free = quantity;
        r->clean_time = clean_time;
        pool->count++;
    }
    fclose(fp);

    if (pool->count == 0) {
        resources_destroy(pool);
        return RST_MALFORMED_FILE;
    }

    return RST_OK;
}

void resources_destroy(resource_pool_t *pool)
{
    if (pool->items != NULL) {
        pthread_mutex_destroy(&pool->lock);
        pthread_cond_destroy(&pool->released);
        free(pool->items);
        pool->items = NULL;
    }
    pool->count = 0;
}

long dirty_penalty(int streak, int clean_time)
{
    int capped = streak > 30 ? 30 : streak;
    double magnitude = pow(2.0, (double)capped) * log2(1.0 + (double)clean_time);
    return (long)ceil(magnitude);
}

int pool_try_acquire(restaurant_t *world, const dish_t *dish)
{
    resource_pool_t *pool = &world->pool;
    pthread_mutex_lock(&pool->lock);

    for (int i = 0; i < dish->req_count; i++) {
        const requirement_t *req = &dish->reqs[i];
        const resource_t *r = &pool->items[req->resource_index];
        if (r->clean_free + r->dirty_free < req->quantity) {
            pthread_mutex_unlock(&pool->lock);
            return RST_RESOURCE_UNAVAILABLE;
        }
    }

    long penalty = 0;
    for (int i = 0; i < dish->req_count; i++) {
        const requirement_t *req = &dish->reqs[i];
        resource_t *r = &pool->items[req->resource_index];
        int need = req->quantity;
        int from_clean = need <= r->clean_free ? need : r->clean_free;
        r->clean_free -= from_clean;
        need -= from_clean;
        if (need > 0) {
            r->dirty_free -= need;
            penalty += dirty_penalty(r->dirty_streak, r->clean_time);
        }
        r->in_use += req->quantity;
    }

    pthread_mutex_unlock(&pool->lock);

    if (penalty > 0) {
        score_add(&world->score, -penalty);
    }
    return RST_OK;
}

void pool_release(restaurant_t *world, const dish_t *dish)
{
    resource_pool_t *pool = &world->pool;
    pthread_mutex_lock(&pool->lock);
    for (int i = 0; i < dish->req_count; i++) {
        const requirement_t *req = &dish->reqs[i];
        resource_t *r = &pool->items[req->resource_index];
        r->in_use -= req->quantity;
        r->dirty_free += req->quantity;
        r->dirty_streak += 1;
    }
    pthread_cond_broadcast(&pool->released);
    pthread_mutex_unlock(&pool->lock);
}

int pool_mark_cleaning(restaurant_t *world, int resource_index)
{
    resource_pool_t *pool = &world->pool;
    pthread_mutex_lock(&pool->lock);
    resource_t *r = &pool->items[resource_index];
    if (r->dirty_free <= 0) {
        pthread_mutex_unlock(&pool->lock);
        return RST_RESOURCE_UNAVAILABLE;
    }
    r->dirty_free -= 1;
    r->cleaning += 1;
    pthread_mutex_unlock(&pool->lock);
    return RST_OK;
}

void pool_finish_cleaning(restaurant_t *world, int resource_index)
{
    resource_pool_t *pool = &world->pool;
    pthread_mutex_lock(&pool->lock);
    resource_t *r = &pool->items[resource_index];
    r->cleaning -= 1;
    r->clean_free += 1;
    r->dirty_streak = 0;
    pthread_cond_broadcast(&pool->released);
    pthread_mutex_unlock(&pool->lock);
}

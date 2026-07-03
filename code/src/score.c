#include "score.h"

void score_init(score_t *score)
{
    score->value = 0;
    pthread_mutex_init(&score->lock, NULL);
}

void score_destroy(score_t *score)
{
    pthread_mutex_destroy(&score->lock);
}

void score_add(score_t *score, long delta)
{
    pthread_mutex_lock(&score->lock);
    score->value += delta;
    pthread_mutex_unlock(&score->lock);
}

long score_get(score_t *score)
{
    pthread_mutex_lock(&score->lock);
    long value = score->value;
    pthread_mutex_unlock(&score->lock);
    return value;
}

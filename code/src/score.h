#ifndef RST_SCORE_H
#define RST_SCORE_H

#include "model.h"

void score_init(score_t *score);
void score_destroy(score_t *score);
void score_add(score_t *score, long delta);
long score_get(score_t *score);

#endif

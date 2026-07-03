#ifndef RST_MENU_H
#define RST_MENU_H

#include "model.h"

int menu_load(menu_t *menu, const char *path, const resource_pool_t *pool);
void menu_destroy(menu_t *menu);

#endif

#include "menu.h"
#include "csv.h"
#include "errors.h"
#include "resources.h"

#include <stdlib.h>
#include <string.h>

static int parse_positive(const char *text, int *out)
{
    char *end = NULL;
    long value = strtol(text, &end, 10);
    if (end == text || *end != '\0' || value <= 0) {
        return RST_MALFORMED_FILE;
    }
    *out = (int)value;
    return RST_OK;
}

static int add_requirement(dish_t *dish, int index, int quantity)
{
    for (int i = 0; i < dish->req_count; i++) {
        if (dish->reqs[i].resource_index == index) {
            dish->reqs[i].quantity += quantity;
            return RST_OK;
        }
    }
    if (dish->req_count >= RST_MAX_REQS) {
        return RST_MALFORMED_FILE;
    }
    dish->reqs[dish->req_count].resource_index = index;
    dish->reqs[dish->req_count].quantity = quantity;
    dish->req_count++;
    return RST_OK;
}

static int parse_requirements(char *text, const resource_pool_t *pool, dish_t *dish)
{
    dish->req_count = 0;
    char *token = strtok(text, ";");
    while (token != NULL) {
        int quantity = 1;
        char *colon = strchr(token, ':');
        if (colon != NULL) {
            *colon = '\0';
            if (parse_positive(colon + 1, &quantity) != RST_OK) {
                return RST_MALFORMED_FILE;
            }
        }
        int index = resource_index_by_name(pool, token);
        if (index < 0) {
            return RST_MALFORMED_FILE;
        }
        if (add_requirement(dish, index, quantity) != RST_OK) {
            return RST_MALFORMED_FILE;
        }
        token = strtok(NULL, ";");
    }
    if (dish->req_count == 0) {
        return RST_MALFORMED_FILE;
    }
    for (int i = 0; i < dish->req_count; i++) {
        if (dish->reqs[i].quantity > pool->items[dish->reqs[i].resource_index].total) {
            return RST_MALFORMED_FILE;
        }
    }
    return RST_OK;
}

int menu_load(menu_t *menu, const char *path, const resource_pool_t *pool)
{
    FILE *fp = NULL;
    int rc = csv_open(path, &fp);
    if (rc != RST_OK) {
        return rc;
    }

    csv_row_t header;
    if (csv_next(fp, &header) != RST_OK || header.field_count != 4 ||
        strcmp(header.fields[0], "name") != 0 || strcmp(header.fields[1], "price") != 0 ||
        strcmp(header.fields[2], "time") != 0 || strcmp(header.fields[3], "requirements") != 0) {
        fclose(fp);
        return RST_MALFORMED_FILE;
    }

    int cap = 16;
    menu->items = calloc((size_t)cap, sizeof(dish_t));
    if (menu->items == NULL) {
        fclose(fp);
        return RST_ALLOC_FAILURE;
    }
    menu->count = 0;

    csv_row_t row;
    while (csv_next(fp, &row) == RST_OK) {
        if (row.field_count != 4) {
            fclose(fp);
            menu_destroy(menu);
            return RST_MALFORMED_FILE;
        }
        if (menu->count == cap) {
            cap *= 2;
            dish_t *grown = realloc(menu->items, (size_t)cap * sizeof(dish_t));
            if (grown == NULL) {
                fclose(fp);
                menu_destroy(menu);
                return RST_ALLOC_FAILURE;
            }
            menu->items = grown;
        }
        dish_t *dish = &menu->items[menu->count];
        memset(dish, 0, sizeof(*dish));
        if (strlen(row.fields[0]) >= RST_MAX_NAME) {
            fclose(fp);
            menu_destroy(menu);
            return RST_MALFORMED_FILE;
        }
        strcpy(dish->name, row.fields[0]);
        if (parse_positive(row.fields[1], &dish->price) != RST_OK ||
            parse_positive(row.fields[2], &dish->time) != RST_OK ||
            parse_requirements(row.fields[3], pool, dish) != RST_OK) {
            fclose(fp);
            menu_destroy(menu);
            return RST_MALFORMED_FILE;
        }
        menu->count++;
    }
    fclose(fp);

    if (menu->count == 0) {
        menu_destroy(menu);
        return RST_MALFORMED_FILE;
    }
    return RST_OK;
}

void menu_destroy(menu_t *menu)
{
    if (menu->items != NULL) {
        free(menu->items);
        menu->items = NULL;
    }
    menu->count = 0;
}

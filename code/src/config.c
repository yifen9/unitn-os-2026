#include "config.h"
#include "errors.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

static int read_positive_int(const char *name, int *out)
{
    const char *raw = getenv(name);
    if (raw == NULL || raw[0] == '\0') {
        return RST_INVALID_PARAMETER;
    }
    char *end = NULL;
    long value = strtol(raw, &end, 10);
    if (end == raw || *end != '\0' || value <= 0 || value > INT_MAX) {
        return RST_INVALID_PARAMETER;
    }
    *out = (int)value;
    return RST_OK;
}

static int read_positive_double(const char *name, double *out)
{
    const char *raw = getenv(name);
    if (raw == NULL || raw[0] == '\0') {
        return RST_INVALID_PARAMETER;
    }
    char *end = NULL;
    double value = strtod(raw, &end);
    if (end == raw || *end != '\0' || value <= 0.0) {
        return RST_INVALID_PARAMETER;
    }
    *out = value;
    return RST_OK;
}

static int read_seed(const char *name, uint64_t *out)
{
    const char *raw = getenv(name);
    if (raw == NULL || raw[0] == '\0') {
        return RST_INVALID_PARAMETER;
    }
    char *end = NULL;
    unsigned long long value = strtoull(raw, &end, 10);
    if (end == raw || *end != '\0') {
        return RST_INVALID_PARAMETER;
    }
    *out = (uint64_t)value;
    return RST_OK;
}

static int read_path(const char *name, char *out, size_t cap)
{
    const char *raw = getenv(name);
    if (raw == NULL || raw[0] == '\0') {
        return RST_INVALID_PARAMETER;
    }
    if (strlen(raw) >= cap) {
        return RST_INVALID_PARAMETER;
    }
    strcpy(out, raw);
    return RST_OK;
}

int config_load(config_t *cfg)
{
    if (cfg == NULL) {
        return RST_INVALID_PARAMETER;
    }
    int rc = read_positive_int("NUM_COOKS", &cfg->num_cooks);
    if (rc != RST_OK) {
        return rc;
    }
    rc = read_positive_int("NUM_WAITERS", &cfg->num_waiters);
    if (rc != RST_OK) {
        return rc;
    }
    rc = read_positive_int("MAX_CUSTOMERS", &cfg->max_customers);
    if (rc != RST_OK) {
        return rc;
    }
    rc = read_positive_int("TOTAL_CUSTOMERS", &cfg->total_customers);
    if (rc != RST_OK) {
        return rc;
    }
    rc = read_path("MENU_FILE", cfg->menu_file, sizeof(cfg->menu_file));
    if (rc != RST_OK) {
        return rc;
    }
    rc = read_path("RESOURCES_FILE", cfg->resources_file, sizeof(cfg->resources_file));
    if (rc != RST_OK) {
        return rc;
    }
    rc = read_positive_double("GAME_SPEED", &cfg->game_speed);
    if (rc != RST_OK) {
        return rc;
    }
    rc = read_seed("RANDOM_SEED", &cfg->seed);
    if (rc != RST_OK) {
        return rc;
    }
    return RST_OK;
}

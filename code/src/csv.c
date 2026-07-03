#include "csv.h"
#include "errors.h"

#include <errno.h>
#include <string.h>

int csv_open(const char *path, FILE **out)
{
    if (path == NULL || out == NULL) {
        return RST_INVALID_PARAMETER;
    }
    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        return errno == ENOENT ? RST_FILE_NOT_FOUND : RST_SYSTEM_ERROR;
    }
    *out = fp;
    return RST_OK;
}

static void trim(char *s)
{
    size_t len = strlen(s);
    while (len > 0 &&
           (s[len - 1] == '\n' || s[len - 1] == '\r' || s[len - 1] == ' ' || s[len - 1] == '\t')) {
        s[--len] = '\0';
    }
}

int csv_next(FILE *fp, csv_row_t *row)
{
    if (fp == NULL || row == NULL) {
        return RST_INVALID_PARAMETER;
    }
    if (fgets(row->raw, RST_CSV_MAX_LINE, fp) == NULL) {
        return RST_FILE_NOT_FOUND;
    }
    trim(row->raw);
    if (row->raw[0] == '\0') {
        return csv_next(fp, row);
    }

    row->field_count = 0;
    char *cursor = row->raw;
    while (row->field_count < RST_CSV_MAX_FIELDS) {
        row->fields[row->field_count++] = cursor;
        char *comma = strchr(cursor, ',');
        if (comma == NULL) {
            break;
        }
        *comma = '\0';
        cursor = comma + 1;
    }
    return RST_OK;
}

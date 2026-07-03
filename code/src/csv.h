#ifndef RST_CSV_H
#define RST_CSV_H

#include <stdio.h>

#define RST_CSV_MAX_FIELDS 8
#define RST_CSV_MAX_LINE 1024

typedef struct {
    char raw[RST_CSV_MAX_LINE];
    char *fields[RST_CSV_MAX_FIELDS];
    int field_count;
} csv_row_t;

int csv_open(const char *path, FILE **out);
int csv_next(FILE *fp, csv_row_t *row);

#endif

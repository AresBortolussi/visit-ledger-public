#ifndef APE_H
#define APE_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#define APE_FIELD 4096
typedef struct {
  char *restaurant, *date, *time, *name;
  int64_t cents;
  double vote;
} Visit;
typedef struct {
  Visit *items;
  size_t count, capacity;
} Dataset;
int csv_record(FILE *in, char fields[6][APE_FIELD], char *error, size_t n);
void csv_cell(FILE *out, const char *s);
void json_string(FILE *out, const char *s);
int valid_date(const char *s);
int parse_cost_cents(const char *s, int64_t *cents);
int parse_visit(char f[6][APE_FIELD], Visit *v, char *error, size_t n);
int load_dataset(const char *path, Dataset *d, char *error, size_t n);
void free_dataset(Dataset *d);
int write_dataset(FILE *out, const Dataset *d);
#endif

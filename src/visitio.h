#ifndef VISITIO_H
#define VISITIO_H
#include <stdio.h>
#include <stddef.h>
/* Return 1 success, 0 failure. Streams belong to caller. UTF-8 canonical values.
   The six headers may use documented aliases and any order. No Python runtime. */
int visitio_delimited(FILE *input, FILE *output, int delimiter, char *error, size_t size);
int visitio_supports(const char *type);
/* Normalize and domain-validate a canonical-order row; no interpreter involved. */
int visitio_normalize(char row[6][4096], char *error, size_t size);
int visitio_json(FILE *input, FILE *output, int lines, char *error, size_t size);
#endif

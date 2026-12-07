#ifndef APE_INGEST_H
#define APE_INGEST_H
#include <stddef.h>
int ape_sibling_path(char *output, size_t size, const char *argv0, const char *name);
int ape_wizard(char *path, size_t size, char *kind, size_t kind_size);
int ape_supported_type(const char *kind);
int ape_canonical_input(const char *path);
const char *ape_prepare_input(const char *path, const char *kind, const char *argv0,
                              const char *reader, char *error, size_t error_size);
#endif

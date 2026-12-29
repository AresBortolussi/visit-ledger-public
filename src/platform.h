#ifndef APE_PLATFORM_H
#define APE_PLATFORM_H
#include <stddef.h>
#include <stdio.h>
/* Everything that differs between Linux, macOS and Windows. Paths are UTF-8. */
#define APE_PATH 4096
#ifdef _WIN32
#define APE_EXE ".exe"
#define APE_PATH_EXAMPLE "C:\\Users\\nome\\dati.xlsx"
#else
#define APE_EXE ""
#define APE_PATH_EXAMPLE "/Users/nome/dati.xlsx"
#endif
void platform_start(void);
int platform_absolute(const char *path);
/* Directory of the running program, without a trailing separator. */
int platform_program_directory(char *output, size_t size, const char *argv0);
int platform_can_execute(const char *path);
/* 1 only when both paths exist and refer to the same file. */
int platform_same_file(const char *a, const char *b);
/* 1 for a regular file that is not a link, 0 for anything else, -1 if absent. */
int platform_plain_file(const char *path);
/* Exclusive non-blocking lock: a descriptor, or -1. */
int platform_lock(const char *path);
void platform_unlock(int descriptor);
/* Create a private file next to its destination, then replace it in one step. */
FILE *platform_temporary_file(char *pattern, const char *destination);
int platform_commit(FILE *stream);
int platform_replace(const char *temporary, const char *destination);
int platform_private_directory(char *output, size_t size);
/* Run a program without a shell. Exit status, or -1 if it did not finish. */
int platform_run(const char *program, const char *const argv[]);
/* Become another program; returns only on failure (or its exit status on Windows). */
int platform_become(const char *program, char *const argv[]);
#endif

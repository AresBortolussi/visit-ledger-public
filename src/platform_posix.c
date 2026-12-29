#ifndef _WIN32
#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE
#endif
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#include "platform.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

void platform_start(void) {}
int platform_absolute(const char *path) { return *path == '/'; }

int platform_program_directory(char *output, size_t size, const char *argv0) {
  char executable[PATH_MAX], resolved[PATH_MAX];
#ifdef __APPLE__
  uint32_t length = (uint32_t)sizeof(executable);
  if (_NSGetExecutablePath(executable, &length) != 0) return 0;
  (void)argv0;
#else
  ssize_t length = readlink("/proc/self/exe", executable, sizeof(executable) - 1);
  if (length < 0) {
    if (!argv0 || strlen(argv0) >= sizeof(executable)) return 0;
    strcpy(executable, argv0);
  } else executable[length] = 0;
#endif
  if (!realpath(executable, resolved)) return 0;
  char *slash = strrchr(resolved, '/');
  if (!slash) return 0;
  *slash = 0;
  if (strlen(resolved) >= size) return 0;
  strcpy(output, resolved);
  return 1;
}

int platform_can_execute(const char *path) { return access(path, X_OK) == 0; }

int platform_same_file(const char *a, const char *b) {
  struct stat x, y;
  return stat(a, &x) == 0 && stat(b, &y) == 0 && x.st_dev == y.st_dev && x.st_ino == y.st_ino;
}

int platform_plain_file(const char *path) {
  struct stat info;
  if (lstat(path, &info) != 0) return -1;
  return S_ISREG(info.st_mode) ? 1 : 0;
}

int platform_lock(const char *path) {
  int descriptor = open(path, O_CREAT | O_RDWR, 0600);
  struct flock lock = {.l_type = F_WRLCK, .l_whence = SEEK_SET};
  if (descriptor < 0) return -1;
  if (fcntl(descriptor, F_SETLK, &lock) < 0) { close(descriptor); return -1; }
  return descriptor;
}
void platform_unlock(int descriptor) { close(descriptor); }

FILE *platform_temporary_file(char *pattern, const char *destination) {
  int descriptor = mkstemp(pattern);
  if (descriptor < 0) return NULL;
  struct stat old;
  FILE *stream = NULL;
  if (stat(destination, &old) != 0 || fchmod(descriptor, old.st_mode & 0777) == 0)
    stream = fdopen(descriptor, "w");
  if (!stream) { close(descriptor); unlink(pattern); }
  return stream;
}
int platform_commit(FILE *stream) { return fflush(stream) == 0 && fsync(fileno(stream)) == 0; }
int platform_replace(const char *temporary, const char *destination) {
  return rename(temporary, destination) == 0;
}

int platform_private_directory(char *output, size_t size) {
  const char *base = getenv("TMPDIR");
  if (!base || *base != '/') base = "/tmp";
  int count = snprintf(output, size, "%s/ape-XXXXXX", base);
  return count > 0 && (size_t)count < size && mkdtemp(output) != NULL;
}

int platform_run(const char *program, const char *const argv[]) {
  pid_t pid = fork();
  if (pid < 0) return -1;
  if (!pid) {
    /* execv does not modify the strings; its prototype predates const. */
    union { const char *const *in; char *const *out; } arguments = {.in = argv};
    execv(program, arguments.out);
    fprintf(stderr, "APE: %s: %s\n", program, strerror(errno));
    _exit(127);
  }
  int status = 0;
  while (waitpid(pid, &status, 0) < 0)
    if (errno != EINTR) return -1;
  return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}
int platform_become(const char *program, char *const argv[]) {
  execv(program, argv);
  perror("APE: viewer");
  return 2;
}
#else
typedef int platform_posix_unused;
#endif

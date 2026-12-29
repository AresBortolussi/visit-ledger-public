#ifdef _WIN32
/* The embedded manifest selects UTF-8 as the process code page, so the narrow
   Win32 and C runtime calls below accept UTF-8 paths (Windows 10 1903 or later). */
#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include "platform.h"
#include <windows.h>
#include <ctype.h>
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

int _dowildcard = 0; /* MinGW must not expand * and ? in arguments. */

void platform_start(void) {
  _setmode(_fileno(stdout), _O_BINARY); /* identical reports on every system */
  if (_isatty(_fileno(stdout)) || _isatty(_fileno(stderr))) SetConsoleOutputCP(CP_UTF8);
  if (_isatty(_fileno(stdin))) SetConsoleCP(CP_UTF8);
}

static int separator(char c) { return c == '\\' || c == '/'; }
int platform_absolute(const char *path) {
  if (isalpha((unsigned char)path[0]) && path[1] == ':' && separator(path[2])) return 1;
  return separator(path[0]) && separator(path[1]);
}

int platform_program_directory(char *output, size_t size, const char *argv0) {
  (void)argv0;
  DWORD length = GetModuleFileNameA(NULL, output, (DWORD)size);
  if (!length || length >= size) return 0;
  char *slash = strrchr(output, '\\');
  if (!slash) return 0;
  *slash = 0;
  return 1;
}

int platform_can_execute(const char *path) {
  DWORD attributes = GetFileAttributesA(path);
  return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

static int identity(const char *path, BY_HANDLE_FILE_INFORMATION *info) {
  HANDLE file = CreateFileA(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                            NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
  if (file == INVALID_HANDLE_VALUE) return 0;
  int found = GetFileInformationByHandle(file, info) != 0;
  CloseHandle(file);
  return found;
}
int platform_same_file(const char *a, const char *b) {
  BY_HANDLE_FILE_INFORMATION x, y;
  return identity(a, &x) && identity(b, &y) && x.dwVolumeSerialNumber == y.dwVolumeSerialNumber &&
         x.nFileIndexHigh == y.nFileIndexHigh && x.nFileIndexLow == y.nFileIndexLow;
}

int platform_plain_file(const char *path) {
  DWORD attributes = GetFileAttributesA(path);
  if (attributes == INVALID_FILE_ATTRIBUTES) {
    DWORD reason = GetLastError();
    return reason == ERROR_FILE_NOT_FOUND || reason == ERROR_PATH_NOT_FOUND ? -1 : 0;
  }
  return !(attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DEVICE));
}

int platform_lock(const char *path) {
  int descriptor = -1; /* opened without sharing: a second writer is refused */
  if (_sopen_s(&descriptor, path, _O_CREAT | _O_RDWR | _O_BINARY | _O_NOINHERIT, _SH_DENYRW,
               _S_IREAD | _S_IWRITE) != 0) return -1;
  return descriptor;
}
void platform_unlock(int descriptor) { _close(descriptor); }

/* Fill the trailing XXXXXX; the caller retries when the name is taken. */
static void random_suffix(char *pattern) {
  static const char letters[] = "abcdefghijklmnopqrstuvwxyz0123456789";
  static unsigned long long state;
  LARGE_INTEGER ticks;
  QueryPerformanceCounter(&ticks);
  state = (state ^ (unsigned long long)ticks.QuadPart ^
           ((unsigned long long)GetCurrentProcessId() << 32)) * 6364136223846793005ULL + 1442695040888963407ULL;
  unsigned long long value = state >> 16;
  char *end = pattern + strlen(pattern);
  for (int i = 1; i <= 6; i++) { end[-i] = letters[value % 36]; value /= 36; }
}

FILE *platform_temporary_file(char *pattern, const char *destination) {
  (void)destination; /* permissions are inherited from the folder */
  for (int attempt = 0; attempt < 100; attempt++) {
    random_suffix(pattern);
    int descriptor = -1;
    errno_t failure = _sopen_s(&descriptor, pattern, _O_CREAT | _O_EXCL | _O_RDWR | _O_BINARY | _O_NOINHERIT,
                               _SH_DENYRW, _S_IREAD | _S_IWRITE);
    if (failure == EEXIST) continue;
    if (failure) return NULL;
    FILE *stream = _fdopen(descriptor, "wb");
    if (!stream) { _close(descriptor); DeleteFileA(pattern); }
    return stream;
  }
  return NULL;
}
int platform_commit(FILE *stream) { return fflush(stream) == 0 && _commit(_fileno(stream)) == 0; }
int platform_replace(const char *temporary, const char *destination) {
  return MoveFileExA(temporary, destination, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

int platform_private_directory(char *output, size_t size) {
  char base[APE_PATH];
  const char *configured = getenv("TMPDIR");
  if (configured && platform_absolute(configured) && strlen(configured) < sizeof(base)) strcpy(base, configured);
  else {
    DWORD length = GetTempPathA((DWORD)sizeof(base), base);
    if (!length || length >= sizeof(base)) return 0;
  }
  size_t length = strlen(base);
  while (length && separator(base[length - 1])) base[--length] = 0;
  int count = snprintf(output, size, "%s\\ape-XXXXXX", base);
  if (count < 0 || (size_t)count >= size) return 0;
  for (int attempt = 0; attempt < 100; attempt++) {
    random_suffix(output);
    if (CreateDirectoryA(output, NULL)) return 1;
    if (GetLastError() != ERROR_ALREADY_EXISTS) return 0;
  }
  return 0;
}

/* Quote one argument so that the child's C runtime reads it back unchanged. */
static char *quote(char *out, const char *argument) {
  *out++ = '"';
  for (;;) {
    size_t slashes = 0;
    while (*argument == '\\') { argument++; slashes++; }
    if (!*argument || *argument == '"') slashes *= 2;
    memset(out, '\\', slashes); out += slashes;
    if (!*argument) break;
    if (*argument == '"') *out++ = '\\';
    *out++ = *argument++;
  }
  *out++ = '"';
  return out;
}
int platform_run(const char *program, const char *const argv[]) {
  size_t size = 1;
  for (size_t i = 0; argv[i]; i++) size += 2 * strlen(argv[i]) + 3;
  char *line = malloc(size), *end = line;
  if (!line) return -1;
  for (size_t i = 0; argv[i]; i++) { if (i) *end++ = ' '; end = quote(end, argv[i]); }
  *end = 0;
  fflush(NULL);
  STARTUPINFOA startup = {.cb = sizeof(startup)};
  PROCESS_INFORMATION process;
  BOOL started = CreateProcessA(program, line, NULL, NULL, TRUE, 0, NULL, NULL, &startup, &process);
  free(line);
  if (!started) {
    fprintf(stderr, "APE: %s: error %lu\n", program, GetLastError());
    return -1;
  }
  DWORD status = 1;
  WaitForSingleObject(process.hProcess, INFINITE);
  int finished = GetExitCodeProcess(process.hProcess, &status) != 0;
  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);
  return finished && status <= 255 ? (int)status : -1;
}
int platform_become(const char *program, char *const argv[]) {
  int status = platform_run(program, (const char *const *)argv);
  return status < 0 ? 2 : status;
}
#else
typedef int platform_windows_unused;
#endif

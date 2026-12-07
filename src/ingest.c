#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE
#endif
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#include "ingest.h"
#include "visitio.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

static char temporary_directory[PATH_MAX];
static char temporary_input[PATH_MAX];

static void cleanup(void) {
  if (*temporary_input) unlink(temporary_input);
  if (*temporary_directory) rmdir(temporary_directory);
}

int ape_supported_type(const char *kind) {
  const char *kinds[] = {"auto", "csv", "tsv", "txt", "json", "jsonl", "xlsx",
                         "xlsm", "xls", "ods", "xml", "yaml", "yml"};
  for (size_t i = 0; i < sizeof(kinds) / sizeof(*kinds); i++)
    if (!strcmp(kind, kinds[i])) return 1;
  return 0;
}

static int answer(char *buffer, size_t size) {
  if (!fgets(buffer, (int)size, stdin)) return 0;
  size_t length = strlen(buffer);
  if (length == size - 1 && buffer[length - 1] != '\n') return 0;
  while (length && (buffer[length - 1] == '\n' || buffer[length - 1] == '\r'))
    buffer[--length] = 0;
  return 1;
}

int ape_wizard(char *path, size_t size, char *kind, size_t kind_size) {
  fprintf(stderr, "APE — analisi ristoranti, motore C\n"
                  "Percorso assoluto del file dati: ");
  fflush(stderr);
  if (!answer(path, size)) {
    fprintf(stderr, "APE: percorso mancante o troppo lungo\n"); return 0;
  }
  size_t length = strlen(path);
  if (length > 1 && ((path[0] == '\'' && path[length - 1] == '\'') ||
                    (path[0] == '"' && path[length - 1] == '"'))) {
    memmove(path, path + 1, length - 2); path[length - 2] = 0;
  }
  if (path[0] != '/') {
    fprintf(stderr, "APE: serve un percorso assoluto, ad esempio /Users/nome/dati.xlsx\n");
    return 0;
  }
  fprintf(stderr, "Formato [Invio = automatico; csv/tsv/txt/json/jsonl/xlsx/xlsm/xls/ods/xml/yaml]: ");
  fflush(stderr);
  if (!answer(kind, kind_size)) strcpy(kind, "auto");
  if (!*kind) strcpy(kind, "auto");
  if (*kind == '.') memmove(kind, kind + 1, strlen(kind));
  for (char *p = kind; *p; p++) *p = (char)tolower((unsigned char)*p);
  if (!strcmp(kind, "excel")) strcpy(kind, "auto");
  if (!ape_supported_type(kind)) {
    fprintf(stderr, "APE: formato non supportato\n"); return 0;
  }
  return 1;
}

int ape_canonical_input(const char *path) {
  FILE *stream = fopen(path, "rb");
  if (!stream) return 0;
  char header[128];
  int found = fgets(header, sizeof(header), stream) != NULL;
  if (!found) { fclose(stream); return 0; }
  header[strcspn(header, "\r\n")] = 0;
  if (strcmp(header, "restaurant,date,time,name,cost,vote")) { fclose(stream); return 0; }
  /* Keep valid canonical UTF-8 entirely in C; route legacy encodings/blank rows
     through the data adapter instead of misclassifying them as canonical. */
  int c, remaining=0, line_content=0, previous_cr=0;
  unsigned int code=0, minimum=0;
  while ((c=fgetc(stream))!=EOF) {
    unsigned char byte=(unsigned char)c;
    if (remaining) {
      if ((byte&0xc0u)!=0x80u) { fclose(stream); return 0; }
      code=(code<<6)|(byte&0x3fu);
      if (--remaining==0 && (code<minimum || code>0x10ffffu || (code>=0xd800u && code<=0xdfffu))) { fclose(stream); return 0; }
    } else if (byte>=0x80u) {
      if (byte>=0xc2u && byte<=0xdfu) { remaining=1; code=byte&0x1fu; minimum=0x80u; }
      else if (byte>=0xe0u && byte<=0xefu) { remaining=2; code=byte&0x0fu; minimum=0x800u; }
      else if (byte>=0xf0u && byte<=0xf4u) { remaining=3; code=byte&0x07u; minimum=0x10000u; }
      else { fclose(stream); return 0; }
    }
    if (c=='\n' && previous_cr) { previous_cr=0; continue; }
    if (c=='\r' || c=='\n') {
      if (!line_content) { fclose(stream); return 0; }
      line_content=0; previous_cr=(c=='\r');
    } else {
      previous_cr=0;
      if (!isspace(byte)) line_content=1;
    }
  }
  int valid=!ferror(stream) && remaining==0;
  fclose(stream);
  return valid;
}

static int importer_path(char *output, size_t size, const char *argv0) {
  const char *configured = getenv("APE_IMPORTER");
  if (configured && *configured) {
    if (strlen(configured) >= size) return 0;
    strcpy(output, configured); return 1;
  }
  return ape_sibling_path(output, size, argv0, "lib/ape-import/ape-import");
}

int ape_sibling_path(char *output, size_t size, const char *argv0, const char *name) {
  char executable[PATH_MAX], resolved[PATH_MAX];
#ifdef __APPLE__
  uint32_t length = (uint32_t)sizeof(executable);
  if (_NSGetExecutablePath(executable, &length) != 0) return 0;
#else
  ssize_t length = readlink("/proc/self/exe", executable, sizeof(executable) - 1);
  if (length < 0) {
    if (!argv0 || strlen(argv0) >= sizeof(executable)) return 0;
    strcpy(executable, argv0);
  } else executable[length] = 0;
#endif
  (void)argv0;
  if (!realpath(executable, resolved)) return 0;
  char *slash = strrchr(resolved, '/');
  if (!slash) return 0;
  *slash = 0;
  int count = snprintf(output, size, "%s/%s", resolved, name);
  return count > 0 && (size_t)count < size;
}

const char *ape_prepare_input(const char *path, const char *kind, const char *argv0,
                              const char *reader, char *error, size_t error_size) {
  struct stat info;
  if (stat(path, &info) != 0 || !S_ISREG(info.st_mode)) {
    snprintf(error, error_size, "file dati inesistente o non regolare: %s", path);
    return NULL;
  }
  if (info.st_size>64000000) {
    snprintf(error,error_size,"input exceeds 64 MB");return NULL;
  }
  if (!strcmp(reader,"auto") && (!strcmp(kind,"auto") || !strcmp(kind,"csv")) && ape_canonical_input(path)) return path;
  const char *detected=kind;
  if (!strcmp(kind,"auto")) {
    const char *extension=strrchr(path,'.');
    detected=extension?extension+1:"csv";
  }
  int native=!strcmp(reader,"c") && visitio_supports(detected);
  if (!strcmp(reader,"c") && !native) {
    snprintf(error,error_size,"C reader currently supports csv/tsv/txt/json/jsonl; use --reader python for %s",detected);
    return NULL;
  }
  char importer[PATH_MAX];
  if (!native && (!importer_path(importer, sizeof(importer), argv0) || access(importer, X_OK))) {
    snprintf(error, error_size,
             "importatore non trovato: usa il pacchetto completo (ape + lib/), "
             "Docker oppure scripts/ape.sh. Il solo binario C legge CSV canonici.");
    return NULL;
  }
  const char *base = getenv("TMPDIR");
  if (!base || *base != '/') base = "/tmp";
  int count = snprintf(temporary_directory, sizeof(temporary_directory), "%s/ape-XXXXXX", base);
  if (count < 0 || (size_t)count >= sizeof(temporary_directory) || !mkdtemp(temporary_directory)) {
    *temporary_directory = 0;
    snprintf(error, error_size, "impossibile creare la cartella temporanea"); return NULL;
  }
  atexit(cleanup);
  count = snprintf(temporary_input, sizeof(temporary_input), "%s/visits.csv", temporary_directory);
  if (count < 0 || (size_t)count >= sizeof(temporary_input)) {
    snprintf(error, error_size, "percorso temporaneo troppo lungo"); return NULL;
  }
  if (native) {
    FILE *source=fopen(path,"rb"), *target=fopen(temporary_input,"wb");
    if (!source || !target) {
      if (source) fclose(source);
      if (target) fclose(target);
      snprintf(error,error_size,"cannot open native reader streams");return NULL;
    }
    int delimiter='\t';
    if(strcmp(detected,"tsv")) {
      char header[4096];
      if(!fgets(header,sizeof(header),source)) {fclose(source);fclose(target);snprintf(error,error_size,"missing header");return NULL;}
      int counts[4]={0};const int delimiters[4]={',',';','\t','|'};int quoted=0;
      for(char *p=header;*p;p++){if(*p=='"')quoted=!quoted;if(!quoted)for(int j=0;j<4;j++)if(*p==delimiters[j])counts[j]++;}
      delimiter=',';for(int j=0;j<4;j++)if(counts[j]==5){delimiter=delimiters[j];break;}
      rewind(source);
    }
    int json=!strcmp(detected,"json")||!strcmp(detected,"jsonl")||!strcmp(detected,"ndjson");
    int valid=json?visitio_json(source,target,strcmp(detected,"json")!=0,error,error_size):visitio_delimited(source,target,delimiter,error,error_size);
    fclose(source);
    if (fclose(target)) valid=0;
    return valid?temporary_input:NULL;
  }
  pid_t pid = fork();
  if (pid < 0) {
    snprintf(error, error_size, "impossibile avviare l'importatore"); return NULL;
  }
  if (!pid) {
    execl(importer, importer, path, "--output", temporary_input, "--format", kind, (char *)NULL);
    fprintf(stderr, "APE: avvio importatore fallito: %s\n", strerror(errno));
    _exit(127);
  }
  int status = 0;
  while (waitpid(pid, &status, 0) < 0) {
    if (errno != EINTR) {
      snprintf(error, error_size, "attesa importatore fallita"); return NULL;
    }
  }
  if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
    snprintf(error, error_size, "importazione fallita; il file originale non è stato modificato");
    return NULL;
  }
  return temporary_input;
}

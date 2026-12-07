#define _POSIX_C_SOURCE 200809L
#include "ape.h"
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* RFC 4180 record parser: quoted delimiters, escaped quotes and CRLF. */
int csv_record_delimited(FILE *in, char f[6][APE_FIELD], char *error, size_t n, int delimiter) {
  size_t col = 0, len = 0;
  int quoted = 0, closed = 0, started = 0, c;
  memset(f, 0, 6 * APE_FIELD);
  while ((c = fgetc(in)) != EOF) {
    started = 1;
    if (c == 0) {
      snprintf(error, n, "NUL byte in CSV");
      return -1;
    }
    if (quoted) {
      if (c == '"') {
        int next = fgetc(in);
        if (next == '"')
          c = '"';
        else {
          quoted = 0;
          closed = 1;
          if (next != EOF)
            ungetc(next, in);
          continue;
        }
      }
    } else {
      if (c == '"' && len == 0 && !closed) {
        quoted = 1;
        continue;
      }
      if (c == delimiter || c == '\n' || c == '\r') {
        f[col][len] = 0;
        if (c == delimiter) {
          if (++col >= 6) {
            snprintf(error, n, "expected 6 columns");
            return -1;
          }
          len = 0;
          closed = 0;
          continue;
        }
        if (c == '\r') {
          int next = fgetc(in);
          if (next != '\n' && next != EOF)
            ungetc(next, in);
        }
        if (col != 5) {
          snprintf(error, n, "expected 6 columns, got %zu", col + 1);
          return -1;
        }
        return 1;
      }
      if (closed || c == '"') {
        snprintf(error, n, "invalid quote in CSV");
        return -1;
      }
    }
    if (len >= APE_FIELD - 1) {
      snprintf(error, n, "field exceeds %d bytes", APE_FIELD - 1);
      return -1;
    }
    f[col][len++] = (char)c;
  }
  if (ferror(in)) {
    snprintf(error, n, "read error: %s", strerror(errno));
    return -1;
  }
  if (quoted) {
    snprintf(error, n, "unterminated quoted field");
    return -1;
  }
  if (!started)
    return 0;
  if (col != 5) {
    snprintf(error, n, "expected 6 columns");
    return -1;
  }
  return 1;
}
int csv_record(FILE *in, char f[6][APE_FIELD], char *error, size_t n) {
  return csv_record_delimited(in,f,error,n,',');
}
void csv_cell(FILE *out, const char *s) {
  fputc('"', out);
  for (; *s; s++) {
    if (*s == '"')
      fputc('"', out);
    fputc(*s, out);
  }
  fputc('"', out);
}
void json_string(FILE *out, const char *s) {
  fputc('"', out);
  for (; *s; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == '"' || c == '\\')
      fprintf(out, "\\%c", c);
    else if (c < 32)
      fprintf(out, "\\u%04x", c);
    else
      fputc(c, out);
  }
  fputc('"', out);
}
int valid_date(const char *s) {
  if (strlen(s) != 10 || s[4] != '-' || s[7] != '-')
    return 0;
  for (int i = 0; i < 10; i++)
    if (i != 4 && i != 7 && !isdigit((unsigned char)s[i]))
      return 0;
  int y = atoi(s), m = atoi(s + 5), d = atoi(s + 8),
      days[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (y < 1900 || m < 1 || m > 12)
    return 0;
  if (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0))
    days[2] = 29;
  return d >= 1 && d <= days[m];
}
static int utf8(const char *text) {
  const unsigned char *s = (const unsigned char *)text;
  while (*s) {
    if (*s < 0x80) {
      s++;
      continue;
    }
    unsigned char lead = *s++;
    unsigned code;
    int remaining;
    if (lead >= 0xc2 && lead <= 0xdf) {
      code = lead & 0x1fu;
      remaining = 1;
    } else if (lead >= 0xe0 && lead <= 0xef) {
      code = lead & 0x0fu;
      remaining = 2;
    } else if (lead >= 0xf0 && lead <= 0xf4) {
      code = lead & 0x07u;
      remaining = 3;
    } else
      return 0;
    for (int i = 0; i < remaining; i++) {
      if ((*s & 0xc0u) != 0x80u)
        return 0;
      code = (code << 6) | (*s++ & 0x3fu);
    }
    if ((remaining == 2 && code < 0x800) ||
        (remaining == 3 && code < 0x10000) || code > 0x10ffff ||
        (code >= 0xd800 && code <= 0xdfff))
      return 0;
  }
  return 1;
}
static int valid_text(const char *s) {
  if (!utf8(s))
    return 0;
  if (!*s || strlen(s) > 512)
    return 0;
  int nonspace = 0;
  for (; *s; s++) {
    if ((unsigned char)*s < 32 || *s == 127)
      return 0;
    if (!isspace((unsigned char)*s))
      nonspace = 1;
  }
  return nonspace;
}
int parse_cost_cents(const char *s, int64_t *cents) {
  if (!isdigit((unsigned char)*s))
    return 0;
  int64_t whole = 0, frac = 0;
  size_t digits = 0;
  while (isdigit((unsigned char)*s)) {
    whole = whole * 10 + (*s++ - '0');
    if (whole > 10000000)
      return 0;
  }
  if (*s == '.') {
    s++;
    while (isdigit((unsigned char)*s)) {
      if (++digits > 2)
        return 0;
      frac = frac * 10 + (*s++ - '0');
    }
    if (!digits)
      return 0;
  }
  if (*s)
    return 0;
  *cents = whole * 100 + frac * (digits == 1 ? 10 : 1);
  return *cents <= 1000000000;
}
int parse_visit(char f[6][APE_FIELD], Visit *v, char *error, size_t n) {
  memset(v, 0, sizeof(*v));
  if (!valid_text(f[0]) || !valid_text(f[3])) {
    snprintf(error, n, "restaurant/name must contain 1–512 printable bytes");
    return 0;
  }
  if (!valid_date(f[1])) {
    snprintf(error, n, "date must be a valid YYYY-MM-DD (year >= 1900)");
    return 0;
  }
  const char *t = f[2];
  if (strlen(t) != 5 || t[2] != ':' || !isdigit((unsigned char)t[0]) ||
      !isdigit((unsigned char)t[1]) || !isdigit((unsigned char)t[3]) ||
      !isdigit((unsigned char)t[4]) || atoi(t) > 23 || atoi(t + 3) > 59) {
    snprintf(error, n, "time must be HH:MM");
    return 0;
  }
  if (!parse_cost_cents(f[4], &v->cents)) {
    snprintf(error, n, "cost must be 0–10000000 with at most two decimals");
    return 0;
  }
  char *end;
  errno = 0;
  v->vote = strtod(f[5], &end);
  if (!*f[5] || isspace((unsigned char)f[5][0]) || *end || errno ||
      !isfinite(v->vote) || v->vote < 0 || v->vote > 5) {
    snprintf(error, n, "vote must be finite, between 0 and 5");
    return 0;
  }
  v->restaurant = strdup(f[0]);
  v->date = strdup(f[1]);
  v->time = strdup(f[2]);
  v->name = strdup(f[3]);
  if (!v->restaurant || !v->date || !v->time || !v->name) {
    free(v->restaurant);
    free(v->date);
    free(v->time);
    free(v->name);
    memset(v, 0, sizeof(*v));
    snprintf(error, n, "out of memory");
    return 0;
  }
  return 1;
}
void free_dataset(Dataset *d) {
  for (size_t i = 0; i < d->count; i++) {
    free(d->items[i].restaurant);
    free(d->items[i].date);
    free(d->items[i].time);
    free(d->items[i].name);
  }
  free(d->items);
  memset(d, 0, sizeof(*d));
}
int load_dataset(const char *path, Dataset *d, char *error, size_t n) {
  FILE *in = fopen(path, "rb");
  if (!in) {
    snprintf(error, n, "%s: %s", path, strerror(errno));
    return 0;
  }
  char f[6][APE_FIELD], detail[256];
  int ok = 0, status;
  size_t record = 1;
  const char *headers[] = {"restaurant", "date", "time",
                           "name",       "cost", "vote"};
  status = csv_record(in, f, detail, sizeof(detail));
  if (status != 1) {
    snprintf(error, n, "missing/invalid CSV header");
    goto done;
  }
  for (int i = 0; i < 6; i++)
    if (strcmp(f[i], headers[i])) {
      snprintf(error, n,
               "header must be restaurant,date,time,name,cost,vote (use "
               "tools/import_data.py for legacy files)");
      goto done;
    }
  while ((status = csv_record(in, f, detail, sizeof(detail))) == 1) {
    record++;
    Visit v;
    if (d->count >= 1000000) {
      snprintf(error, n, "limit: 1000000 visits");
      goto done;
    }
    if (!parse_visit(f, &v, detail, sizeof(detail))) {
      snprintf(error, n, "record %zu: %s", record, detail);
      goto done;
    }
    if (d->count == d->capacity) {
      size_t cap = d->capacity ? d->capacity * 2 : 128;
      Visit *p = realloc(d->items, cap * sizeof(*p));
      if (!p) {
        free(v.restaurant);
        free(v.date);
        free(v.time);
        free(v.name);
        snprintf(error, n, "out of memory");
        goto done;
      }
      d->items = p;
      d->capacity = cap;
    }
    d->items[d->count++] = v;
  }
  if (status < 0) {
    snprintf(error, n, "record %zu: %s", record + 1, detail);
    goto done;
  }
  ok = 1;
done:
  fclose(in);
  if (!ok)
    free_dataset(d);
  return ok;
}
int write_dataset(FILE *out, const Dataset *d) {
  fputs("restaurant,date,time,name,cost,vote\n", out);
  for (size_t i = 0; i < d->count; i++) {
    const Visit *v = &d->items[i];
    csv_cell(out, v->restaurant);
    fputc(',', out);
    csv_cell(out, v->date);
    fputc(',', out);
    csv_cell(out, v->time);
    fputc(',', out);
    csv_cell(out, v->name);
    fprintf(out, ",%lld.%02lld,%.17g\n", (long long)(v->cents / 100),
            (long long)(v->cents % 100), v->vote);
  }
  return !ferror(out);
}

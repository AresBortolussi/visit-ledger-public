#define _POSIX_C_SOURCE 200809L
#include "ape.h"
#include "analysis.h"
#include "comparison.h"
#include "../build/version.h"
#include "ingest.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct {
  const char *input, *output, *restaurant, *from, *to, *format, *sort, *input_type, *reader;
  const char *author, *profile, *budget;
  int64_t max_mean_cost;
  RankCriterion rank;
  VisitPeriod baseline;
  size_t min_count;
  char add[6][APE_FIELD];
} Options;
static void help(void) {
  puts("Visit Ledger " APE_VERSION " — restaurant visit analytics (APE CLI)\nSenza argomenti: percorso assoluto e formato dei dati.\nUsage: ape "
       "<validate|list|stats|rank|timeline|duplicates|compare|add|chart|choose|tui> --input FILE [options]\n  --restaurant "
       "NAME   exact, case-sensitive restaurant filter\n  --author NAME    exact author filter\n  --from YYYY-MM-DD   "
       "inclusive date filter\n  --to YYYY-MM-DD     inclusive date filter\n  "
       "--format text|json|csv  (default text)\n  --output FILE       atomic "
       "report output; default stdout\n  --sort rating|cost|visits|median|consistency|monthly-stability|longest-ago  rank order "
       "(default rating)\n  --min-count N       minimum visits per "
       "restaurant\nAdd requires --restaurant --date --time --name --cost "
       "--vote.\n--type auto|csv|tsv|txt|json|jsonl|xlsx|xlsm|xls|ods|xml|yaml\n"
       "--format controls the REPORT format, --type the DATA format.\n"
       "compare: --baseline-from YYYY-MM-DD --baseline-to YYYY-MM-DD --from YYYY-MM-DD --to YYYY-MM-DD\n"
       "choose: --profile quality|budget|rediscover --max-cost EUR\n"
       "--reader auto|c|python: choose the input engine.\n"
       "C reader: CSV/TSV/TXT and JSON/JSONL.\n"
       "Auto: canonical CSV in C, other input through Python. All analytics in C.");
}
static AnalysisFilter filter_for(const Options *o) {
  return (AnalysisFilter){.restaurant = o->restaurant, .author = o->author, .from = o->from,
      .to = o->to, .min_count = o->min_count, .max_mean_cost = o->max_mean_cost,
      .limit_cost = o->budget != NULL};
}

static int match(const Visit *v, const Options *o) {
  AnalysisFilter filter = filter_for(o);
  return visit_matches(v, &filter);
}

static void csv_safe(FILE *f,
                     const char *s) { /* Prevent spreadsheet formula execution
                                         in reports, not canonical data. */
  if (strchr("=+-@", *s)) {
    char safe[APE_FIELD + 2];
    snprintf(safe, sizeof(safe), "'%s", s);
    csv_cell(f, safe);
  } else
    csv_cell(f, s);
}
static int cmp_date(const void *a, const void *b) {
  const Visit *const *x = a, *const *y = b;
  return strcmp((*x)->date, (*y)->date);
}
static int cmp_identity(const void *a, const void *b) {
  const Visit *x = *(const Visit *const *)a, *y = *(const Visit *const *)b;
  const char *xs[] = {x->restaurant, x->date, x->time, x->name};
  const char *ys[] = {y->restaurant, y->date, y->time, y->name};
  for (size_t i = 0; i < 4; i++) { int c = strcmp(xs[i], ys[i]); if (c) return c; }
  if (x->cents != y->cents) return x->cents < y->cents ? -1 : 1;
  return (x->vote > y->vote) - (x->vote < y->vote);
}
static int diagnostic_report(FILE *out, const char *command, const Dataset *d, const Options *o) {
  int monthly = !strcmp(command, "timeline"), json = !strcmp(o->format, "json"), csv = !strcmp(o->format, "csv");
  const Visit **rows = malloc((d->count ? d->count : 1) * sizeof(*rows));
  if (!rows) { fputs("APE: out of memory\n", stderr); return 0; }
  size_t n = 0, written = 0;
  for (size_t i = 0; i < d->count; i++) if (match(&d->items[i], o)) rows[n++] = &d->items[i];
  if (n > 1) qsort(rows, n, sizeof(*rows), monthly ? cmp_date : cmp_identity);
  if (json) fputs("[", out);
  else if (csv) fputs(monthly ? "month,visits,total_cost,mean_cost,mean_vote\n" : "restaurant,date,time,name,cost,vote,occurrences\n", out);
  for (size_t i = 0; i < n;) {
    size_t end = i + 1;
    while (end < n && (monthly ? !strncmp(rows[i]->date, rows[end]->date, 7) : !cmp_identity(&rows[i], &rows[end]))) end++;
    size_t count = end - i;
    if ((monthly && count < o->min_count) || (!monthly && count < 2)) { i = end; continue; }
    if (json && written++) fputc(',', out);
    if (monthly) {
      int64_t cents = 0; double vote = 0;
      for (size_t j = i; j < end; j++) { cents += rows[j]->cents; vote += rows[j]->vote; }
      char month[8]; memcpy(month, rows[i]->date, 7); month[7] = '\0';
      if (json) fprintf(out, "{\"month\":\"%s\",\"visits\":%zu,\"total_cost\":%.2f,\"mean_cost\":%.4f,\"mean_vote\":%.8g}", month, count, (double)cents / 100, (double)cents / (100 * (double)count), vote / (double)count);
      else if (csv) fprintf(out, "%s,%zu,%.2f,%.4f,%.8g\n", month, count, (double)cents / 100, (double)cents / (100 * (double)count), vote / (double)count);
      else fprintf(out, "%s | visits=%zu | spent=EUR %.2f | mean cost=EUR %.2f | vote=%.3f\n", month, count, (double)cents / 100, (double)cents / (100 * (double)count), vote / (double)count);
    } else {
      const Visit *v = rows[i];
      if (json) {
        fputs("{\"restaurant\":", out); json_string(out, v->restaurant);
        fputs(",\"date\":", out); json_string(out, v->date);
        fputs(",\"time\":", out); json_string(out, v->time);
        fputs(",\"name\":", out); json_string(out, v->name);
        fprintf(out, ",\"cost\":%.2f,\"vote\":%.8g,\"occurrences\":%zu}", (double)v->cents / 100, v->vote, count);
      } else if (csv) {
        csv_safe(out, v->restaurant); fputc(',', out); csv_cell(out, v->date); fputc(',', out);
        csv_cell(out, v->time); fputc(',', out); csv_safe(out, v->name);
        fprintf(out, ",%.2f,%.8g,%zu\n", (double)v->cents / 100, v->vote, count);
      } else fprintf(out, "%s %s | %s | %s | EUR %.2f | vote=%.3f | occurrences=%zu\n", v->date, v->time, v->restaurant, v->name, (double)v->cents / 100, v->vote, count);
    }
    i = end;
  }
  if (json) fputs("]\n", out);
  free(rows); return !ferror(out);
}

static int report(FILE *out, const char *command, const Dataset *d,
                  const Options *o) {
  if (!strcmp(command, "compare")) {
    VisitPeriod current = {o->from, o->to};
    return compare_periods(out, d, o->baseline, current, o->restaurant, o->author, o->min_count, o->format);
  }
  if (!strcmp(command, "timeline") || !strcmp(command, "duplicates")) return diagnostic_report(out, command, d, o);
  int json = !strcmp(o->format, "json"), csv = !strcmp(o->format, "csv");
  size_t count = 0;
  if (!strcmp(command, "validate")) {
    if (json)
      fprintf(out, "{\"valid\":true,\"records\":%zu}\n", d->count);
    else if (csv)
      fprintf(out, "valid,records\ntrue,%zu\n", d->count);
    else
      fprintf(out, "Valid dataset: %zu visits\n", d->count);
    return 1;
  }
  if (!strcmp(command, "list")) {
    if (json)
      fputs("[", out);
    else if (csv)
      fputs("restaurant,date,time,name,cost,vote\n", out);
    for (size_t i = 0; i < d->count; i++) {
      const Visit *v = &d->items[i];
      if (!match(v, o))
        continue;
      if (json) {
        if (count)
          fputc(',', out);
        fputs("{\"restaurant\":", out);
        json_string(out, v->restaurant);
        fputs(",\"date\":", out);
        json_string(out, v->date);
        fputs(",\"time\":", out);
        json_string(out, v->time);
        fputs(",\"name\":", out);
        json_string(out, v->name);
        fprintf(out, ",\"cost\":%.2f,\"vote\":%.8g}", (double)v->cents / 100,
                v->vote);
      } else if (csv) {
        csv_safe(out, v->restaurant);
        fputc(',', out);
        csv_cell(out, v->date);
        fputc(',', out);
        csv_cell(out, v->time);
        fputc(',', out);
        csv_safe(out, v->name);
        fprintf(out, ",%.2f,%.8g\n", (double)v->cents / 100, v->vote);
      } else
        fprintf(out, "%s %s | %s | %s | EUR %.2f | %.2f/5\n", v->date, v->time,
                v->restaurant, v->name, (double)v->cents / 100, v->vote);
      count++;
    }
    if (json)
      fputs("]\n", out);
    return !ferror(out);
  }
  VenueStatistics *venues;
  size_t venue_count;
  AnalysisFilter filter = filter_for(o);
  if (!analyze_venues(d, &filter, o->rank, &venues, &venue_count)) {
    fputs("APE: out of memory\n", stderr);
    return 0;
  }
  if (json)
    fputs("[", out);
  else if (csv)
    fputs("restaurant,visits,total_cost,mean_cost,mean_vote,median_vote,stddev_vote,min_vote,max_vote\n", out);
  for (size_t i = 0; i < venue_count; i++) {
    const VenueStatistics *v = &venues[i];
    double sd = sqrt(v->variance);
    double total = (double)v->total / 100;
    double mean_cost = total / (double)v->count;
    if (json) {
      if (i) fputc(',', out);
      fputs("{\"restaurant\":", out);
      json_string(out, v->name);
      fprintf(out, ",\"visits\":%zu,\"total_cost\":%.2f,\"mean_cost\":%.4f,"
              "\"mean_vote\":%.8g,\"median_vote\":%.8g,\"stddev_vote\":%.8g,"
              "\"min_vote\":%.8g,\"max_vote\":%.8g,\"vote_variance\":%.8g,"
              "\"observed_months\":%zu,\"mode_vote\":",
              v->count, total, mean_cost, v->mean, v->median, sd, v->min,
              v->max, v->variance, v->months);
      if (isnan(v->mode)) fputs("null", out);
      else fprintf(out, "%.8g", v->mode);
      fputs(",\"monthly_vote_variance\":", out);
      if (isnan(v->monthly_variance)) fputs("null", out);
      else fprintf(out, "%.8g", v->monthly_variance);
      fputs(",\"last_visit\":", out);
      json_string(out, v->last_visit);
      fprintf(out, ",\"rating_bins\":[%zu,%zu,%zu,%zu,%zu]}", v->rating_bins[0],
              v->rating_bins[1], v->rating_bins[2], v->rating_bins[3], v->rating_bins[4]);
    } else if (csv) {
      csv_safe(out, v->name);
      fprintf(out, ",%zu,%.2f,%.4f,%.8g,%.8g,%.8g,%.8g,%.8g\n", v->count,
              total, mean_cost, v->mean, v->median, sd, v->min, v->max);
    } else {
      fprintf(out, "%s | visits=%zu | spent=EUR %.2f | mean cost=EUR %.2f | "
              "vote=%.3f | median=%.3f | sd=%.3f | range=%.2f–%.2f",
              v->name, v->count, total, mean_cost, v->mean, v->median, sd, v->min, v->max);
      fprintf(out, " | last=%s", v->last_visit);
      if (!isnan(v->mode)) fprintf(out, " | mode=%.3f", v->mode);
      if (!isnan(v->monthly_variance))
        fprintf(out, " | monthly variance=%.3f (%zu months)", v->monthly_variance, v->months);
      fputc('\n', out);
    }
  }
  if (json) fputs("]\n", out);
  free(venues);
  return !ferror(out);
}
static int atomic_write(const char *path, const Dataset *d, const Options *o,
                        const char *command, int canonical) {
  size_t n = strlen(path) + 20;
  char *tmp = malloc(n);
  if (!tmp)
    return 0;
  snprintf(tmp, n, "%s.tmp.XXXXXX", path);
  int fd = mkstemp(tmp);
  if (fd < 0) {
    free(tmp);
    return 0;
  }
  struct stat old;
  if (stat(path, &old) == 0) {
    if (fchmod(fd, old.st_mode & 0777) < 0) {
      close(fd);
      unlink(tmp);
      free(tmp);
      return 0;
    }
  }
  FILE *out = fdopen(fd, "w");
  if (!out) {
    close(fd);
    unlink(tmp);
    free(tmp);
    return 0;
  }
  int ok = canonical ? write_dataset(out, d) : report(out, command, d, o);
  if (fflush(out) || fsync(fd))
    ok = 0;
  if (fclose(out))
    ok = 0;
  if (ok && rename(tmp, path))
    ok = 0;
  if (!ok)
    unlink(tmp);
  free(tmp);
  return ok;
}
int main(int argc, char **argv) {
  char wizard_path[4096], wizard_type[32];
  char *wizard_argv[] = {argv[0], "stats", "--input", wizard_path, "--type", wizard_type, NULL};
  if (argc < 2) {
    if (!ape_wizard(wizard_path, sizeof(wizard_path), wizard_type, sizeof(wizard_type))) return 2;
    argv = wizard_argv;
    argc = 6;
  }
  if (!strcmp(argv[1], "--help") || !strcmp(argv[1], "help")) {
    help();
    return 0;
  }
  if (!strcmp(argv[1], "--version")) {
    puts("Visit Ledger " APE_VERSION " (APE)");
    return 0;
  }
  const char *cmd = argv[1];
  if (!strcmp(cmd, "chart") || !strcmp(cmd, "tui")) {
    char viewer[PATH_MAX];
    int terminal = !strcmp(cmd, "tui");
    const char *name = terminal ? "ape-tui" : "ape-gui";
    if (!ape_sibling_path(viewer, sizeof(viewer), argv[0], name) || access(viewer, X_OK)) {
      fprintf(stderr, "APE: %s is unavailable; build it with make %s\n", name, terminal ? "tui" : "gui");
      return 2;
    }
    argv[1] = viewer;
    execv(viewer, argv + 1);
    perror("APE: graphical viewer");
    return 2;
  }
  if (strcmp(cmd, "validate") && strcmp(cmd, "list") && strcmp(cmd, "stats") &&
      strcmp(cmd, "rank") && strcmp(cmd, "add") && strcmp(cmd, "timeline") && strcmp(cmd, "duplicates") && strcmp(cmd, "compare") && strcmp(cmd, "choose")) {
    fprintf(stderr, "APE: unknown command\n");
    return 2;
  }
  Options o = {.format = "text", .input_type = "auto", .reader="auto", .min_count = 1};
  for (int i = 2; i < argc; i++) {
    const char *k = argv[i];
    if (i + 1 == argc) {
      fprintf(stderr, "APE: option needs a value: %s\n", k);
      return 2;
    }
    const char *v = argv[++i];
    if (!strcmp(k, "--input"))
      o.input = v;
    else if (!strcmp(k, "--type"))
      o.input_type = v;
    else if (!strcmp(k, "--reader")) {
      if (strcmp(v,"auto") && strcmp(v,"c") && strcmp(v,"python")) {
        fputs("APE: --reader requires auto, c or python\n",stderr);return 2;
      }
      o.reader=v;
    }
    else if (!strcmp(k, "--author"))
      o.author = v;
    else if (!strcmp(k, "--profile"))
      o.profile = v;
    else if (!strcmp(k, "--max-cost"))
      o.budget = v;
    else if (!strcmp(k, "--output"))
      o.output = v;
    else if (!strcmp(k, "--restaurant")) {
      o.restaurant = v;
      if (strlen(v) >= APE_FIELD)
        return 2;
      strcpy(o.add[0], v);
    } else if (!strcmp(k, "--from"))
      o.from = v;
    else if (!strcmp(k, "--to"))
      o.to = v;
    else if (!strcmp(k, "--baseline-from"))
      o.baseline.from = v;
    else if (!strcmp(k, "--baseline-to"))
      o.baseline.to = v;
    else if (!strcmp(k, "--format"))
      o.format = v;
    else if (!strcmp(k, "--sort"))
      o.sort = v;
    else if (!strcmp(k, "--min-count")) {
      char *end;
      errno = 0;
      unsigned long x = strtoul(v, &end, 10);
      if (errno || !*v || *end || x < 1 || x > 1000000 || *v == '-')
        return 2;
      o.min_count = (size_t)x;
    } else {
      const char *keys[] = {"--date", "--time", "--name", "--cost", "--vote"};
      int found = 0;
      for (int j = 0; j < 5; j++)
        if (!strcmp(k, keys[j])) {
          if (strlen(v) >= APE_FIELD)
            return 2;
          strcpy(o.add[j + 1], v);
          found = 1;
        }
      if (!found) {
        fprintf(stderr, "APE: unknown option %s\n", k);
        return 2;
      }
    }
  }
  if (!o.input || !ape_supported_type(o.input_type) ||
      (strcmp(o.format, "json") && strcmp(o.format, "csv") &&
       strcmp(o.format, "text")) ||
      !parse_rank_criterion(o.sort ? o.sort : "rating", &o.rank) ||
      (o.from && !valid_date(o.from)) || (o.to && !valid_date(o.to)) ||
      (o.from && o.to && strcmp(o.from, o.to) > 0)) {
    fprintf(stderr, "APE: invalid options; see --help\n");
    return 2;
  }
  if (!strcmp(cmd, "choose")) {
    if (o.sort) {
      fputs("APE: choose uses --profile instead of --sort\n", stderr);
      return 2;
    }
    if (!parse_choice_profile(o.profile ? o.profile : "quality", &o.rank) ||
        (o.budget && !parse_cost_cents(o.budget, &o.max_mean_cost))) {
      fputs("APE: choose requires a quality, budget or rediscover profile and a valid euro limit\n", stderr);
      return 2;
    }
  } else if (o.profile || o.budget) {
    fputs("APE: --profile and --max-cost are only accepted by choose\n", stderr);
    return 2;
  }
  if (!strcmp(cmd, "compare")) {
    if (!o.baseline.from || !o.baseline.to || !o.from || !o.to ||
        !valid_date(o.baseline.from) || !valid_date(o.baseline.to) ||
        strcmp(o.baseline.from, o.baseline.to) > 0 ||
        strcmp(o.baseline.to, o.from) >= 0 || !strcmp(o.format, "csv")) {
      fputs("APE: compare requires two ordered, non-overlapping date ranges and text or JSON output\n", stderr);
      return 2;
    }
  } else if (o.baseline.from || o.baseline.to) {
    fputs("APE: baseline dates are only accepted by compare\n", stderr);
    return 2;
  }
  int add = !strcmp(cmd, "add"), lockfd = -1;
  if (!add) {
    struct stat source, destination;
    if (o.output && stat(o.input, &source) == 0 && stat(o.output, &destination) == 0 &&
        source.st_dev == destination.st_dev && source.st_ino == destination.st_ino) {
      fprintf(stderr, "APE: report cannot overwrite input\n"); return 2;
    }
    char conversion_error[512];
    const char *prepared = ape_prepare_input(o.input, o.input_type, argv[0], o.reader, conversion_error, sizeof(conversion_error));
    if (!prepared) { fprintf(stderr, "APE: %s\n", conversion_error); return 2; }
    o.input = prepared;
  } else if (strcmp(o.input_type, "auto") && strcmp(o.input_type, "csv")) {
    fprintf(stderr, "APE: add modifies canonical CSV only; it never writes Excel/JSON files\n");
    return 2;
  }
  char *lockpath = NULL;
  if (add) {
    struct stat st;
    if (o.output || o.from || o.to || o.author) {
      fprintf(stderr, "APE: add does not accept output/date filters\n");
      return 2;
    }
    if (lstat(o.input, &st) == 0 && !S_ISREG(st.st_mode)) {
      fprintf(stderr, "APE: add requires a regular, non-symlink file\n");
      return 2;
    }
    size_t n = strlen(o.input) + 6;
    lockpath = malloc(n);
    if (!lockpath)
      return 2;
    snprintf(lockpath, n, "%s.lock", o.input);
    lockfd = open(lockpath, O_CREAT | O_RDWR, 0600);
    struct flock lock = {.l_type = F_WRLCK, .l_whence = SEEK_SET};
    if (lockfd < 0 || fcntl(lockfd, F_SETLK, &lock) < 0) {
      fprintf(stderr, "APE: dataset is locked or inaccessible\n");
      if (lockfd >= 0)
        close(lockfd);
      free(lockpath);
      return 2;
    }
  }
  Dataset d = {0};
  char error[512];
  int ok = 0;
  if (!load_dataset(o.input, &d, error, sizeof(error))) {
    if (!(add && access(o.input, F_OK) != 0 && errno == ENOENT)) {
      fprintf(stderr, "APE: %s\n", error);
      goto done;
    }
  }
  if (add) {
    if (d.count >= 1000000) {
      fprintf(stderr, "APE: maximum 1000000 visits\n");
      goto done;
    }
    Visit v;
    if (!parse_visit(o.add, &v, error, sizeof(error))) {
      fprintf(stderr, "APE: %s\n", error);
      goto done;
    }
    Visit *p = realloc(d.items, (d.count + 1) * sizeof(*p));
    if (!p) {
      free(v.restaurant);
      free(v.date);
      free(v.time);
      free(v.name);
      goto done;
    }
    d.items = p;
    d.items[d.count++] = v;
    ok = atomic_write(o.input, &d, &o, cmd, 1);
    if (ok)
      fprintf(stdout, "Added visit; dataset now has %zu records\n", d.count);
  } else if (o.output) {
    struct stat a, b;
    if (stat(o.input, &a) == 0 && stat(o.output, &b) == 0 &&
        a.st_dev == b.st_dev && a.st_ino == b.st_ino) {
      fprintf(stderr, "APE: report cannot overwrite input\n");
      goto done;
    }
    ok = atomic_write(o.output, &d, &o, cmd, 0);
  } else
    ok = report(stdout, cmd, &d, &o);
done:
  free_dataset(&d);
  if (lockfd >= 0)
    close(lockfd);
  free(lockpath);
  if (!ok)
    fprintf(stderr, "APE: operation failed; input was not replaced\n");
  return ok ? 0 : 2;
}


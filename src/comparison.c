#include "comparison.h"

#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  const Visit *visit;
  int period;
} Observation;

typedef struct {
  size_t visits;
  int64_t cents;
  double votes;
} Total;

static int observation_order(const void *left, const void *right) {
  const Observation *a = left, *b = right;
  int name = strcmp(a->visit->restaurant, b->visit->restaurant);
  if (name) return name;
  if (a->period != b->period) return a->period - b->period;
  return (a->visit->vote > b->visit->vote) - (a->visit->vote < b->visit->vote);
}

static int within(const Visit *visit, VisitPeriod period) {
  return strcmp(visit->date, period.from) >= 0 && strcmp(visit->date, period.to) <= 0;
}

static void accumulate(Total *total, const Visit *visit) {
  total->visits++;
  total->cents += visit->cents;
  total->votes += visit->vote;
}

static void merge(Total *target, Total source) {
  target->visits += source.visits;
  target->cents += source.cents;
  target->votes += source.votes;
}

static void write_metrics(FILE *out, Total total, int json) {
  if (json) {
    fprintf(out, "{\"visits\":%zu,\"total_cost_cents\":%" PRId64
                 ",\"mean_cost_cents\":", total.visits, total.cents);
    if (total.visits) {
      fprintf(out, "%.4f,\"mean_vote\":%.8g}", (double)total.cents / (double)total.visits,
              total.votes / (double)total.visits);
    } else {
      fputs("null,\"mean_vote\":null}", out);
    }
  } else {
    fprintf(out, "%zu visite, EUR %.2f spesi", total.visits, (double)total.cents / 100);
    if (total.visits) {
      fprintf(out, ", media EUR %.2f, voto %.3f",
              (double)total.cents / (100 * (double)total.visits), total.votes / (double)total.visits);
    }
    fputc('\n', out);
  }
}

int compare_periods(FILE *out, const Dataset *dataset, VisitPeriod baseline,
                    VisitPeriod current, const char *restaurant,
                    const char *author, size_t min_count, const char *format) {
  Observation *rows = malloc((dataset->count ? dataset->count : 1) * sizeof(*rows));
  if (!rows) {
    fputs("APE: out of memory\n", stderr);
    return 0;
  }
  size_t used = 0, matched = 0, only_baseline = 0, only_current = 0, insufficient = 0;
  Total full[2] = {0}, common[2] = {0};
  for (size_t i = 0; i < dataset->count; i++) {
    const Visit *visit = &dataset->items[i];
    if ((restaurant && strcmp(restaurant, visit->restaurant)) ||
        (author && strcmp(author, visit->name))) continue;
    int period = within(visit, baseline) ? 0 : within(visit, current) ? 1 : -1;
    if (period >= 0) rows[used++] = (Observation){visit, period};
  }
  qsort(rows, used, sizeof(*rows), observation_order);
  for (size_t i = 0; i < used;) {
    const char *name = rows[i].visit->restaurant;
    Total venue[2] = {0};
    do {
      accumulate(&venue[rows[i].period], rows[i].visit);
      i++;
    } while (i < used && !strcmp(name, rows[i].visit->restaurant));
    for (int period = 0; period < 2; period++) merge(&full[period], venue[period]);
    if (!venue[1].visits) only_baseline++;
    else if (!venue[0].visits) only_current++;
    else if (venue[0].visits < min_count || venue[1].visits < min_count) insufficient++;
    else {
      matched++;
      for (int period = 0; period < 2; period++) merge(&common[period], venue[period]);
    }
  }
  free(rows);
  int json = !strcmp(format, "json");
  if (json) {
    fprintf(out, "{\"baseline\":{\"from\":\"%s\",\"to\":\"%s\",\"all\":", baseline.from, baseline.to);
    write_metrics(out, full[0], 1);
    fputs(",\"matched\":", out);
    write_metrics(out, common[0], 1);
    fprintf(out, "},\"current\":{\"from\":\"%s\",\"to\":\"%s\",\"all\":", current.from, current.to);
    write_metrics(out, full[1], 1);
    fputs(",\"matched\":", out);
    write_metrics(out, common[1], 1);
    fprintf(out, "},\"min_visits_per_period\":%zu,\"matched_venues\":%zu,\"baseline_only_venues\":%zu,"
                 "\"current_only_venues\":%zu,\"insufficient_venues\":%zu}\n",
            min_count, matched, only_baseline, only_current, insufficient);
  } else {
    fprintf(out, "%s — %s\nTutte le visite: ", baseline.from, baseline.to);
    write_metrics(out, full[0], 0);
    fputs("Locali comuni: ", out);
    write_metrics(out, common[0], 0);
    fprintf(out, "\n%s — %s\nTutte le visite: ", current.from, current.to);
    write_metrics(out, full[1], 0);
    fputs("Locali comuni: ", out);
    write_metrics(out, common[1], 0);
    fprintf(out, "\nLocali comuni: %zu | Solo prima: %zu | Solo dopo: %zu | Campione insufficiente: %zu\n",
            matched, only_baseline, only_current, insufficient);
  }
  return !ferror(out);
}

#include "analysis.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  size_t samples;
  double mean, squared_deviations;
} Moments;

static void observe(Moments *m, double value) {
  m->samples++;
  double deviation = value - m->mean;
  m->mean += deviation / (double)m->samples;
  m->squared_deviations += deviation * (value - m->mean);
}

static double variance(Moments m) {
  return fmax(0, m.squared_deviations / (double)m.samples);
}

int parse_rank_criterion(const char *text, RankCriterion *criterion) {
  static const char *const names[] = {"rating", "cost", "visits", "median", "consistency", "monthly-stability", "longest-ago"};
  for (size_t i = 0; i < sizeof(names) / sizeof(*names); i++) {
    if (!strcmp(text, names[i])) {
      *criterion = (RankCriterion)i;
      return 1;
    }
  }
  return 0;
}

int parse_choice_profile(const char *name, RankCriterion *rank) {
  if (!strcmp(name, "quality")) *rank = RANK_MEDIAN;
  else if (!strcmp(name, "budget")) *rank = RANK_COST;
  else if (!strcmp(name, "rediscover")) *rank = RANK_LONGEST_AGO;
  else return 0;
  return 1;
}

int visit_matches(const Visit *visit, const AnalysisFilter *filter) {
  return (!filter->restaurant || !strcmp(visit->restaurant, filter->restaurant)) &&
         (!filter->author || !strcmp(visit->name, filter->author)) &&
         (!filter->from || strcmp(visit->date, filter->from) >= 0) &&
         (!filter->to || strcmp(visit->date, filter->to) <= 0);
}

static int order_observations(const void *first, const void *second) {
  const Visit *a = *(const Visit *const *)first, *b = *(const Visit *const *)second;
  int restaurant = strcmp(a->restaurant, b->restaurant);
  if (restaurant) return restaurant;
  int date = strcmp(a->date, b->date);
  if (date) return date;
  return (a->vote > b->vote) - (a->vote < b->vote);
}

static int order_ratings(const void *first, const void *second) {
  double a = *(const double *)first, b = *(const double *)second;
  return (a > b) - (a < b);
}

static int order_venues(const void *first, const void *second) {
  const VenueStatistics *a = first, *b = second;
  if (a->rank_score != b->rank_score) return a->rank_score > b->rank_score ? -1 : 1;
  return strcmp(a->name, b->name);
}

static double score(const VenueStatistics *venue, RankCriterion criterion) {
  switch (criterion) {
  case RANK_COST: return -(double)venue->total / (double)venue->count;
  case RANK_VISITS: return (double)venue->count;
  case RANK_MEDIAN: return venue->median;
  case RANK_CONSISTENCY: return venue->count >= 2 ? -venue->variance : -INFINITY;
  case RANK_MONTHLY_STABILITY: return venue->months >= 2 ? -venue->monthly_variance : -INFINITY;
  case RANK_LONGEST_AGO: {
    const char *date = venue->last_visit;
    return -(double)(atoi(date) * 10000 + atoi(date + 5) * 100 + atoi(date + 8));
  }
  case RANK_RATING: return venue->mean;
  }
  return -INFINITY;
}

static VenueStatistics measure(const Visit *const *visits, size_t count, double *ratings) {
  VenueStatistics venue = {.name = visits[0]->restaurant, .last_visit = visits[count - 1]->date, .count = count, .mode = NAN,
                           .monthly_variance = NAN};
  Moments all = {0}, month = {0}, month_means = {0};
  for (size_t i = 0; i < count; i++) {
    const Visit *visit = visits[i];
    if (i && strncmp(visit->date, visits[i - 1]->date, 7)) {
      observe(&month_means, month.mean);
      month = (Moments){0};
    }
    observe(&all, visit->vote);
    observe(&month, visit->vote);
    ratings[i] = visit->vote;
    size_t bin = (size_t)visit->vote;
    venue.rating_bins[bin < 5 ? bin : 4]++;
    venue.total += visit->cents;
  }
  observe(&month_means, month.mean);
  venue.mean = all.mean;
  venue.variance = variance(all);
  venue.months = month_means.samples;
  if (venue.months > 1) venue.monthly_variance = variance(month_means);

  qsort(ratings, count, sizeof(*ratings), order_ratings);
  venue.min = ratings[0];
  venue.max = ratings[count - 1];
  venue.median = (ratings[count / 2] + ratings[(count - 1) / 2]) / 2;
  for (size_t i = 0; i < count;) {
    size_t end = i + 1;
    while (end < count && ratings[end] == ratings[i]) end++;
    size_t frequency = end - i;
    if (frequency > venue.mode_frequency) {
      venue.mode_frequency = frequency;
      venue.mode = frequency > 1 ? ratings[i] : NAN;
    } else if (frequency == venue.mode_frequency) {
      venue.mode = NAN;
    }
    i = end;
  }
  return venue;
}

int analyze_venues(const Dataset *data, const AnalysisFilter *filter,
                   RankCriterion criterion, VenueStatistics **results, size_t *count) {
  *results = NULL;
  *count = 0;
  if (!data->count) return 1;
  const Visit **visits = malloc(data->count * sizeof(*visits));
  if (!visits) return 0;
  size_t selected = 0;
  for (size_t i = 0; i < data->count; i++)
    if (visit_matches(&data->items[i], filter)) visits[selected++] = &data->items[i];
  qsort(visits, selected, sizeof(*visits), order_observations);
  size_t qualifying = 0, capacity = 0;
  for (size_t i = 0; i < selected;) {
    size_t end = i + 1;
    while (end < selected && !strcmp(visits[i]->restaurant, visits[end]->restaurant)) end++;
    size_t group = end - i;
    if (group >= filter->min_count) {
      qualifying++;
      if (group > capacity) capacity = group;
    }
    i = end;
  }
  if (!qualifying) {
    free(visits);
    return 1;
  }
  VenueStatistics *venues = malloc(qualifying * sizeof(*venues));
  double *ratings = malloc(capacity * sizeof(*ratings));
  if (!venues || !ratings) {
    free(visits);
    free(venues);
    free(ratings);
    return 0;
  }
  for (size_t i = 0; i < selected;) {
    size_t end = i + 1;
    while (end < selected && !strcmp(visits[i]->restaurant, visits[end]->restaurant)) end++;
    if (end - i >= filter->min_count) {
      VenueStatistics venue = measure(visits + i, end - i, ratings);
      if (!filter->limit_cost || venue.total <= filter->max_mean_cost * (int64_t)venue.count) {
        venue.rank_score = score(&venue, criterion);
        venues[(*count)++] = venue;
      }
    }
    i = end;
  }
  free(ratings);
  free(visits);
  qsort(venues, *count, sizeof(*venues), order_venues);
  *results = venues;
  return 1;
}

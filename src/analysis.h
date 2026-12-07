#ifndef APE_ANALYSIS_H
#define APE_ANALYSIS_H

#include "ape.h"

typedef struct {
  const char *restaurant, *author, *from, *to;
  size_t min_count;
  int64_t max_mean_cost;
  int limit_cost;
} AnalysisFilter;

typedef enum {
  RANK_RATING, RANK_COST, RANK_VISITS, RANK_MEDIAN, RANK_CONSISTENCY,
  RANK_MONTHLY_STABILITY, RANK_LONGEST_AGO
} RankCriterion;

typedef struct {
  const char *name; /* Borrowed from Dataset, which must outlive the results. */
  const char *last_visit; /* Latest date in the selected sample. */
  size_t count, months;
  int64_t total;
  double mean, median, variance, min, max;
  double mode, monthly_variance;
  size_t mode_frequency;
  size_t rating_bins[5]; /* [0,1), [1,2), [2,3), [3,4), [4,5]. */
  double rank_score;
} VenueStatistics;

int parse_choice_profile(const char *name, RankCriterion *rank);
int parse_rank_criterion(const char *text, RankCriterion *criterion);
int visit_matches(const Visit *visit, const AnalysisFilter *filter);
int analyze_venues(const Dataset *data, const AnalysisFilter *filter,
                   RankCriterion criterion, VenueStatistics **results, size_t *count);

#endif

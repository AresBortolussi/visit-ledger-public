#ifndef APE_COMPARISON_H
#define APE_COMPARISON_H

#include "ape.h"

typedef struct {
  const char *from;
  const char *to;
} VisitPeriod;

int compare_periods(FILE *out, const Dataset *dataset, VisitPeriod baseline,
                    VisitPeriod current, const char *restaurant,
                    const char *author, size_t min_count, const char *format);

#endif

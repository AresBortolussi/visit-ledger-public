#define _POSIX_C_SOURCE 200809L
#include "analysis.h"
#include "ingest.h"

#include <inttypes.h>
#include <locale.h>
#include <notcurses/notcurses.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char *const profiles[] = {"quality", "budget", "rediscover"};
static const char *const labels[] = {"Qualità (mediana)", "Spesa (media)", "Da quanto manca"};

typedef struct {
  const char *input, *reader, *type;
  AnalysisFilter filter;
  size_t profile;
} ConsoleOptions;

static int parse_options(int argc, char **argv, ConsoleOptions *options) {
  *options = (ConsoleOptions){.type = "auto", .reader = "auto", .filter = {.min_count = 1}};
  for (int i = 1; i < argc; i++) {
    if (i + 1 == argc) return 0;
    const char *key = argv[i], *value = argv[++i];
    if (!strcmp(key, "--input")) options->input = value;
    else if (!strcmp(key, "--author")) options->filter.author = value;
    else if (!strcmp(key, "--type")) options->type = value;
    else if (!strcmp(key, "--reader")) options->reader = value;
    else if (!strcmp(key, "--max-cost")) {
      if (!parse_cost_cents(value, &options->filter.max_mean_cost)) return 0;
      options->filter.limit_cost = 1;
    } else return 0;
  }
  return options->input && ape_supported_type(options->type) &&
         (!strcmp(options->reader, "auto") || !strcmp(options->reader, "c") || !strcmp(options->reader, "python"));
}

static int refresh(const Dataset *data, const ConsoleOptions *options, VenueStatistics **results, size_t *count) {
  RankCriterion rank;
  if (!parse_choice_profile(profiles[options->profile], &rank)) return 0;
  return analyze_venues(data, &options->filter, rank, results, count);
}

static void budget_line(struct ncplane *plane, const AnalysisFilter *filter) {
  ncplane_set_fg_rgb8(plane, 148, 193, 161);
  if (filter->limit_cost)
    ncplane_printf_yx(plane, 4, 2, "Budget sul costo medio: EUR %" PRId64 ".%02" PRId64,
                      filter->max_mean_cost / 100, filter->max_mean_cost % 100);
  else ncplane_putstr_yx(plane, 4, 2, "Budget sul costo medio: libero");
}

static void paint(struct ncplane *plane, const ConsoleOptions *options,
                  const VenueStatistics *venues, size_t count, size_t selected) {
  unsigned rows, cols;
  ncplane_dim_yx(plane, &rows, &cols);
  ncplane_erase(plane);
  ncplane_set_bg_rgb8(plane, 8, 18, 12);
  if (rows < 14 || cols < 52) {
    ncplane_putstr_yx(plane, 0, 0, "Ingrandisci il terminale · Q esce");
    return;
  }
  ncplane_set_fg_rgb8(plane, 111, 255, 153);
  ncplane_set_styles(plane, NCSTYLE_BOLD);
  ncplane_putstr_yx(plane, 1, 2, "VISIT LEDGER");
  ncplane_putstr_yx(plane, 2, 2, "Cosa conta a pranzo?");
  ncplane_set_styles(plane, 0);
  ncplane_putstr_yx(plane, 3, 2, "1 Qualità   2 Spesa   3 Da quanto manca");
  budget_line(plane, &options->filter);
  ncplane_printf_yx(plane, 6, 2, "Profilo: %s", labels[options->profile]);

  unsigned list_rows = rows - 12;
  size_t offset = selected >= list_rows ? selected - list_rows + 1 : 0;
  if (!count) ncplane_putstr_yx(plane, 8, 2, "Nessun locale con questi filtri.");
  for (size_t i = offset; i < count && i - offset < list_rows; i++) {
    const VenueStatistics *venue = &venues[i];
    int row = 8 + (int)(i - offset);
    ncplane_set_fg_rgb8(plane, i == selected ? 111 : 173, i == selected ? 255 : 204, i == selected ? 153 : 181);
    ncplane_printf_yx(plane, row, 2, "%c %s", i == selected ? '>' : ' ', venue->name);
  }
  if (count) {
    const VenueStatistics *venue = &venues[selected];
    ncplane_set_fg_rgb8(plane, 111, 255, 153);
    ncplane_printf_yx(plane, (int)rows - 4, 2, "%zu visite | mediana %.2f/5 | EUR %.2f",
                      venue->count, venue->median, (double)venue->total / (100 * (double)venue->count));
    ncplane_printf_yx(plane, (int)rows - 3, 2, "Ultima visita: %s", venue->last_visit);
    ncplane_printf_yx(plane, (int)rows - 2, 2, "Voti da 0 a 5: %zu / %zu / %zu / %zu / %zu",
                      venue->rating_bins[0], venue->rating_bins[1], venue->rating_bins[2],
                      venue->rating_bins[3], venue->rating_bins[4]);
  }
  ncplane_set_fg_rgb8(plane, 148, 193, 161);
  ncplane_putstr_yx(plane, (int)rows - 1, 2, "+/- budget 5 EUR  B libera  Q esce");
}

int main(int argc, char **argv) {
  ConsoleOptions options;
  if (argc == 2 && !strcmp(argv[1], "--help")) {
    puts("Usage: ape-tui --input FILE [--author NAME] [--max-cost EUR]");
    return 0;
  }
  if (!parse_options(argc, argv, &options) || !isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
    fputs("APE: la console richiede un terminale e --input FILE; per gli script usa ape choose\n", stderr);
    return 2;
  }
  setlocale(LC_ALL, "");
  char error[512];
  const char *source = ape_prepare_input(options.input, options.type, argv[0], options.reader, error, sizeof(error));
  Dataset data = {0};
  if (!source || !load_dataset(source, &data, error, sizeof(error))) {
    fprintf(stderr, "APE: %s\n", error);
    return 2;
  }

  VenueStatistics *venues;
  size_t count, selected = 0;
  if (!refresh(&data, &options, &venues, &count)) {
    free_dataset(&data);
    return 2;
  }
  notcurses_options config = {.loglevel = NCLOGLEVEL_SILENT, .flags = NCOPTION_SUPPRESS_BANNERS};
  struct notcurses *terminal = notcurses_core_init(&config, stdout);
  if (!terminal) {
    fputs("APE: terminale non compatibile con Notcurses; usa ape choose\n", stderr);
    free(venues);
    free_dataset(&data);
    return 2;
  }
  struct ncplane *plane = notcurses_stdplane(terminal);
  uint64_t channels = 0;
  ncchannels_set_fg_rgb8(&channels, 173, 204, 181);
  ncchannels_set_bg_rgb8(&channels, 8, 18, 12);
  ncplane_set_base(plane, " ", 0, channels);
  int result = 0;
  for (;;) {
    paint(plane, &options, venues, count, selected);
    if (notcurses_render(terminal)) { result = 2; break; }
    uint32_t key = notcurses_get_blocking(terminal, NULL);
    if (key == (uint32_t)-1 || key == NCKEY_EOF || key == 'q' || key == 'Q' || key == NCKEY_ESC) break;
    int recalculate = 0;
    if (key >= '1' && key <= '3') {
      options.profile = key - '1';
      recalculate = 1;
    } else if (key == 'b' || key == 'B') {
      options.filter.limit_cost = 0;
      recalculate = 1;
    } else if (key == '+' || key == '-') {
      int64_t cap = options.filter.limit_cost ? options.filter.max_mean_cost : 2500;
      cap += key == '+' ? 500 : -500;
      if (cap < 0) cap = 0;
      if (cap > 1000000000) cap = 1000000000;
      options.filter.max_mean_cost = cap;
      options.filter.limit_cost = 1;
      recalculate = 1;
    } else if (key == NCKEY_UP && selected) selected--;
    else if (key == NCKEY_DOWN && selected + 1 < count) selected++;

    if (recalculate) {
      free(venues);
      if (!refresh(&data, &options, &venues, &count)) { result = 2; break; }
      selected = 0;
    }
  }
  notcurses_stop(terminal);
  free(venues);
  free_dataset(&data);
  return result;
}

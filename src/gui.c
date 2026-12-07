#include "analysis.h"
#include "ingest.h"

#include <limits.h>
#include <math.h>
#include <raylib.h>
#include <stdlib.h>
#include <string.h>

static const Color background = {12, 17, 26, 255};
static const Color panel = {19, 27, 40, 255};
static const Color rule = {52, 69, 87, 255};
static const Color paper = {232, 241, 252, 255};
static const Color muted = {157, 181, 202, 255};
static const Color cyan = {103, 239, 218, 255};
static const Color purple = {194, 169, 255, 255};

typedef struct {
  const char *input, *type, *reader, *snapshot;
  AnalysisFilter filter;
  RankCriterion rank;
} GuiOptions;

static int parse_options(int argc, char **argv, GuiOptions *options) {
  *options = (GuiOptions){.type = "auto", .reader = "auto", .filter = {.min_count = 1}};
  for (int i = 1; i < argc; i++) {
    const char *key = argv[i];
    if (i + 1 == argc) return 0;
    const char *value = argv[++i];
    if (!strcmp(key, "--input")) options->input = value;
    else if (!strcmp(key, "--type")) options->type = value;
    else if (!strcmp(key, "--reader")) options->reader = value;
    else if (!strcmp(key, "--restaurant")) options->filter.restaurant = value;
    else if (!strcmp(key, "--author")) options->filter.author = value;
    else if (!strcmp(key, "--from")) options->filter.from = value;
    else if (!strcmp(key, "--to")) options->filter.to = value;
    else if (!strcmp(key, "--snapshot")) options->snapshot = value;
    else if (!strcmp(key, "--sort")) {
      if (!parse_rank_criterion(value, &options->rank)) return 0;
    } else if (!strcmp(key, "--min-count")) {
      char *end;
      unsigned long count = strtoul(value, &end, 10);
      if (!*value || *end || !count || count > 1000000) return 0;
      options->filter.min_count = (size_t)count;
    } else return 0;
  }
  const AnalysisFilter *filter = &options->filter;
  return options->input && ape_supported_type(options->type) &&
         (!strcmp(options->reader, "auto") || !strcmp(options->reader, "c") || !strcmp(options->reader, "python")) &&
         (!filter->from || valid_date(filter->from)) && (!filter->to || valid_date(filter->to)) &&
         (!filter->from || !filter->to || strcmp(filter->from, filter->to) <= 0);
}

static Font ui_font;

static int text_width(const char *text, int size) {
  return (int)ceilf(MeasureTextEx(ui_font, text, (float)size, 0).x);
}

static void label(const char *text, int x, int y, int size, Color color) {
  DrawTextEx(ui_font, text, (Vector2){(float)x, (float)y}, (float)size, 0, color);
}

static void clipped_text(const char *text, int x, int y, int width, int size, Color color) {
  if (text_width(text, size) <= width) {
    label(text, x, y, size, color);
    return;
  }
  char display[APE_FIELD];
  size_t length = 0;
  const char *next = text;
  int pixels = text_width("...", size);
  while (*next && length + 8 < sizeof(display)) {
    int bytes = 0;
    GetCodepointNext(next, &bytes);
    if (bytes <= 0) break;
    char glyph[8];
    memcpy(glyph, next, (size_t)bytes);
    glyph[bytes] = 0;
    pixels += text_width(glyph, size);
    if (pixels > width) break;
    memcpy(display + length, next, (size_t)bytes);
    length += (size_t)bytes;
    next += bytes;
  }
  memcpy(display + length, "...", 4);
  label(display, x, y, size, color);
}

static const char *criterion_label(RankCriterion rank) {
  static const char *const labels[] = {"Media", "Costo medio", "Visite", "Mediana", "Coerenza", "Stabilita mensile", "Da quanto manca"};
  return labels[rank];
}

static void summary(int x, int top, int width, const VenueStatistics *venue) {
  clipped_text(venue->name, x, top, width, 34, paper);
  label(TextFormat("%zu %s   /   Ultima visita: %s", venue->count,
                   venue->count == 1 ? "visita" : "visite", venue->last_visit),
           x, top + 49, 17, muted);
  const char *labels[] = {"Media", "Mediana", "Moda", "Costo medio"};
  char values[4][40];
  snprintf(values[0], sizeof(values[0]), "%.2f", venue->mean);
  snprintf(values[1], sizeof(values[1]), "%.2f", venue->median);
  if (isnan(venue->mode)) snprintf(values[2], sizeof(values[2]), "N/D");
  else snprintf(values[2], sizeof(values[2]), "%.2f", venue->mode);
  snprintf(values[3], sizeof(values[3]), "EUR %.2f", (double)venue->total / (100 * (double)venue->count));
  for (int i = 0; i < 4; i++) {
    int column = x + width * i / 4;
    label(labels[i], column, top + 93, 16, muted);
    clipped_text(values[i], column, top + 118, width / 4 - 10, 24, i == 0 ? cyan : paper);
  }
  DrawLine(x, top + 162, x + width, top + 162, rule);
}

static void histogram(int x, int top, int width, int height, const VenueStatistics *venue) {
  label("Distribuzione dei voti", x, top, 22, paper);
  label("Numero di visite per intervallo", x, top + 30, 16, muted);
  const char *intervals[] = {"0-<1", "1-<2", "2-<3", "3-<4", "4-5"};
  size_t maximum = 1;
  for (size_t i = 0; i < 5; i++)
    if (venue->rating_bins[i] > maximum) maximum = venue->rating_bins[i];
  int origin = top + height - 33, grid = height - 96, step = width / 5;
  for (int i = 0; i <= 4; i++)
    DrawLine(x, origin - grid * i / 4, x + width, origin - grid * i / 4, rule);
  for (int i = 0; i < 5; i++) {
    int center = x + step * i + step / 2;
    double fraction = (double)venue->rating_bins[i] / (double)maximum;
    int bar = (int)(fraction * grid);
    int bar_width = step / 2;
    DrawRectangle(center - bar_width / 2, origin - bar, bar_width, bar, i == 4 ? cyan : purple);
    const char *count = TextFormat("%zu", venue->rating_bins[i]);
    label(count, center - text_width(count, 16) / 2, origin - bar - 21, 16, paper);
    label(intervals[i], center - text_width(intervals[i], 16) / 2, origin + 12, 16, muted);
  }
}

static void draw(size_t selected, size_t offset, const VenueStatistics *venues, size_t count,
                 RankCriterion rank, int sidebar, int rows) {
  int width = GetScreenWidth(), height = GetScreenHeight();
  ClearBackground(background);
  label("Visit Ledger", 28, 24, 27, paper);
  DrawRectangleLines(width - 400, 19, 184, 38, rule);
  clipped_text(rank == RANK_LONGEST_AGO ? "Cambia criterio" : criterion_label(rank),
               width - 387, 29, 128, 16, paper);
  label("Tab", width - 249, 30, 14, muted);
  if (rank == RANK_LONGEST_AGO) DrawRectangle(width - 204, 19, 176, 38, rule);
  DrawRectangleLines(width - 204, 19, 176, 38, rule);
  label("Da quanto manca", width - 192, 29, 16, cyan);
  label("R", width - 51, 30, 14, muted);
  DrawLine(28, 69, width - 28, 69, rule);
  DrawRectangle(28, 92, sidebar, height - 121, panel);
  label("Classifica", 44, 108, 21, paper);
  size_t visible = count - offset;
  if (visible > (size_t)rows) visible = (size_t)rows;
  for (size_t i = 0; i < visible; i++) {
    size_t index = offset + i;
    int row = 153 + (int)i * 42;
    if (index == selected) {
      DrawRectangle(33, row, sidebar - 10, 38, rule);
      DrawRectangle(33, row, 3, 38, cyan);
    }
    clipped_text(venues[index].name, 46, row + 3, sidebar - 39, 17, index == selected ? cyan : paper);
    label(venues[index].last_visit, 46, row + 22, 14, muted);
  }
  int x = sidebar + 57, content = width - x - 28;
  if (!count) {
    label("Nessuna visita nei filtri scelti", x, 114, 22, paper);
    return;
  }
  summary(x, 101, content, &venues[selected]);
  histogram(x, 285, content, height - 353, &venues[selected]);
  label("Frecce e mouse per scegliere un locale", x, height - 41, 15, muted);
}

int main(int argc, char **argv) {
  SetTraceLogLevel(LOG_WARNING);
  GuiOptions options;
  if (argc == 2 && !strcmp(argv[1], "--help")) {
    puts("Usage: ape-gui --input FILE [--sort CRITERION] [--author NAME] [--snapshot PNG]");
    return 0;
  }
  if (!parse_options(argc, argv, &options)) {
    fputs("Visit Ledger: opzioni grafiche non valide; usa --help\n", stderr);
    return 2;
  }
  if (options.snapshot && (FileExists(options.snapshot) || DirectoryExists(options.snapshot) ||
                           !IsFileExtension(options.snapshot, ".png"))) {
    fputs("Visit Ledger: lo snapshot richiede un nuovo percorso .png\n", stderr);
    return 2;
  }
  char error[512];
  const char *prepared = ape_prepare_input(options.input, options.type, argv[0], options.reader, error, sizeof(error));
  Dataset data = {0};
  if (!prepared || !load_dataset(prepared, &data, error, sizeof(error))) {
    fprintf(stderr, "Visit Ledger: %s\n", error);
    return 2;
  }
  VenueStatistics *venues;
  size_t count;
  if (!analyze_venues(&data, &options.filter, options.rank, &venues, &count)) {
    fputs("Visit Ledger: memoria insufficiente\n", stderr);
    free_dataset(&data);
    return 2;
  }
  SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
  InitWindow(1120, 740, "Visit Ledger");
  if (!IsWindowReady()) {
    free(venues);
    free_dataset(&data);
    return 2;
  }
  char font_path[PATH_MAX];
  int glyphs[191];
  for (int i = 0; i < 95; i++) glyphs[i] = i + 32;
  for (int i = 95; i < 191; i++) glyphs[i] = i + 65;
  bool use_custom_font = ape_sibling_path(font_path, sizeof(font_path), argv[0], "assets/SpaceGrotesk.ttf")
      && FileExists(font_path);
  ui_font = use_custom_font ? LoadFontEx(font_path, 48, glyphs, 191) : GetFontDefault();
  if (!IsFontValid(ui_font)) ui_font = GetFontDefault();
  SetTextureFilter(ui_font.texture, TEXTURE_FILTER_BILINEAR);
  SetWindowMinSize(850, 620);
  SetTargetFPS(30);
  size_t selected = 0, offset = 0;
  int result = 0;
  while (!WindowShouldClose()) {
    int sidebar = GetScreenWidth() / 4, rows = (GetScreenHeight() - 194) / 42;
    if (IsKeyPressed(KEY_UP) && selected) selected--;
    if (IsKeyPressed(KEY_DOWN) && selected + 1 < count) selected++;
    Vector2 mouse = GetMousePosition();
    Rectangle sort_button = {(float)(GetScreenWidth() - 400), 19, 184, 38};
    Rectangle recent_button = {(float)(GetScreenWidth() - 204), 19, 176, 38};
    bool clicked = IsMouseButtonPressed(MOUSE_LEFT_BUTTON);
    bool recent = IsKeyPressed(KEY_R) || (clicked && CheckCollisionPointRec(mouse, recent_button));
    bool cycle = IsKeyPressed(KEY_TAB) || (clicked && CheckCollisionPointRec(mouse, sort_button));
    if (recent || cycle) {
      RankCriterion next = recent ? RANK_LONGEST_AGO : (RankCriterion)((options.rank + 1) % RANK_LONGEST_AGO);
      VenueStatistics *updated;
      size_t updated_count;
      if (!analyze_venues(&data, &options.filter, next, &updated, &updated_count)) {
        fputs("Visit Ledger: memoria insufficiente durante il riordino\n", stderr);
        result = 2;
        break;
      }
      free(venues);
      venues = updated;
      count = updated_count;
      options.rank = next;
      selected = 0;
      offset = 0;
    }
    if (mouse.x >= 28 && mouse.x < (float)(28 + sidebar) && mouse.y >= 153) {
      int row = (int)(mouse.y - 153) / 42;
      if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && row < rows && offset + (size_t)row < count)
        selected = offset + (size_t)row;
      float scroll = GetMouseWheelMove();
      if (scroll < 0 && selected + 1 < count) selected++;
      if (scroll > 0 && selected) selected--;
    }
    if (selected < offset) offset = selected;
    if (selected >= offset + (size_t)rows) offset = selected - (size_t)rows + 1;
    BeginDrawing();
    draw(selected, offset, venues, count, options.rank, sidebar, rows);
    EndDrawing();
    if (options.snapshot) {
      RenderTexture2D frame = LoadRenderTexture(GetScreenWidth(), GetScreenHeight());
      if (!IsRenderTextureValid(frame)) {
        result = 2;
        break;
      }
      BeginTextureMode(frame);
      draw(selected, offset, venues, count, options.rank, sidebar, rows);
      EndTextureMode();
      Image image = LoadImageFromTexture(frame.texture);
      if (IsImageValid(image)) {
        ImageFlipVertical(&image);
        result = ExportImage(image, options.snapshot) ? 0 : 2;
        UnloadImage(image);
      } else {
        result = 2;
      }
      UnloadRenderTexture(frame);
      break;
    }
  }
  if (ui_font.texture.id != GetFontDefault().texture.id) UnloadFont(ui_font);
  CloseWindow();
  free(venues);
  free_dataset(&data);
  return result;
}

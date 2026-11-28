#ifndef COMMON_H
#define COMMON_H

#include <mupdf/fitz.h>
#include <raylib.h>
#include <stdint.h>
#include <stdlib.h>

#define INPUT_LENGTH 256
#define INFO_LENGTH 256
#define INPUT_BAR_H 15
#define INFO_BAR_H 15
#define TOKEN_CACHE_SIZE 8

typedef struct {
  int level, page;
  char *title;
} toc_entry;

typedef struct {
  size_t count;
  size_t capacity;
  toc_entry *items;
} toc_entries;

typedef struct {
  fz_context *ctx;
  fz_document *doc;
  float *accum_page_h, *page_w, *page_h;
  uint32_t page_count;
  toc_entries TOC;
} document;

typedef struct {
  int page_num;
  Texture2D tex;
  float zoom;
  long long unsigned used;
} page;

typedef struct {
  float zoom;
  float *accum_page_h, *page_w, *page_h;
  page *pg_cache;
  long long unsigned tick;
  float dt, scroll, h_scroll, prev_scroll;
  uint32_t page_count;
  Rectangle area;
  Shader custom_color;
} renderer;

enum { MOD_NONE = 0, MOD_SHIFT = 1 << 0, MOD_CTRL = 1 << 1, MOD_ALT = 1 << 2 };

typedef struct {
  uint32_t mod;
  uint32_t key;
  uint32_t ch;
} token;

enum viewerMode { NORMAL_MODE, COMMAND_MODE, LISTVIEW_MODE };
typedef struct {
  uint32_t mode;
  char input[INPUT_LENGTH];
  Rectangle input_area, info_area, listview_area;
  int input_len;
  char info_message[INFO_LENGTH];
  renderer r;
  document doc;
  token pending[TOKEN_CACHE_SIZE];
  int pending_len;
} viewer;

union arg {
  int i;
  uint32_t u;
  float f;
  const void *v;
  const char *s;
};

enum binding_type { BIND_HOLD, BIND_PRESS };

struct bind {
  uint32_t mode;
  uint32_t type;
  uint32_t mod;
  char *ksym;
  union arg arg;
  void (*fn)(void *data);
};

void scroll_v(void *data);
void scroll_h(void *data);
void zoom(void *data);
void open_page_input(void *data);
void toc_open(void *data);
#endif

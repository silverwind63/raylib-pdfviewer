#include "viewer.h"
#include "fuzzy_match.h"
#include "nob.h"
#include <mupdf/fitz/context.h>
#include <mupdf/fitz/outline.h>
#include <raylib.h>
#include <stddef.h>
#include <stdint.h>

#define INPUT_LENGTH 256
#define INFO_LENGTH 256
#define INPUT_BAR_H 15
#define INFO_BAR_H 15

#define MAX(a, b) (((a) > (b)) ? (a) : (b))
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#define CLAMP(x, min, max) MIN(MAX((x), (min)), (max))

#define PAGE_CACHE_SIZE 8
#define GLSL_VERSION 330
#define CONTRAST 0.8f
#define STEPS 60.f
#define ZOOM_FACTOR 1.2f
#define PENDING_SIZE 16

#define TOC_ENTRY_H 15.f

#define COLOR_BACKGROUND GetColor(0x1e2326FF)
#define COLOR_FOREGROUND GetColor(0xd3c6aaFF)
#define COLOR_INFO_BAR GetColor(0x2e383cff)
#define COLOR_INFO_BAR_TEXT COLOR_FOREGROUND

typedef enum { zi, zo, eq } zoom_mode;
typedef enum { NORMAL_MODE, COMMAND_MODE, LISTVIEW_MODE, QUIT } viewerMode;

typedef struct {
    uint32_t level, page;
    char *title;
} toc_entry;

typedef struct {
    size_t count;
    size_t capacity;
    toc_entry *items;
} toc_entries;

typedef struct {
    unsigned long int used;
    int page_num;
    float zoom;
    Texture2D tex;
} page;

typedef struct {
    float scroll;
    char mark;
} mark;

typedef struct {
    fz_context *ctx;
    fz_document *doc;
    toc_entries toc;
    int *matched;
    uint32_t page_count;
    int selected_toc_entry;
    int toc_start, toc_finish;
    int matched_toc_entry;
    int matched_count;
    int matched_toc_start, matched_toc_finish;

    float *accum_page_h, *page_w, *page_h;
    page pg_cache[PAGE_CACHE_SIZE];
    long long unsigned tick;
    Shader custom_color;
    float dt, scroll, h_scroll, prev_scroll, zoom;

    Rectangle input_area, info_area, listview_area;
    char input[INPUT_LENGTH];
    char info_message[INFO_LENGTH];
    char pending[PENDING_SIZE];
    int input_len;
    int pending_len;
    int count;

    viewerMode mode;

    mark mark[36];
} viewer;

static viewer *v = NULL;

void get_toc(fz_outline *outline, int level) {
    for (fz_outline *ptr = outline; ptr; ptr = ptr->next) {
        toc_entry temp = (toc_entry){
            level,
            ptr->page.page >= 0
                ? fz_page_number_from_location(v->ctx, v->doc, ptr->page)
                : -1,
            strdup(ptr->title ? ptr->title : "untitled")};
        da_append(&(v->toc), temp);
        get_toc(ptr->down, level + 1);
    }
}

void init_document(char *input) {
    v->ctx = fz_new_context(NULL, NULL, FZ_STORE_DEFAULT);
    if (!v->ctx) {
        fprintf(stderr, "cannot create mupdf context\n");
        exit(EXIT_FAILURE);
    }

    fz_try(v->ctx) fz_register_document_handlers(v->ctx);
    fz_catch(v->ctx) {
        fz_report_error(v->ctx);
        fprintf(stderr, "cannot register document handlers\n");
        fz_drop_context(v->ctx);
        exit(EXIT_FAILURE);
    }

    fz_try(v->ctx) v->doc = fz_open_document(v->ctx, input);
    fz_catch(v->ctx) {
        fz_report_error(v->ctx);
        fprintf(stderr, "cannot open document\n");
        fz_drop_context(v->ctx);
        exit(EXIT_FAILURE);
    }

    fz_try(v->ctx) v->page_count = fz_count_pages(v->ctx, v->doc);
    fz_catch(v->ctx) {
        fz_report_error(v->ctx);
        fprintf(stderr, "cannot count number of pages\n");
        fz_drop_document(v->ctx, v->doc);
        fz_drop_context(v->ctx);
        exit(EXIT_FAILURE);
    }

    fz_outline *outline = fz_load_outline(v->ctx, v->doc);
    if (outline != NULL) {
        get_toc(outline, 0);
    }
    fz_drop_outline(v->ctx, outline);
    v->matched = malloc(sizeof(int) * v->toc.count);
}

void close_document() {
    fz_drop_document(v->ctx, v->doc);
    fz_drop_context(v->ctx);
    for (size_t i = 0; i < v->toc.count; i++) {
        free(v->toc.items[i].title);
    }
    da_free(v->toc);
    free(v->matched);
}

void get_custom_color(float result[16], Color bg, Color fg, float contrast) {
    float color[16] = {(float)bg.r / 255.f,
                       (float)fg.r / 255.f,
                       1.0f,
                       0.0f,
                       (float)bg.g / 255.f,
                       (float)fg.g / 255.f,
                       contrast * (1 - bg.g / 255.f),
                       contrast * (1 - fg.g / 255.f),
                       (float)bg.b / 255.f,
                       (float)fg.b / 255.f,
                       0.f,
                       1.f,
                       1.f,
                       1.f,
                       1.f,
                       1.f};
    float input_inverse[16] = {0, 1,  0, 0, -1, 1,  -1, 1,
                               1, -1, 0, 0, 0,  -1, 1,  0};
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            result[i * 4 + j] = 0;
            for (int k = 0; k < 4; k++) {
                result[i * 4 + j] +=
                    color[i * 4 + k] * input_inverse[k * 4 + j];
            }
        }
    }
}

void init_renderer() {
    v->zoom = 1.f;

    v->page_w = (float *)malloc(sizeof(float) * v->page_count);
    v->page_h = (float *)malloc(sizeof(float) * v->page_count);
    v->accum_page_h = (float *)malloc(sizeof(float) * v->page_count);

    float accum = 0;
    for (uint32_t i = 0; i < v->page_count; i++) {
        fz_page *page = fz_load_page(v->ctx, v->doc, i);
        fz_rect rec = fz_bound_page(v->ctx, page);
        fz_drop_page(v->ctx, page);
        accum += rec.y1;
        v->accum_page_h[i] = accum;
        v->page_w[i] = rec.x1;
        v->page_h[i] = rec.y1;
    }

    for (int i = 0; i < PAGE_CACHE_SIZE; i++) {
        v->pg_cache[i] = (page){.page_num = -1};
    }

    v->tick = 0;

    v->scroll = 0;
    v->h_scroll = 0;

    Color bg = COLOR_BACKGROUND;
    Color fg = COLOR_FOREGROUND;
    v->custom_color =
        LoadShader(0, TextFormat("resources/custom_colors.fs", GLSL_VERSION));
    int tran_vec_r_loc = GetShaderLocation(v->custom_color, "transform_vec_r");
    int tran_vec_g_loc = GetShaderLocation(v->custom_color, "transform_vec_g");
    int tran_vec_b_loc = GetShaderLocation(v->custom_color, "transform_vec_b");
    int tran_vec_a_loc = GetShaderLocation(v->custom_color, "transform_vec_a");

    float contrast = CONTRAST;
    float result[16];
    get_custom_color(result, bg, fg, contrast);
    Vector4 result_vecs[4];
    for (int i = 0; i < 4; i++) {
        result_vecs[i] = (Vector4){result[i * 4], result[i * 4 + 1],
                                   result[i * 4 + 2], result[i * 4 + 3]};
    }
    SetShaderValue(v->custom_color, tran_vec_r_loc, &result_vecs[0],
                   SHADER_UNIFORM_VEC4);
    SetShaderValue(v->custom_color, tran_vec_g_loc, &result_vecs[1],
                   SHADER_UNIFORM_VEC4);
    SetShaderValue(v->custom_color, tran_vec_b_loc, &result_vecs[2],
                   SHADER_UNIFORM_VEC4);
    SetShaderValue(v->custom_color, tran_vec_a_loc, &result_vecs[3],
                   SHADER_UNIFORM_VEC4);
}

void close_renderer() {
    free(v->accum_page_h);
    free(v->page_h);
    free(v->page_w);
    for (int i = 0; i < PAGE_CACHE_SIZE; i++) {
        if (v->pg_cache[i].tex.id) {
            UnloadTexture(v->pg_cache[i].tex);
        }
    }

    UnloadShader(v->custom_color);
}
uint32_t get_page_num() {
    uint32_t ret = 0;
    for (; ret < v->page_count && v->accum_page_h[ret] <= v->scroll; ret++)
        ;
    return ret;
}

uint32_t get_curr_toc_index() {
    uint32_t page_num = get_page_num();
    for (uint32_t i = 0; i < v->toc.count; i++) {
        if (v->toc.items[i].page > page_num) {
            return MAX((int)(i - 1), 0);
        }
    }
    return 0;
}

int get_page_texture_id(int page_num) {
    int victim = 0;
    for (int i = 0; i < PAGE_CACHE_SIZE; i++) {
        if (v->pg_cache[i].page_num == page_num &&
            v->pg_cache[i].zoom == v->zoom) {
            v->pg_cache[i].used = ++v->tick;
            return i;
        }
        if (v->pg_cache[i].used < v->pg_cache[victim].used) {
            victim = i;
        }
    }

    if (v->pg_cache[victim].tex.id) {
        UnloadTexture(v->pg_cache[victim].tex);
    }

    fz_pixmap *pix;
    fz_try(v->ctx) pix = fz_new_pixmap_from_page_number(
        v->ctx, v->doc, page_num, fz_scale(v->zoom, v->zoom),
        fz_device_rgb(v->ctx), 0);
    fz_catch(v->ctx) {
        fz_report_error(v->ctx);
        fprintf(stderr, "cannot render page\n");
        fz_drop_document(v->ctx, v->doc);
        fz_drop_context(v->ctx);
        exit(EXIT_FAILURE);
    }
    Image img = {
        .data = pix->samples,
        .width = fz_pixmap_width(v->ctx, pix),
        .height = fz_pixmap_height(v->ctx, pix),
        .mipmaps = 1,
        .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8,
    };
    v->pg_cache[victim].tex = LoadTextureFromImage(img);
    fz_drop_pixmap(v->ctx, pix);
    v->pg_cache[victim].page_num = page_num;
    v->pg_cache[victim].zoom = v->zoom;
    v->pg_cache[victim].used = ++v->tick;
    return victim;
}

void render_page() {
    uint32_t page_num = get_page_num();
    int page_id;

    BeginShaderMode(v->custom_color);
    for (uint32_t i = page_num;
         i < v->page_count && (v->accum_page_h[i] - v->page_h[i]) <
                                  v->scroll + GetScreenHeight() - INFO_BAR_H;
         i++) {
        page_id = get_page_texture_id(i);
        DrawTexture(v->pg_cache[page_id].tex,
                    (int)((GetScreenWidth() - v->page_w[i]) / 2 + v->h_scroll),
                    (int)(v->accum_page_h[i] - v->page_h[i] - v->scroll),
                    WHITE);
    }
    EndShaderMode();

    v->info_area = (Rectangle){0, GetScreenHeight() - INFO_BAR_H,
                               GetScreenWidth(), INFO_BAR_H};
    if (v->toc.count) {
        v->selected_toc_entry = get_curr_toc_index();
        DrawRectangleRec(v->info_area, COLOR_INFO_BAR);
        DrawText(TextFormat("[ %d / %d ] [ %s ]", page_num, v->page_count,
                            v->toc.items[v->selected_toc_entry].title),
                 (int)v->info_area.x + 2, (int)v->info_area.y + 2, 10,
                 COLOR_INFO_BAR_TEXT);
    } else {
        DrawRectangleRec(v->info_area, COLOR_INFO_BAR);
        DrawText(TextFormat("[ %d / %d ]", page_num, v->page_count),
                 (int)v->info_area.x + 2, (int)v->info_area.y + 2, 10,
                 COLOR_INFO_BAR_TEXT);
    }
}

void draw_toc() {
    if (v->input_len) {
        int index = 0;
        memset(v->matched, -1, sizeof(int) * v->toc.count);
        for (size_t i = 0; i < v->toc.count; i++) {
            if (fuzzy_match(v->input, v->toc.items[i].title) != INT32_MIN) {
                v->matched[index++] = i;
            }
        }
        v->matched_count = index;
        while (v->matched_toc_entry > v->matched_toc_finish) {
            v->matched_toc_start++;
            v->matched_toc_finish++;
        }
        while (v->matched_toc_entry < v->matched_toc_start &&
               v->matched_toc_start > 0) {
            v->matched_toc_start--;
            v->matched_toc_finish--;
        }
        for (index = 0; index < v->matched_count; index++) {
            Rectangle entry_area = {
                0, TOC_ENTRY_H * (index - v->matched_toc_start) + INPUT_BAR_H,
                GetScreenWidth(), TOC_ENTRY_H};
            DrawRectangleRec(entry_area, (v->matched_toc_entry == index)
                                             ? COLOR_FOREGROUND
                                             : COLOR_INFO_BAR);
            DrawText(v->toc.items[v->matched[index]].title,
                     v->toc.items[v->matched[index]].level * 10 +
                         (int)entry_area.x + 2,
                     (int)entry_area.y + 2, 10,
                     (v->matched_toc_entry) == index ? COLOR_BACKGROUND
                                                     : COLOR_INFO_BAR_TEXT);
            int width = MeasureText(
                TextFormat("[ %d ]", v->toc.items[v->matched[index]].page), 10);
            DrawText(TextFormat("[ %d ]", v->toc.items[v->matched[index]].page),
                     (int)entry_area.width - width - 2, (int)entry_area.y + 2,
                     10,
                     (v->matched_toc_entry) == index ? COLOR_BACKGROUND
                                                     : COLOR_INFO_BAR_TEXT);
        }
        DrawRectangleRec((Rectangle){0, 0, GetScreenWidth(), INPUT_BAR_H},
                         COLOR_BACKGROUND);
        DrawText(v->input, 2, 2, 10, WHITE);
    } else {
        if (v->selected_toc_entry + 3 > v->toc_finish) {
            v->toc_start++;
            v->toc_finish++;
        } else if (v->selected_toc_entry < v->toc_start && v->toc_start > 0) {
            v->toc_start--;
            v->toc_finish--;
        }
        for (int i = 0; i < v->toc.count; i++) {
            Rectangle entry_area = {
                0, TOC_ENTRY_H * (i - v->toc_start) + INPUT_BAR_H,
                GetScreenWidth(), TOC_ENTRY_H};
            DrawRectangleRec(entry_area, (v->selected_toc_entry == i)
                                             ? COLOR_FOREGROUND
                                             : COLOR_INFO_BAR);
            DrawText(v->toc.items[i].title,
                     v->toc.items[i].level * 10 + (int)entry_area.x + 2,
                     (int)entry_area.y + 2, 10,
                     (v->selected_toc_entry) == i ? COLOR_BACKGROUND
                                                  : COLOR_INFO_BAR_TEXT);
            int width =
                MeasureText(TextFormat("[ %d ]", v->toc.items[i].page), 10);
            DrawText(TextFormat("[ %d ]", v->toc.items[i].page),
                     (int)entry_area.width - width - 2, (int)entry_area.y + 2,
                     10,
                     (v->selected_toc_entry) == i ? COLOR_BACKGROUND
                                                  : COLOR_INFO_BAR_TEXT);
        }
        DrawRectangleRec((Rectangle){0, 0, GetScreenWidth(), INPUT_BAR_H},
                         COLOR_BACKGROUND);
        DrawText(v->input, 2, 2, 10, WHITE);
    }
}

void scroll_page(bool down, bool vert) {
    uint32_t page_num;
    float steps = 0;
    if (down) {
        steps = STEPS;
    } else {
        steps = -STEPS;
    }

    page_num = get_page_num();
    if (vert) {
        v->scroll = CLAMP(v->scroll + steps, 0,
                          v->accum_page_h[v->page_count - 1] -
                              (GetScreenHeight() - INFO_BAR_H));
    } else {
        if (v->page_w[page_num] <= GetScreenWidth()) {
            v->h_scroll =
                CLAMP(v->h_scroll + steps,
                      (v->page_w[page_num] - (float)GetScreenWidth()) / 2,
                      ((float)GetScreenWidth() - v->page_w[page_num]) / 2);
        } else if (v->page_w[page_num] > GetScreenWidth()) {
            v->h_scroll =
                CLAMP(v->h_scroll + steps,
                      (GetScreenWidth() - v->page_w[page_num]) / 2,
                      (v->page_w[page_num] - (float)GetScreenWidth()) / 2);
        }
    }
}

void zoom_viewer(zoom_mode zm) {
    uint32_t page_num = get_page_num();
    float eq_zoom_factor;
    float frac =
        (v->scroll - (v->accum_page_h[page_num] - v->page_h[page_num])) /
        v->page_h[page_num];
    float frac_h = v->h_scroll / v->page_w[page_num];
    switch (zm) {
    case zi:
        v->zoom *= ZOOM_FACTOR;
        break;
    case zo:
        v->zoom /= ZOOM_FACTOR;
        break;
    case eq:
        eq_zoom_factor = ((float)GetScreenWidth() / v->page_w[page_num]);
        v->zoom *= eq_zoom_factor;
        break;
    }
    float accum = 0;
    for (uint32_t i = 0; i < v->page_count; i++) {
        if (zm == eq) {
            accum += v->page_h[i] * eq_zoom_factor;
            v->accum_page_h[i] = accum;
            v->page_w[i] *= eq_zoom_factor;
            v->page_h[i] *= eq_zoom_factor;
        } else if (zm == zo) {
            accum += v->page_h[i] / ZOOM_FACTOR;
            v->accum_page_h[i] = accum;
            v->page_w[i] /= ZOOM_FACTOR;
            v->page_h[i] /= ZOOM_FACTOR;
        } else {
            accum += v->page_h[i] * ZOOM_FACTOR;
            v->accum_page_h[i] = accum;
            v->page_w[i] *= ZOOM_FACTOR;
            v->page_h[i] *= ZOOM_FACTOR;
        }
    }
    v->scroll = (v->accum_page_h[page_num] - v->page_h[page_num]) +
                frac * v->page_h[page_num];
    v->h_scroll = frac_h * v->page_w[page_num];
    if (v->page_w[page_num] <= GetScreenWidth()) {
        v->h_scroll = CLAMP(
            v->h_scroll, (v->page_w[page_num] - (float)GetScreenWidth()) / 2,
            ((float)GetScreenWidth() - v->page_w[page_num]) / 2);
    } else if (v->page_w[page_num] > GetScreenWidth()) {
        v->h_scroll =
            CLAMP(v->h_scroll, (GetScreenWidth() - v->page_w[page_num]) / 2,
                  (v->page_w[page_num] - (float)GetScreenWidth()) / 2);
    }
}

void goto_page(uint32_t page_num) {
    if (page_num < v->page_count) {
        v->scroll = CLAMP(v->accum_page_h[page_num] - v->page_h[page_num], 0,
                          v->accum_page_h[v->page_count - 1] -
                              (GetScreenHeight() - INFO_BAR_H));
    }
}

void set_mark(char c) {
    int seat;
    if (c <= '9' && c >= '0') {
        seat = c - '0';
    } else if (c <= 'z' && c >= 'a') {
        seat = 10 + c - 'a';
    } else {
        return;
    }
    v->mark[seat].scroll = v->scroll;
}

void goto_mark(char c) {
    int seat;
    if (c <= '9' && c >= '0') {
        seat = c - '0';
    } else if (c <= 'z' && c >= 'a') {
        seat = 10 + c - 'a';
    } else {
        return;
    }
    v->scroll = v->mark[seat].scroll;
}

bool isprefix(char *pending) {
    const char *cmds[] = {"gg", "gm", "m"};
    for (uint32_t i = 0; i < sizeof(cmds) / sizeof(*cmds); i++) {
        if (strncmp(cmds[i], pending, strlen(pending)) == 0) {
            return true;
        }
    }
    return false;
}

void handle_key_input() {
    if (v->mode == NORMAL_MODE) {
        int c;
        while ((c = GetCharPressed())) {
            if ((v->pending_len == 0 && c >= '1' && c <= '9') ||
                (v->count && c == '0' && v->pending_len == 0)) {
                v->count = v->count * 10 + c - '0';
                continue;
            } else if (v->pending_len < PENDING_SIZE - 1) {
                v->pending[v->pending_len++] = c;
                v->pending[v->pending_len] = 0;
            }
        }
        if (strcmp(v->pending, "j") == 0) {
            scroll_page(true, true);
        } else if (strcmp(v->pending, "k") == 0) {
            scroll_page(false, true);
        } else if (strcmp(v->pending, "l") == 0) {
            scroll_page(true, false);
        } else if (strcmp(v->pending, "h") == 0) {
            scroll_page(false, false);
        } else if (strcmp(v->pending, "-") == 0) {
            zoom_viewer(zo);
        } else if (strcmp(v->pending, "+") == 0) {
            zoom_viewer(zi);
        } else if (strcmp(v->pending, "=") == 0) {
            zoom_viewer(eq);
        } else if (v->count && strcmp(v->pending, "g") == 0) {
            goto_page(v->count);
            v->count = 0;
        } else if (strcmp(v->pending, "G") == 0) {
            goto_page(v->page_count - 1);
        } else if (strcmp(v->pending, "t") == 0) {
            v->toc_start = 0;
            v->toc_finish =
                ((float)GetScreenHeight() - INPUT_BAR_H) / TOC_ENTRY_H;
            v->toc_start = v->selected_toc_entry;
            v->toc_finish += v->toc_start;
            v->matched_toc_start = v->toc_start;
            v->matched_toc_finish = v->toc_finish;
            v->mode = LISTVIEW_MODE;
            v->input_len = 0;
            memset(v->input, 0, sizeof(char) * INPUT_LENGTH);
            memset(v->matched, -1, sizeof(int) * v->toc.count);
            v->matched_count = 0;
        } else if (strcmp(v->pending, "gg") == 0) {
            goto_page(0);
        } else if (v->pending_len == 2 && v->pending[0] == 'm') {
            set_mark(v->pending[1]);
        } else if (v->pending_len == 3 && v->pending[0] == 'g' &&
                   v->pending[1] == 'm') {
            goto_mark(v->pending[2]);
        } else if (isprefix(v->pending)) {
            return;
        } else if (strcmp(v->pending, "q") == 0) {
            v->mode = QUIT;
        }
    } else if (v->mode == LISTVIEW_MODE) {
        if (IsKeyPressed(KEY_ESCAPE)) {
            v->mode = NORMAL_MODE;
        }
        if ((IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) &&
            IsKeyDown(KEY_N)) {
            if (v->input_len) {
                v->matched_toc_entry =
                    CLAMP(v->matched_toc_entry + 1, 0, v->matched_count - 1);
            } else {
                v->selected_toc_entry =
                    CLAMP(v->selected_toc_entry + 1, 0, v->toc.count - 1);
            }
        }
        if ((IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) &&
            IsKeyDown(KEY_P)) {
            if (v->input_len) {
                v->matched_toc_entry =
                    CLAMP(v->matched_toc_entry - 1, 0, v->matched_count - 1);
            } else {
                v->selected_toc_entry =
                    CLAMP(v->selected_toc_entry - 1, 0, v->toc.count - 1);
            }
        }
        if ((IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) &&
            IsKeyPressed(KEY_M)) {
            if (v->input_len) {
                v->selected_toc_entry = v->matched[v->matched_toc_entry];
                goto_page(v->toc.items[v->matched[v->matched_toc_entry]].page);
            } else {
                goto_page(v->toc.items[v->selected_toc_entry].page);
            }
            v->mode = NORMAL_MODE;
        }

        int key = GetCharPressed();

        while (key > 0) {
            if ((key >= 32) && (key <= 125) && (v->input_len < INPUT_LENGTH)) {
                v->input[v->input_len++] = (char)key;
                v->input[v->input_len] = '\0';
            }

            key = GetCharPressed();
        }

        if (IsKeyDown(KEY_BACKSPACE)) {
            v->input_len--;
            if (v->input_len < 0) {
                v->input_len = 0;
            }
            v->input[v->input_len] = '\0';
        }
    }

    v->pending_len = 0;
    v->pending[0] = 0;
}

void viewer_init(char *input) {
    v = malloc(sizeof(*v));
    memset(v, 0, sizeof(*v));

    v->mode = NORMAL_MODE;
    v->input_len = 0;

    init_document(input);
    init_renderer();

    v->pending_len = 0;
    for (int i = 0; i < 36; i++) {
        v->mark[i].scroll = 0;
    }
    v->count = 0;

    v->selected_toc_entry = 0;
    SetExitKey(KEY_NULL);
}

void viewer_close() {
    close_document();
    close_renderer();
}

bool viewer_update() {
    handle_key_input();
    BeginDrawing();
    ClearBackground(GetColor(0x000000ff));
    if (v->mode == NORMAL_MODE) {
        render_page();
    } else if (v->mode == LISTVIEW_MODE) {
        draw_toc();
    } else if (v->mode == COMMAND_MODE) {
    } else if (v->mode == QUIT) {
        return false;
    }
    EndDrawing();
    return true;
}

#ifndef CONFIG_H_
#define CONFIG_H_
#define MAX_KEY_LEN 2
#define MAX_KEY_AFTER_MOD 2
#include "common.h"
#include <raylib.h>
enum { BG_COLOR = 0, FG_COLOR };
static const uint32_t color_table[16] = {
    0x1e2326ff, /* Background */
    0xd3c6aaff, /* Foreground */
};

static struct bind binds[] = {
    {NORMAL_MODE, BIND_PRESS, MOD_NONE, "j", {.f = 60.f}, scroll_v},
    {NORMAL_MODE, BIND_PRESS, MOD_NONE, "k", {.f = -60.f}, scroll_v},
    {NORMAL_MODE, BIND_PRESS, MOD_NONE, "l", {.f = 60.f}, scroll_h},
    {NORMAL_MODE, BIND_PRESS, MOD_NONE, "h", {.f = -60.f}, scroll_h},
    {NORMAL_MODE, BIND_PRESS, MOD_NONE, "gp", {.v = NULL}, scroll_h},
    // {NORMAL_MODE, BIND_PRESS, "gp", {.f = -60.f}, scroll_h},
    // {NORMAL_MODE, BIND_PRESS, "gp", {.f = -60.f}, scroll_h},
};
#endif

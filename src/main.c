#include <gint/display.h>
#include <gint/keyboard.h>
#include <gint/timer.h>
#include <gint/clock.h>
#include <stdbool.h>
#include <stdio.h>

#define SCREEN_W 320
#define SCREEN_H 528
#define HUD_TOP  46
#define HUD_BOT  468

#define COLS 24
#define ROWS 24
#define TILE 24

enum {
    T_GRASS = 0,
    T_ROAD,
    T_HOUSE,
    T_SHOP,
    T_POWER,
    T_PARK
};

static const char *TOOL_NAMES[] = {
    "Bulldoze ($5)",
    "Road ($10)",
    "House ($50)",
    "Shop ($120)",
    "Power ($250)",
    "Park ($40)"
};

static const int TOOL_COSTS[] = { 5, 10, 50, 120, 250, 40 };

static uint8_t grid[ROWS][COLS];
static bool powered[ROWS][COLS];
static bool road_access[ROWS][COLS];

static int cam_x = 0, cam_y = 0;
static int cur_x = 4, cur_y = 4;
static int selected_tool = T_ROAD;

static int cash = 600;
static int population = 0;
static int power_cap = 0;
static int power_used = 0;
static int net_income = 0;
static int day = 1;

static volatile bool tick_flag = false;

static int on_tick(void) {
    tick_flag = true;
    return TIMER_CONTINUE;
}

static bool has_adjacent_road(int r, int c) {
    const int dr[4] = {-1, 1, 0, 0};
    const int dc[4] = {0, 0, -1, 1};
    for (int i = 0; i < 4; i++) {
        int nr = r + dr[i], nc = c + dc[i];
        if (nr >= 0 && nr < ROWS && nc >= 0 && nc < COLS) {
            if (grid[nr][nc] == T_ROAD) return true;
        }
    }
    return false;
}

static void update_city_stats(void) {
    power_cap = 0;
    power_used = 0;
    population = 0;
    net_income = 0;

    int q_r[ROWS * COLS];
    int q_c[ROWS * COLS];
    int head = 0, tail = 0;

    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            powered[r][c] = false;
            road_access[r][c] = has_adjacent_road(r, c);
            if (grid[r][c] == T_POWER) {
                powered[r][c] = true;
                power_cap += 12;
                q_r[tail] = r;
                q_c[tail] = c;
                tail++;
            }
        }
    }

    const int dr[4] = {-1, 1, 0, 0};
    const int dc[4] = {0, 0, -1, 1};

    while (head < tail) {
        int r = q_r[head];
        int c = q_c[head];
        head++;

        for (int i = 0; i < 4; i++) {
            int nr = r + dr[i], nc = c + dc[i];
            if (nr >= 0 && nr < ROWS && nc >= 0 && nc < COLS) {
                if (!powered[nr][nc] && grid[nr][nc] != T_GRASS) {
                    powered[nr][nc] = true;
                    q_r[tail] = nr;
                    q_c[tail] = nc;
                    tail++;
                }
            }
        }
    }

    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            uint8_t t = grid[r][c];
            if (t == T_ROAD) {
                net_income -= 1;
            } else if (t == T_POWER) {
                net_income -= 15;
            } else if (t == T_PARK) {
                net_income -= 2;
            } else if (t == T_HOUSE) {
                power_used += 1;
                if (powered[r][c] && road_access[r][c] && power_used <= power_cap) {
                    population += 15;
                    net_income += 8;
                }
            } else if (t == T_SHOP) {
                power_used += 2;
                if (powered[r][c] && road_access[r][c] && power_used <= power_cap && population >= 15) {
                    net_income += 22;
                }
            }
        }
    }
}

static void draw_tile(int r, int c, int sx, int sy) {
    uint8_t t = grid[r][c];

    drect(sx, sy, sx + TILE - 1, sy + TILE - 1, C_RGB(7, 21, 7));
    dpixel(sx + 5, sy + 6, C_RGB(4, 15, 4));
    dpixel(sx + 17, sy + 18, C_RGB(4, 15, 4));

    if (t == T_ROAD) {
        drect(sx, sy, sx + TILE - 1, sy + TILE - 1, C_RGB(9, 9, 10));
        drect(sx + 10, sy + 10, sx + 13, sy + 13, C_RGB(28, 28, 10));
        if (r > 0 && grid[r-1][c] == T_ROAD) drect(sx + 11, sy, sx + 12, sy + 8, C_WHITE);
        if (r < ROWS-1 && grid[r+1][c] == T_ROAD) drect(sx + 11, sy + 15, sx + 12, sy + 23, C_WHITE);
        if (c > 0 && grid[r][c-1] == T_ROAD) drect(sx, sy + 11, sx + 8, sy + 12, C_WHITE);
        if (c < COLS-1 && grid[r][c+1] == T_ROAD) drect(sx + 15, sy + 11, sx + 23, sy + 12, C_WHITE);
    }
    else if (t == T_HOUSE) {
        drect(sx + 4, sy + 9, sx + 19, sy + 21, C_RGB(26, 24, 20));
        drect(sx + 3, sy + 4, sx + 20, sy + 9, C_RGB(24, 6, 6));
        color_t win = (powered[r][c] && power_used <= power_cap) ? C_RGB(31, 29, 8) : C_RGB(6, 6, 8);
        drect(sx + 6, sy + 12, sx + 9, sy + 15, win);
        drect(sx + 14, sy + 12, sx + 17, sy + 15, win);
        drect(sx + 10, sy + 16, sx + 13, sy + 21, C_RGB(14, 8, 4));
    }
    else if (t == T_SHOP) {
        drect(sx + 2, sy + 5, sx + 21, sy + 21, C_RGB(10, 16, 28));
        drect(sx + 2, sy + 5, sx + 21, sy + 9, C_RGB(30, 14, 2));
        color_t win = (powered[r][c] && power_used <= power_cap) ? C_RGB(20, 31, 31) : C_RGB(5, 8, 12);
        drect(sx + 4, sy + 12, sx + 19, sy + 18, win);
    }
    else if (t == T_POWER) {
        drect(sx + 3, sy + 8, sx + 20, sy + 21, C_RGB(16, 16, 18));
        drect(sx + 6, sy + 3, sx + 12, sy + 10, C_RGB(22, 22, 24));
        drect(sx + 14, sy + 12, sx + 18, sy + 18, C_RGB(31, 24, 0));
    }
    else if (t == T_PARK) {
        drect(sx + 4, sy + 4, sx + 10, sy + 10, C_RGB(2, 14, 2));
        drect(sx + 13, sy + 12, sx + 20, sy + 19, C_RGB(2, 14, 2));
        drect(sx + 9, sy + 9, sx + 14, sy + 14, C_RGB(8, 22, 31));
    }

    if (t == T_HOUSE || t == T_SHOP) {
        if (!road_access[r][c] || !powered[r][c] || power_used > power_cap) {
            drect(sx + 16, sy + 1, sx + 22, sy + 7, C_RED);
            dtext(sx + 18, sy + 1, C_WHITE, "!");
        }
    }
}

static void draw_ui(void) {
    dclear(C_RGB(3, 4, 6));

    int view_cols = SCREEN_W / TILE + 1;
    int view_rows = (HUD_BOT - HUD_TOP) / TILE + 1;

    for (int vr = 0; vr < view_rows; vr++) {
        int r = cam_y + vr;
        if (r >= ROWS) break;
        for (int vc = 0; vc < view_cols; vc++) {
            int c = cam_x + vc;
            if (c >= COLS) break;
            int sx = vc * TILE;
            int sy = HUD_TOP + vr * TILE;
            draw_tile(r, c, sx, sy);

            if (r == cur_y && c == cur_x) {
                drect_border(sx, sy, sx + TILE - 1, sy + TILE - 1, C_NONE, 2, C_WHITE);
            }
        }
    }

    drect(0, 0, SCREEN_W - 1, HUD_TOP - 1, C_RGB(4, 6, 10));
    dline(0, HUD_TOP - 1, SCREEN_W - 1, HUD_TOP - 1, C_RGB(14, 18, 24));

    dprint(6, 5, C_RGB(12, 31, 12), "$%d (%+d/d)", cash, net_income);
    dprint(185, 5, C_WHITE, "Pop: %d", population);
    dprint(6, 24, C_RGB(31, 26, 8), "Pwr: %d/%d", power_used, power_cap);
    dprint(185, 24, C_RGB(18, 22, 28), "Day %d", day);

    drect(0, HUD_BOT, SCREEN_W - 1, SCREEN_H - 1, C_RGB(4, 6, 10));
    dline(0, HUD_BOT, SCREEN_W - 1, HUD_BOT, C_RGB(14, 18, 24));

    dprint(8, HUD_BOT + 4, C_WHITE, "Tool: %s", TOOL_NAMES[selected_tool]);

    const char *labels[6] = { "DEL", "ROAD", "HOME", "SHOP", "PWR", "PARK" };
    int btn_w = 50;
    for (int i = 0; i < 6; i++) {
        int bx = 5 + i * 52;
        int by = HUD_BOT + 22;
        color_t bg = (selected_tool == i) ? C_RGB(6, 16, 30) : C_RGB(8, 10, 14);
        color_t bd = (selected_tool == i) ? C_WHITE : C_RGB(14, 16, 20);
        drect_border(bx, by, bx + btn_w - 1, by + 32, bg, 1, bd);
        dtext(bx + 8, by + 11, C_WHITE, labels[i]);
    }

    dupdate();
}

static void place_at(int r, int c) {
    if (r < 0 || r >= ROWS || c < 0 || c >= COLS) return;

    if (selected_tool == T_GRASS) {
        if (grid[r][c] != T_GRASS && cash >= TOOL_COSTS[T_GRASS]) {
            cash -= TOOL_COSTS[T_GRASS];
            grid[r][c] = T_GRASS;
            update_city_stats();
        }
    } else {
        int cost = TOOL_COSTS[selected_tool];
        if (grid[r][c] == T_GRASS && cash >= cost) {
            cash -= cost;
            grid[r][c] = selected_tool;
            update_city_stats();
        }
    }
}

static void keep_cursor_in_view(void) {
    int vis_cols = SCREEN_W / TILE;
    int vis_rows = (HUD_BOT - HUD_TOP) / TILE;
    if (cur_x < cam_x) cam_x = cur_x;
    if (cur_x >= cam_x + vis_cols) cam_x = cur_x - vis_cols + 1;
    if (cur_y < cam_y) cam_y = cur_y;
    if (cur_y >= cam_y + vis_rows) cam_y = cur_y - vis_rows + 1;
}

int main(void) {
    grid[4][3] = T_POWER;
    grid[5][2] = T_ROAD;
    grid[5][3] = T_ROAD;
    grid[5][4] = T_ROAD;
    grid[5][5] = T_ROAD;
    update_city_stats();

    int timer_id = timer_configure(TIMER_ANY, 2000000, GINT_CALL(on_tick));
    if (timer_id >= 0) timer_start(timer_id);

    int last_touch_x = -1, last_touch_y = -1;
    bool dragging = false;

        bool dirty = true;

    while (1) {
        if (tick_flag) {
            tick_flag = false;
            day++;
            cash += net_income;
            if (cash < 0) cash = 0;
            dirty = true;
        }

        if (dirty) {
            draw_ui();
            dirty = false;
        }

        key_event_t ev = pollevent();
        while (ev.type != KEYEV_NONE) {
            if (ev.type == KEYEV_DOWN) {
                if (ev.key == KEY_EXIT || ev.key == KEY_CLEAR) {
                    if (timer_id >= 0) timer_stop(timer_id);
                    return 1;
                }
                if (ev.key == KEY_LEFT && cur_x > 0) { cur_x--; keep_cursor_in_view(); dirty = true; }
                if (ev.key == KEY_RIGHT && cur_x < COLS - 1) { cur_x++; keep_cursor_in_view(); dirty = true; }
                if (ev.key == KEY_UP && cur_y > 0) { cur_y--; keep_cursor_in_view(); dirty = true; }
                if (ev.key == KEY_DOWN && cur_y < ROWS - 1) { cur_y++; keep_cursor_in_view(); dirty = true; }
                if (ev.key == KEY_0) { selected_tool = T_GRASS; dirty = true; }
                if (ev.key == KEY_1) { selected_tool = T_ROAD; dirty = true; }
                if (ev.key == KEY_2) { selected_tool = T_HOUSE; dirty = true; }
                if (ev.key == KEY_3) { selected_tool = T_SHOP; dirty = true; }
                if (ev.key == KEY_4) { selected_tool = T_POWER; dirty = true; }
                if (ev.key == KEY_5) { selected_tool = T_PARK; dirty = true; }
                if (ev.key == KEY_EXE) { place_at(cur_y, cur_x); dirty = true; }
            }
            else if (ev.type == KEYEV_TOUCH_DOWN || ev.type == KEYEV_TOUCH_DRAG) {
                if (ev.y >= HUD_BOT + 20) {
                    int idx = (ev.x - 5) / 52;
                    if (idx >= 0 && idx < 6 && selected_tool != idx) {
                        selected_tool = idx;
                        dirty = true;
                    }
                }
                else if (ev.y >= HUD_TOP && ev.y < HUD_BOT) {
                    int c = cam_x + (ev.x / TILE);
                    int r = cam_y + ((ev.y - HUD_TOP) / TILE);
                    if (r >= 0 && r < ROWS && c >= 0 && c < COLS) {
                        cur_x = c;
                        cur_y = r;
                        place_at(r, c);
                        dirty = true;
                    }
                }
            }
            ev = pollevent_timeout(0);
        }
    }

    if (timer_id >= 0) timer_stop(timer_id);
    return 1;
}

#include <gint/display.h>
#include <gint/keyboard.h>
#include <gint/timer.h>
#include <gint/clock.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#define SCREEN_W 320
#define SCREEN_H 528
#define HUD_TOP  54
#define HUD_BOT  454

#define COLS 28
#define ROWS 28
#define TILE 22

/* Tile base types */
enum {
    T_GRASS = 0,
    T_WATER_TILE,
    T_ROAD,
    T_ZONE_R,
    T_ZONE_C,
    T_ZONE_I,
    T_POWER,
    T_WATER_TWR,
    T_POLICE,
    T_PARK
};

/* Toolbar tools */
enum {
    TOOL_BULL = 0,
    TOOL_ROAD,
    TOOL_R,
    TOOL_C,
    TOOL_I,
    TOOL_PWR,
    TOOL_WTR,
    TOOL_POL,
    TOOL_PARK,
    TOOL_COUNT
};

static const char *TOOL_LABELS[TOOL_COUNT] = {
    "DEL", "ROAD", "RES", "COM", "IND", "PWR", "WTR", "POL", "PRK"
};

static const char *TOOL_NAMES[TOOL_COUNT] = {
    "Bulldoze ($5)",
    "Road ($10)",
    "Res Zone ($20)",
    "Com Zone ($25)",
    "Ind Zone ($25)",
    "Power Plant ($300)",
    "Water Tower ($150)",
    "Police Dept ($200)",
    "City Park ($40)"
};

static const int TOOL_COSTS[TOOL_COUNT] = { 5, 10, 20, 25, 25, 300, 150, 200, 40 };

static uint8_t grid[ROWS][COLS];
static uint8_t density[ROWS][COLS];   /* 0 = empty lot, 1..3 = building levels */
static uint8_t pollution[ROWS][COLS];
static bool powered[ROWS][COLS];
static bool watered[ROWS][COLS];
static bool road_ok[ROWS][COLS];
static bool policed[ROWS][COLS];

static int cam_x = 0, cam_y = 0;
static int cur_x = 6, cur_y = 6;
static int tool = TOOL_ROAD;

static int cash = 2500;
static int pop_r = 0, pop_c = 0, pop_i = 0;
static int pwr_used = 0, pwr_cap = 0;
static int wtr_used = 0, wtr_cap = 0;
static int tax_rate = 7; /* 1% to 15% */
static int net_income = 0;
static int year = 2000, month = 1;

/* RCI Demand (-100 to +100) */
static int dem_r = 60, dem_c = 20, dem_i = 40;

static char ticker[64] = "Welcome Mayor! Zone R/C/I and connect Power & Water.";
static volatile bool sim_tick = false;

static int on_timer(void) {
    sim_tick = true;
    return TIMER_CONTINUE;
}

static int clamp(int v, int lo, int hi) {
    return (v < lo) ? lo : (v > hi ? hi : v);
}

static bool adj_road(int r, int c) {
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

static void run_simulation(bool advance_month) {
    pwr_cap = 0; pwr_used = 0;
    wtr_cap = 0; wtr_used = 0;
    pop_r = 0; pop_c = 0; pop_i = 0;
    net_income = 0;

    int q_r[ROWS * COLS], q_c[ROWS * COLS];
    int head = 0, tail = 0;

    /* Reset maps */
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            powered[r][c] = false;
            watered[r][c] = false;
            policed[r][c] = false;
            pollution[r][c] = 0;
            road_ok[r][c] = adj_road(r, c);

            if (grid[r][c] == T_POWER) {
                powered[r][c] = true;
                pwr_cap += 35;
                q_r[tail] = r; q_c[tail] = c; tail++;
            } else if (grid[r][c] == T_WATER_TWR) {
                wtr_cap += 40;
            }
        }
    }

    /* Power grid BFS across any non-empty tile */
    const int dr[4] = {-1, 1, 0, 0};
    const int dc[4] = {0, 0, -1, 1};
    while (head < tail) {
        int r = q_r[head], c = q_c[head];
        head++;
        for (int i = 0; i < 4; i++) {
            int nr = r + dr[i], nc = c + dc[i];
            if (nr >= 0 && nr < ROWS && nc >= 0 && nc < COLS) {
                uint8_t t = grid[nr][nc];
                if (!powered[nr][nc] && t != T_GRASS && t != T_WATER_TILE) {
                    powered[nr][nc] = true;
                    q_r[tail] = nr; q_c[tail] = nc; tail++;
                }
            }
        }
    }

    /* Water radius (6 tiles), Police radius (7 tiles), Industrial Pollution (4 tiles) */
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            uint8_t t = grid[r][c];
            if (t == T_WATER_TWR && powered[r][c]) {
                for (int rr = r - 6; rr <= r + 6; rr++) {
                    for (int cc = c - 6; cc <= c + 6; cc++) {
                        if (rr >= 0 && rr < ROWS && cc >= 0 && cc < COLS) {
                            if (abs(rr - r) + abs(cc - c) <= 7) watered[rr][cc] = true;
                        }
                    }
                }
            } else if (t == T_POLICE && powered[r][c]) {
                for (int rr = r - 7; rr <= r + 7; rr++) {
                    for (int cc = c - 7; cc <= c + 7; cc++) {
                        if (rr >= 0 && rr < ROWS && cc >= 0 && cc < COLS) {
                            policed[rr][cc] = true;
                        }
                    }
                }
            } else if (t == T_ZONE_I && density[r][c] > 0) {
                int smog = density[r][c] * 3;
                for (int rr = r - 3; rr <= r + 3; rr++) {
                    for (int cc = c - 3; cc <= c + 3; cc++) {
                        if (rr >= 0 && rr < ROWS && cc >= 0 && cc < COLS) {
                            int dist = abs(rr - r) + abs(cc - c);
                            if (dist <= 3) pollution[rr][cc] += (smog - dist);
                        }
                    }
                }
            } else if (t == T_PARK) {
                for (int rr = r - 2; rr <= r + 2; rr++) {
                    for (int cc = c - 2; cc <= c + 2; cc++) {
                        if (rr >= 0 && rr < ROWS && cc >= 0 && cc < COLS) {
                            if (pollution[rr][cc] > 2) pollution[rr][cc] -= 2;
                            else pollution[rr][cc] = 0;
                        }
                    }
                }
            }
        }
    }

    /* Count utility usage first */
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            uint8_t t = grid[r][c];
            uint8_t d = density[r][c];
            if (t == T_ZONE_R || t == T_ZONE_C || t == T_ZONE_I) {
                pwr_used += (d > 0 ? d : 1);
                wtr_used += d;
            }
        }
    }

    bool pwr_ok_global = (pwr_used <= pwr_cap);
    bool wtr_ok_global = (wtr_used <= wtr_cap);

    /* Zone growth & decay on monthly tick */
    int high_smog_homes = 0;
    int unpoliced_zones = 0;

    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            uint8_t t = grid[r][c];
            uint8_t d = density[r][c];

            if (t == T_ROAD) net_income -= 1;
            else if (t == T_POWER) net_income -= 25;
            else if (t == T_WATER_TWR) net_income -= 15;
            else if (t == T_POLICE) net_income -= 20;
            else if (t == T_PARK) net_income -= 3;

            if (t == T_ZONE_R || t == T_ZONE_C || t == T_ZONE_I) {
                bool util_ok = powered[r][c] && pwr_ok_global && road_ok[r][c];
                bool has_wtr = watered[r][c] && wtr_ok_global;

                if (advance_month) {
                    int dem = (t == T_ZONE_R) ? dem_r : (t == T_ZONE_C ? dem_c : dem_i);
                    int max_lvl = has_wtr ? 3 : 1; /* Need water to grow past level 1 */
                    if (t == T_ZONE_R && pollution[r][c] > 4) max_lvl = 1;

                    if (util_ok && dem > 10 && d < max_lvl && (rand() % 100) < 35) {
                        density[r][c]++;
                    } else if ((!util_ok || dem < -25) && d > 0 && (rand() % 100) < 25) {
                        density[r][c]--;
                    }
                }

                d = density[r][c];
                if (t == T_ZONE_R) {
                    pop_r += d * 20;
                    if (d > 0 && pollution[r][c] > 4) high_smog_homes++;
                    if (d >= 2 && !policed[r][c]) unpoliced_zones++;
                } else if (t == T_ZONE_C) {
                    pop_c += d * 15;
                } else if (t == T_ZONE_I) {
                    pop_i += d * 18;
                }
            }
        }
    }

    /* Taxes & RCI Demand calculation */
    int tax_mult = (16 - tax_rate); /* Higher tax slows demand */
    dem_r = clamp((pop_c + pop_i) - pop_r + (tax_mult * 4) - 10, -100, 100);
    dem_c = clamp((pop_r / 2) - pop_c + (tax_mult * 3) - 15, -100, 100);
    dem_i = clamp((pop_r / 2) - pop_i + (tax_mult * 4) - 5, -100, 100);

    int tax_revenue = ((pop_r + pop_c * 2 + pop_i * 2) * tax_rate) / 14;
    net_income += tax_revenue;

    if (advance_month) {
        month++;
        if (month > 12) { month = 1; year++; }
        cash += net_income;

        /* SC3000 News Ticker updates */
        if (cash < 0) strcpy(ticker, "ADVISOR: City is in debt! Raise taxes or cut costs.");
        else if (!pwr_ok_global) strcpy(ticker, "POWER: Brownouts reported! Build another Power Plant.");
        else if (!wtr_ok_global && (pop_r + pop_c) > 40) strcpy(ticker, "WATER: Low water pressure! Add Water Towers.");
        else if (high_smog_homes > 2) strcpy(ticker, "ENV: Smog hurting homes! Plant Parks or move Industry.");
        else if (unpoliced_zones > 2) strcpy(ticker, "SAFETY: Crime rising! Build a Police Station.");
        else if (dem_r > 45) strcpy(ticker, "SIMS: Housing shortage! Zone more Residential.");
        else if (dem_c > 40) strcpy(ticker, "COMMERCE: Shoppers demand new Commercial zones!");
        else if (dem_i > 40) strcpy(ticker, "INDUSTRY: Factories looking to expand in your city!");
        else strcpy(ticker, "NEWS: Citizens praise Mayor's steady city planning.");
    }
}
static void draw_tile(int r, int c, int sx, int sy) {
    uint8_t t = grid[r][c];
    uint8_t d = density[r][c];

    /* Base terrain (tinted brownish if polluted) */
    color_t grass = (pollution[r][c] > 4) ? C_RGB(12, 16, 6) : C_RGB(6, 19, 6);
    drect(sx, sy, sx + TILE - 1, sy + TILE - 1, grass);

    if (t == T_WATER_TILE) {
        drect(sx, sy, sx + TILE - 1, sy + TILE - 1, C_RGB(4, 12, 28));
        dpixel(sx + 6, sy + 8, C_RGB(14, 24, 31));
        dpixel(sx + 15, sy + 16, C_RGB(14, 24, 31));
        return;
    }

    if (t == T_ROAD) {
        drect(sx, sy, sx + TILE - 1, sy + TILE - 1, C_RGB(8, 8, 9));
        drect(sx + 10, sy + 10, sx + 11, sy + 11, C_RGB(28, 26, 8));
        if (r > 0 && grid[r-1][c] == T_ROAD) drect(sx + 10, sy, sx + 11, sy + 7, C_WHITE);
        if (r < ROWS-1 && grid[r+1][c] == T_ROAD) drect(sx + 10, sy + 14, sx + 11, sy + 21, C_WHITE);
        if (c > 0 && grid[r][c-1] == T_ROAD) drect(sx, sy + 10, sx + 7, sy + 11, C_WHITE);
        if (c < COLS-1 && grid[r][c+1] == T_ROAD) drect(sx + 14, sy + 10, sx + 21, sy + 11, C_WHITE);
    }
    else if (t == T_ZONE_R) {
        drect_border(sx + 1, sy + 1, sx + TILE - 2, sy + TILE - 2, C_RGB(4, 15, 4), 1, C_RGB(8, 28, 8));
        if (d == 1) {
            drect(sx + 5, sy + 8, sx + 16, sy + 18, C_RGB(26, 24, 20));
            drect(sx + 4, sy + 4, sx + 17, sy + 8, C_RGB(22, 6, 6));
        } else if (d == 2) {
            drect(sx + 3, sy + 4, sx + 18, sy + 19, C_RGB(22, 20, 18));
            drect(sx + 5, sy + 6, sx + 8, sy + 9, C_RGB(31, 29, 10));
            drect(sx + 13, sy + 6, sx + 16, sy + 9, C_RGB(31, 29, 10));
            drect(sx + 5, sy + 12, sx + 8, sy + 15, C_RGB(31, 29, 10));
            drect(sx + 13, sy + 12, sx + 16, sy + 15, C_RGB(31, 29, 10));
        } else if (d >= 3) {
            /* High-rise apartment */
            drect(sx + 3, sy + 2, sx + 18, sy + 20, C_RGB(26, 26, 28));
            for (int wy = 4; wy <= 16; wy += 4) {
                drect(sx + 5, sy + wy, sx + 8, sy + wy + 1, C_RGB(31, 29, 12));
                drect(sx + 13, sy + wy, sx + 16, sy + wy + 1, C_RGB(31, 29, 12));
            }
        }
    }
    else if (t == T_ZONE_C) {
        drect_border(sx + 1, sy + 1, sx + TILE - 2, sy + TILE - 2, C_RGB(4, 8, 18), 1, C_RGB(8, 16, 31));
        if (d == 1) {
            drect(sx + 4, sy + 7, sx + 17, sy + 18, C_RGB(12, 18, 28));
            drect(sx + 4, sy + 7, sx + 17, sy + 10, C_RGB(6, 24, 31));
        } else if (d == 2) {
            drect(sx + 3, sy + 4, sx + 18, sy + 19, C_RGB(10, 16, 26));
            drect(sx + 5, sy + 6, sx + 16, sy + 9, C_RGB(16, 28, 31));
            drect(sx + 5, sy + 12, sx + 16, sy + 15, C_RGB(16, 28, 31));
        } else if (d >= 3) {
            /* Glass skyscraper */
            drect(sx + 3, sy + 1, sx + 18, sy + 20, C_RGB(8, 20, 31));
            dline(sx + 7, sy + 2, sx + 7, sy + 19, C_RGB(20, 30, 31));
            dline(sx + 14, sy + 2, sx + 14, sy + 19, C_RGB(20, 30, 31));
        }
    }
    else if (t == T_ZONE_I) {
        drect_border(sx + 1, sy + 1, sx + TILE - 2, sy + TILE - 2, C_RGB(16, 14, 4), 1, C_RGB(30, 26, 6));
        if (d >= 1) {
            drect(sx + 3, sy + 8, sx + 18, sy + 19, C_RGB(18, 16, 12));
            drect(sx + 5, sy + 3, sx + 8, sy + 8, C_RGB(10, 10, 10));
            if (d >= 2) drect(sx + 12, sy + 2, sx + 15, sy + 8, C_RGB(10, 10, 10));
            if (d >= 3) drect(sx + 6, sy + 11, sx + 15, sy + 15, C_RGB(31, 18, 2));
        }
    }
    else if (t == T_POWER) {
        drect(sx + 2, sy + 6, sx + 19, sy + 19, C_RGB(16, 16, 18));
        drect(sx + 5, sy + 2, sx + 10, sy + 8, C_RGB(24, 24, 26));
        drect(sx + 13, sy + 10, sx + 17, sy + 16, C_RGB(31, 26, 0));
    }
    else if (t == T_WATER_TWR) {
        drect(sx + 6, sy + 3, sx + 15, sy + 10, C_RGB(10, 22, 31));
        dline(sx + 8, sy + 10, sx + 6, sy + 19, C_RGB(20, 20, 22));
        dline(sx + 13, sy + 10, sx + 15, sy + 19, C_RGB(20, 20, 22));
    }
    else if (t == T_POLICE) {
        drect(sx + 3, sy + 5, sx + 18, sy + 19, C_RGB(6, 10, 26));
        drect(sx + 9, sy + 2, sx + 12, sy + 5, C_RGB(10, 20, 31));
    }
    else if (t == T_PARK) {
        drect(sx + 3, sy + 3, sx + 9, sy + 9, C_RGB(2, 13, 2));
        drect(sx + 12, sy + 11, sx + 18, sy + 17, C_RGB(2, 13, 2));
        drect(sx + 8, sy + 8, sx + 13, sy + 13, C_RGB(8, 22, 31));
    }

    /* Missing Power/Road icon on zones */
    if (t == T_ZONE_R || t == T_ZONE_C || t == T_ZONE_I) {
        if (!powered[r][c] || !road_ok[r][c]) {
            drect(sx + 14, sy + 1, sx + 20, sy + 7, C_RED);
        }
    }
}

static void draw_rci_bars(int x, int y) {
    /* R, C, I vertical demand bars */
    int dems[3] = { dem_r, dem_c, dem_i };
    color_t cols[3] = { C_RGB(6, 28, 6), C_RGB(8, 18, 31), C_RGB(30, 26, 4) };
    dline(x - 2, y + 14, x + 28, y + 14, C_RGB(14, 14, 16));
    for (int i = 0; i < 3; i++) {
        int bx = x + i * 9;
        int h = (dems[i] * 12) / 100;
        if (h > 0) drect(bx, y + 14 - h, bx + 6, y + 14, cols[i]);
        else if (h < 0) drect(bx, y + 14, bx + 6, y + 14 - h, cols[i]);
    }
}

static void draw_ui(void) {
    dclear(C_RGB(3, 4, 6));

    int v_cols = SCREEN_W / TILE + 1;
    int v_rows = (HUD_BOT - HUD_TOP) / TILE + 1;

    for (int vr = 0; vr < v_rows; vr++) {
        int r = cam_y + vr;
        if (r >= ROWS) break;
        for (int vc = 0; vc < v_cols; vc++) {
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

    /* Top SC3000 Header */
    drect(0, 0, SCREEN_W - 1, HUD_TOP - 1, C_RGB(4, 6, 10));
    dline(0, HUD_TOP - 1, SCREEN_W - 1, HUD_TOP - 1, C_RGB(14, 18, 24));

    int total_pop = pop_r + pop_c + pop_i;
    dprint(4, 4, (cash >= 0) ? C_RGB(10, 31, 10) : C_RED, "$%d (%+d)", cash, net_income);
    dprint(4, 20, C_WHITE, "Pop:%d  Tax:%d%%", total_pop, tax_rate);
    dprint(4, 36, C_RGB(18, 22, 28), "%02d/%d  P:%d/%d W:%d/%d", month, year, pwr_used, pwr_cap, wtr_used, wtr_cap);

    draw_rci_bars(282, 10);

    /* Bottom News Ticker + Tool Grid */
    drect(0, HUD_BOT, SCREEN_W - 1, SCREEN_H - 1, C_RGB(4, 6, 10));
    dline(0, HUD_BOT, SCREEN_W - 1, HUD_BOT, C_RGB(14, 18, 24));

    /* Scrolling ticker bar */
    drect(0, HUD_BOT + 1, SCREEN_W - 1, HUD_BOT + 15, C_RGB(2, 8, 14));
    dtext(4, HUD_BOT + 3, C_RGB(14, 28, 31), ticker);

    dprint(6, HUD_BOT + 19, C_WHITE, "Tool: %s  [+/- Tax]", TOOL_NAMES[tool]);

    /* 9 compact buttons in 1 row */
    for (int i = 0; i < TOOL_COUNT; i++) {
        int bx = 3 + i * 35;
        int by = HUD_BOT + 36;
        color_t bg = (tool == i) ? C_RGB(6, 16, 30) : C_RGB(8, 10, 14);
        color_t bd = (tool == i) ? C_WHITE : C_RGB(14, 16, 20);
        drect_border(bx, by, bx + 32, by + 32, bg, 1, bd);
        dtext(bx + 3, by + 11, C_WHITE, TOOL_LABELS[i]);
    }

    dupdate();
}

static void apply_tool(int r, int c) {
    if (r < 0 || r >= ROWS || c < 0 || c >= COLS) return;
    if (grid[r][c] == T_WATER_TILE) return;

    int cost = TOOL_COSTS[tool];
    if (tool == TOOL_BULL) {
        if (grid[r][c] != T_GRASS && cash >= cost) {
            cash -= cost;
            grid[r][c] = T_GRASS;
            density[r][c] = 0;
            run_simulation(false);
        }
        return;
    }

    if (grid[r][c] == T_GRASS && cash >= cost) {
        cash -= cost;
        switch (tool) {
            case TOOL_ROAD: grid[r][c] = T_ROAD; break;
            case TOOL_R:    grid[r][c] = T_ZONE_R; break;
            case TOOL_C:    grid[r][c] = T_ZONE_C; break;
            case TOOL_I:    grid[r][c] = T_ZONE_I; break;
            case TOOL_PWR:  grid[r][c] = T_POWER; break;
            case TOOL_WTR:  grid[r][c] = T_WATER_TWR; break;
            case TOOL_POL:  grid[r][c] = T_POLICE; break;
            case TOOL_PARK: grid[r][c] = T_PARK; break;
        }
        density[r][c] = 0;
        run_simulation(false);
    }
}

static void center_cursor(void) {
    int vc = SCREEN_W / TILE;
    int vr = (HUD_BOT - HUD_TOP) / TILE;
    if (cur_x < cam_x) cam_x = cur_x;
    if (cur_x >= cam_x + vc) cam_x = cur_x - vc + 1;
    if (cur_y < cam_y) cam_y = cur_y;
    if (cur_y >= cam_y + vr) cam_y = cur_y - vr + 1;
}

int main(void) {
    /* Generate a river along the right side of the map */
    for (int r = 0; r < ROWS; r++) {
        int river_c = 22 + ((r / 4) % 2);
        grid[r][river_c] = T_WATER_TILE;
        grid[r][river_c + 1] = T_WATER_TILE;
    }

    run_simulation(false);

    /* 1.8 second monthly simulation tick */
    int tid = timer_configure(TIMER_ANY, 1800000, GINT_CALL(on_timer));
    if (tid >= 0) timer_start(tid);

    bool dirty = true;

    while (1) {
        if (sim_tick) {
            sim_tick = false;
            run_simulation(true);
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
                    if (tid >= 0) timer_stop(tid);
                    return 1;
                }
                if (ev.key == KEY_LEFT && cur_x > 0) { cur_x--; center_cursor(); dirty = true; }
                if (ev.key == KEY_RIGHT && cur_x < COLS - 1) { cur_x++; center_cursor(); dirty = true; }
                if (ev.key == KEY_UP && cur_y > 0) { cur_y--; center_cursor(); dirty = true; }
                if (ev.key == KEY_DOWN && cur_y < ROWS - 1) { cur_y++; center_cursor(); dirty = true; }
                if (ev.key == KEY_PLUS && tax_rate < 15) { tax_rate++; run_simulation(false); dirty = true; }
                if (ev.key == KEY_MINUS && tax_rate > 1) { tax_rate--; run_simulation(false); dirty = true; }
                if (ev.key >= KEY_0 && ev.key <= KEY_8) { tool = ev.key - KEY_0; dirty = true; }
                if (ev.key == KEY_EXE) { apply_tool(cur_y, cur_x); dirty = true; }
                }
                else if (ev.type == KEYEV_TOUCH_DOWN || ev.type == KEYEV_TOUCH_DRAG) {
                    if (ev.y >= HUD_BOT + 34) {
                        int idx = (ev.x - 3) / 35;
                        if (idx >= 0 && idx < TOOL_COUNT && tool != idx) {
                            tool = idx;
                            dirty = true;
                        }
                    }
                    else if (ev.y >= HUD_TOP && ev.y < HUD_BOT) {
                        int c = cam_x + (ev.x / TILE);
                        int r = cam_y + ((ev.y - HUD_TOP) / TILE);
                        if (r >= 0 && r < ROWS && c >= 0 && c < COLS) {
                            cur_x = c;
                            cur_y = r;
                            apply_tool(r, c);
                            dirty = true;
                        }
                    }
                }
                ev = pollevent_timeout(0);
            }
        }
    }
}

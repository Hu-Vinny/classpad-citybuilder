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

#define COLS 24
#define ROWS 24

/* Isometric diamond tile size */
#define ISO_W 32
#define ISO_H 16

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
    T_PARK,
    T_BRIDGE
};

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
    "Road / Bridge ($10)",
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
static uint8_t density[ROWS][COLS];
static uint8_t pollution[ROWS][COLS];
static bool powered[ROWS][COLS];
static bool watered[ROWS][COLS];
static bool road_ok[ROWS][COLS];
static bool policed[ROWS][COLS];

/* Camera pan offset in screen pixels & 90-deg rotation (0..3) */
static int pan_x = 160;
static int pan_y = 95;
static int rotation = 0;

static int cur_x = 8, cur_y = 8;
static int tool = TOOL_ROAD;

static int cash = 2500;
static int pop_r = 0, pop_c = 0, pop_i = 0;
static int pwr_used = 0, pwr_cap = 0;
static int wtr_used = 0, wtr_cap = 0;
static int tax_rate = 7;
static int net_income = 0;
static int year = 2000, month = 1;

static int dem_r = 65, dem_c = 25, dem_i = 45;
static char ticker[64] = "2.5D Mayor Mode! Use [x]/[÷] to rotate map 90 deg.";
static volatile bool sim_tick = false;

static int on_timer(void) {
    sim_tick = true;
    return TIMER_CONTINUE;
}

static int clamp(int v, int lo, int hi) {
    return (v < lo) ? lo : (v > hi ? hi : v);
}

static bool is_road_or_bridge(uint8_t t) {
    return (t == T_ROAD || t == T_BRIDGE);
}

static bool adj_road(int r, int c) {
    const int dr[4] = {-1, 1, 0, 0};
    const int dc[4] = {0, 0, -1, 1};
    for (int i = 0; i < 4; i++) {
        int nr = r + dr[i], nc = c + dc[i];
        if (nr >= 0 && nr < ROWS && nc >= 0 && nc < COLS) {
            if (is_road_or_bridge(grid[nr][nc])) return true;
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
    int high_smog = 0, unpoliced = 0;

    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            uint8_t t = grid[r][c];
            uint8_t d = density[r][c];

            if (t == T_ROAD) net_income -= 1;
            else if (t == T_BRIDGE) net_income -= 3;
            else if (t == T_POWER) net_income -= 25;
            else if (t == T_WATER_TWR) net_income -= 15;
            else if (t == T_POLICE) net_income -= 20;
            else if (t == T_PARK) net_income -= 3;

            if (t == T_ZONE_R || t == T_ZONE_C || t == T_ZONE_I) {
                bool util_ok = powered[r][c] && pwr_ok_global && road_ok[r][c];
                bool has_wtr = watered[r][c] && wtr_ok_global;

                if (advance_month) {
                    int dem = (t == T_ZONE_R) ? dem_r : (t == T_ZONE_C ? dem_c : dem_i);
                    int max_lvl = has_wtr ? 3 : 1;
                    if (t == T_ZONE_R && pollution[r][c] > 4) max_lvl = 1;

                    if (util_ok && dem > 10 && d < max_lvl && (rand() % 100) < 38) {
                        density[r][c]++;
                    } else if ((!util_ok || dem < -25) && d > 0 && (rand() % 100) < 25) {
                        density[r][c]--;
                    }
                }

                d = density[r][c];
                if (t == T_ZONE_R) {
                    pop_r += d * 20;
                    if (d > 0 && pollution[r][c] > 4) high_smog++;
                    if (d >= 2 && !policed[r][c]) unpoliced++;
                } else if (t == T_ZONE_C) {
                    pop_c += d * 15;
                } else if (t == T_ZONE_I) {
                    pop_i += d * 18;
                }
            }
        }
    }

    int tax_mult = (16 - tax_rate);
    dem_r = clamp((pop_c + pop_i) - pop_r + (tax_mult * 4) - 10, -100, 100);
    dem_c = clamp((pop_r / 2) - pop_c + (tax_mult * 3) - 15, -100, 100);
    dem_i = clamp((pop_r / 2) - pop_i + (tax_mult * 4) - 5, -100, 100);

    net_income += ((pop_r + pop_c * 2 + pop_i * 2) * tax_rate) / 14;

    if (advance_month) {
        month++;
        if (month > 12) { month = 1; year++; }
        cash += net_income;

        if (cash < 0) strcpy(ticker, "ADVISOR: City in debt! Raise taxes or cut spending.");
        else if (!pwr_ok_global) strcpy(ticker, "POWER: Grid overloaded! Build another Power Plant.");
        else if (!wtr_ok_global && (pop_r + pop_c) > 40) strcpy(ticker, "WATER: Water shortage! Add Water Towers.");
        else if (high_smog > 2) strcpy(ticker, "ENV: Factory smog hurting homes! Plant Parks.");
        else if (unpoliced > 2) strcpy(ticker, "SAFETY: Crime rising! Build a Police Station.");
        else if (dem_r > 45) strcpy(ticker, "SIMS: High residential demand! Zone more RES.");
        else if (dem_c > 40) strcpy(ticker, "COMMERCE: Businesses want new COM zones!");
        else if (dem_i > 40) strcpy(ticker, "INDUSTRY: Factories seeking IND zones!");
        else strcpy(ticker, "NEWS: Skyline booming! Citizens love your city.");
    }
}
/* Rotate world (r, c) into camera-space (vr, vc) */
static void world_to_view(int r, int c, int *vr, int *vc) {
    if (rotation == 0) { *vr = r; *vc = c; }
    else if (rotation == 1) { *vr = c; *vc = ROWS - 1 - r; }
    else if (rotation == 2) { *vr = ROWS - 1 - r; *vc = COLS - 1 - c; }
    else { *vr = COLS - 1 - c; *vc = r; }
}

static void view_to_world(int vr, int vc, int *r, int *c) {
    if (rotation == 0) { *r = vr; *c = vc; }
    else if (rotation == 1) { *r = ROWS - 1 - vc; *c = vr; }
    else if (rotation == 2) { *r = ROWS - 1 - vr; *c = COLS - 1 - vc; }
    else { *r = vc; *c = COLS - 1 - vr; }
}

/* Fill a 32x16 isometric diamond centered horizontally at cx, top vertex at ty */
static void fill_iso_diamond(int cx, int ty, color_t col) {
    for (int dy = 0; dy < ISO_H; dy++) {
        int half_w = (dy < ISO_H / 2) ? (dy * 2 + 1) : ((ISO_H - 1 - dy) * 2 + 1);
        dline(cx - half_w, ty + dy, cx + half_w, ty + dy, col);
    }
}

static void draw_iso_outline(int cx, int ty, color_t col) {
    int hw = ISO_W / 2;
    int hh = ISO_H / 2;
    dline(cx, ty, cx + hw, ty + hh, col);
    dline(cx + hw, ty + hh, cx, ty + ISO_H, col);
    dline(cx, ty + ISO_H, cx - hw, ty + hh, col);
    dline(cx - hw, ty + hh, cx, ty, col);
}

/* Draw a 3D isometric box/building of height h and width inset */
static void draw_iso_box(int cx, int ty, int inset, int h, color_t top_c, color_t left_c, color_t right_c) {
    int hw = (ISO_W / 2) - inset;
    int hh = (ISO_H / 2) - (inset / 2);
    int base_y = ty + (inset / 2);

    /* Left & right vertical walls */
    for (int x = -hw; x <= 0; x++) {
        int y_off = hh + (x * hh) / (hw > 0 ? hw : 1);
        dline(cx + x, base_y + y_off - h, cx + x, base_y + y_off, left_c);
    }
    for (int x = 1; x <= hw; x++) {
        int y_off = hh - (x * hh) / (hw > 0 ? hw : 1);
        dline(cx + x, base_y + y_off - h, cx + x, base_y + y_off, right_c);
    }

    /* Roof diamond */
    int roof_ty = base_y - h;
    int roof_h = hh * 2;
    for (int dy = 0; dy < roof_h; dy++) {
        int rw = (dy < hh) ? ((dy * hw) / (hh > 0 ? hh : 1)) : (((roof_h - 1 - dy) * hw) / (hh > 0 ? hh : 1));
        dline(cx - rw, roof_ty + dy, cx + rw, roof_ty + dy, top_c);
    }
}

static void draw_iso_tile(int r, int c, int cx, int ty) {
    uint8_t t = grid[r][c];
    uint8_t d = density[r][c];

    if (cx < -32 || cx > SCREEN_W + 32 || ty < HUD_TOP - 48 || ty > HUD_BOT + 16) return;

    /* Base terrain diamond */
    if (t == T_WATER_TILE || t == T_BRIDGE) {
        fill_iso_diamond(cx, ty, C_RGB(4, 12, 26));
        dpixel(cx - 3, ty + 7, C_RGB(14, 24, 31));
        dpixel(cx + 5, ty + 9, C_RGB(14, 24, 31));
    } else {
        color_t grass = (pollution[r][c] > 4) ? C_RGB(12, 16, 6) : C_RGB(7, 21, 7);
        fill_iso_diamond(cx, ty, grass);
        draw_iso_outline(cx, ty, C_RGB(5, 16, 5));
    }

    /* Roads & Bridges */
    if (t == T_ROAD || t == T_BRIDGE) {
        int elev = (t == T_BRIDGE) ? 3 : 0;
        fill_iso_diamond(cx, ty - elev, C_RGB(9, 9, 10));
        if (t == T_BRIDGE) {
            /* Bridge side rails */
            dline(cx - 14, ty + 5, cx, ty + 12, C_RGB(22, 16, 10));
            dline(cx, ty + 12, cx + 14, ty + 5, C_RGB(22, 16, 10));
        }
        /* Connective yellow centerlines */
        int n_r, n_c;
        world_to_view(r, c, &n_r, &n_c);
        dpixel(cx, ty + 8 - elev, C_RGB(30, 26, 6));
        if (r > 0 && is_road_or_bridge(grid[r-1][c])) dline(cx, ty + 8 - elev, cx - 8 + (rotation%2)*16, ty + 4 - elev, C_WHITE);
        if (r < ROWS-1 && is_road_or_bridge(grid[r+1][c])) dline(cx, ty + 8 - elev, cx + 8 - (rotation%2)*16, ty + 12 - elev, C_WHITE);
        if (c > 0 && is_road_or_bridge(grid[r][c-1])) dline(cx, ty + 8 - elev, cx + 8 - ((rotation+1)%2)*16, ty + 4 - elev, C_WHITE);
        if (c < COLS-1 && is_road_or_bridge(grid[r][c+1])) dline(cx, ty + 8 - elev, cx - 8 + ((rotation+1)%2)*16, ty + 12 - elev, C_WHITE);
    }
    /* Residential 2.5D Buildings */
    else if (t == T_ZONE_R) {
        draw_iso_outline(cx, ty, C_RGB(6, 28, 6));
        if (d == 1) {
            draw_iso_box(cx, ty, 5, 7, C_RGB(24, 8, 8), C_RGB(26, 24, 20), C_RGB(18, 16, 14));
        } else if (d == 2) {
            draw_iso_box(cx, ty, 4, 16, C_RGB(22, 18, 14), C_RGB(26, 23, 19), C_RGB(17, 15, 12));
            dpixel(cx - 5, ty + 2, C_RGB(31, 29, 10));
            dpixel(cx + 5, ty + 2, C_RGB(31, 29, 10));
        } else if (d >= 3) {
            /* Tall residential tower */
            draw_iso_box(cx, ty, 3, 28, C_RGB(25, 25, 28), C_RGB(22, 22, 25), C_RGB(14, 14, 17));
            for (int wy = -16; wy <= 4; wy += 5) {
                dpixel(cx - 6, ty + wy, C_RGB(31, 29, 12));
                dpixel(cx - 3, ty + wy + 2, C_RGB(31, 29, 12));
                dpixel(cx + 4, ty + wy + 1, C_RGB(31, 29, 12));
            }
        }
    }
    /* Commercial 2.5D Skyscrapers (SC3000 style) */
    else if (t == T_ZONE_C) {
        draw_iso_outline(cx, ty, C_RGB(6, 16, 31));
        if (d == 1) {
            draw_iso_box(cx, ty, 4, 8, C_RGB(8, 22, 31), C_RGB(12, 18, 28), C_RGB(7, 11, 18));
        } else if (d == 2) {
            draw_iso_box(cx, ty, 3, 20, C_RGB(12, 24, 31), C_RGB(10, 20, 30), C_RGB(6, 12, 20));
        } else if (d >= 3) {
            /* Glass Skyscraper + Spire */
            draw_iso_box(cx, ty, 3, 36, C_RGB(18, 29, 31), C_RGB(10, 22, 31), C_RGB(5, 13, 22));
            draw_iso_box(cx, ty - 32, 8, 8, C_RGB(24, 31, 31), C_RGB(14, 26, 31), C_RGB(8, 16, 24));
            dline(cx, ty - 42, cx, ty - 34, C_WHITE);
        }
    }
    /* Industrial 2.5D Factories */
    else if (t == T_ZONE_I) {
        draw_iso_outline(cx, ty, C_RGB(30, 26, 6));
        if (d >= 1) {
            draw_iso_box(cx, ty, 3, 10 + d * 3, C_RGB(18, 16, 12), C_RGB(22, 19, 14), C_RGB(13, 11, 8));
            /* Smokestack */
            draw_iso_box(cx - 4, ty - 6, 12, 10, C_RGB(12, 12, 12), C_RGB(16, 16, 16), C_RGB(9, 9, 9));
        }
    }
    else if (t == T_POWER) {
        draw_iso_box(cx, ty, 2, 14, C_RGB(22, 22, 24), C_RGB(18, 18, 20), C_RGB(11, 11, 13));
        draw_iso_box(cx + 3, ty - 8, 10, 12, C_RGB(28, 28, 30), C_RGB(24, 24, 26), C_RGB(15, 15, 17));
        dpixel(cx - 5, ty + 3, C_RGB(31, 26, 0));
    }
    else if (t == T_WATER_TWR) {
        dline(cx - 4, ty + 8, cx - 2, ty - 2, C_RGB(20, 20, 22));
        dline(cx + 4, ty + 8, cx + 2, ty - 2, C_RGB(20, 20, 22));
        draw_iso_box(cx, ty - 6, 8, 8, C_RGB(14, 26, 31), C_RGB(8, 20, 31), C_RGB(4, 12, 22));
    }
    else if (t == T_POLICE) {
        draw_iso_box(cx, ty, 3, 12, C_RGB(10, 18, 31), C_RGB(8, 14, 28), C_RGB(5, 8, 18));
        dpixel(cx, ty - 6, C_RGB(12, 26, 31));
    }
    else if (t == T_PARK) {
        draw_iso_box(cx - 4, ty + 2, 12, 5, C_RGB(4, 22, 4), C_RGB(2, 16, 2), C_RGB(1, 11, 1));
        draw_iso_box(cx + 4, ty + 3, 12, 6, C_RGB(4, 24, 4), C_RGB(2, 18, 2), C_RGB(1, 12, 1));
        fill_iso_diamond(cx, ty + 6, C_RGB(8, 22, 31));
    }

    /* Missing Power/Road warning dot */
    if (t == T_ZONE_R || t == T_ZONE_C || t == T_ZONE_I) {
        if (!powered[r][c] || !road_ok[r][c]) {
            drect(cx - 2, ty - 4, cx + 2, ty, C_RED);
        }
    }
}

static void draw_rci_bars(int x, int y) {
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
    dclear(C_RGB(3, 5, 8));

    /* Painter's algorithm: render back-to-front by (vr + vc) diagonal */
    for (int diag = 0; diag < ROWS + COLS - 1; diag++) {
        for (int vr = 0; vr < ROWS; vr++) {
            int vc = diag - vr;
            if (vc < 0 || vc >= COLS) continue;

            int r, c;
            view_to_world(vr, vc, &r, &c);

            int cx = pan_x + (vc - vr) * (ISO_W / 2);
            int ty = pan_y + (vc + vr) * (ISO_H / 2);

            draw_iso_tile(r, c, cx, ty);

            if (r == cur_y && c == cur_x) {
                draw_iso_outline(cx, ty, C_WHITE);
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

    drect(0, HUD_BOT + 1, SCREEN_W - 1, HUD_BOT + 15, C_RGB(2, 8, 14));
    dtext(4, HUD_BOT + 3, C_RGB(14, 28, 31), ticker);

    dprint(6, HUD_BOT + 19, C_WHITE, "%s [x/÷ Rot]", TOOL_NAMES[tool]);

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

    int cost = TOOL_COSTS[tool];
    if (tool == TOOL_BULL) {
        if (grid[r][c] == T_BRIDGE && cash >= cost) {
            cash -= cost;
            grid[r][c] = T_WATER_TILE;
            run_simulation(false);
        } else if (grid[r][c] != T_GRASS && grid[r][c] != T_WATER_TILE && cash >= cost) {
            cash -= cost;
            grid[r][c] = T_GRASS;
            density[r][c] = 0;
            run_simulation(false);
        }
        return;
    }

    /* Build bridge when placing road over water */
    if (tool == TOOL_ROAD && grid[r][c] == T_WATER_TILE && cash >= cost) {
        cash -= cost;
        grid[r][c] = T_BRIDGE;
        run_simulation(false);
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

/* Convert screen tap (sx, sy) into isometric (r, c) */
static bool screen_to_world(int sx, int sy, int *out_r, int *out_c) {
    int dx = sx - pan_x;
    int dy = sy - pan_y;
    int vc = (dx + 2 * dy) / ISO_W;
    int vr = (2 * dy - dx) / ISO_W;
    if (vr < 0 || vr >= ROWS || vc < 0 || vc >= COLS) return false;
    view_to_world(vr, vc, out_r, out_c);
    return true;
}

int main(void) {
    /* River cutting across the map so you can build bridges */
    for (int r = 0; r < ROWS; r++) {
        int rc = 15 + ((r / 3) % 2);
        grid[r][rc] = T_WATER_TILE;
        grid[r][rc + 1] = T_WATER_TILE;
    }

    run_simulation(false);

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
                /* Arrow keys pan the 2.5D camera smoothly */
                if (ev.key == KEY_LEFT)  { pan_x += 24; dirty = true; }
                if (ev.key == KEY_RIGHT) { pan_x -= 24; dirty = true; }
                if (ev.key == KEY_UP)    { pan_y += 20; dirty = true; }
                if (ev.key == KEY_DOWN)  { pan_y -= 20; dirty = true; }
                /* Rotate 90 degrees with Multiply (*) or Divide (/) */
                if (ev.key == KEY_MUL)   { rotation = (rotation + 1) & 3; dirty = true; }
                if (ev.key == KEY_DIV)   { rotation = (rotation + 3) & 3; dirty = true; }
                if (ev.key == KEY_PLUS && tax_rate < 15)  { tax_rate++; run_simulation(false); dirty = true; }
                if (ev.key == KEY_MINUS && tax_rate > 1)  { tax_rate--; run_simulation(false); dirty = true; }
                if (ev.key >= KEY_0 && ev.key <= KEY_8)   { tool = ev.key - KEY_0; dirty = true; }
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
                    int r, c;
                    if (screen_to_world(ev.x, ev.y, &r, &c)) {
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

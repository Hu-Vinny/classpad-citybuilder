#include "city.h"

int pan_x = 160;
int pan_y = 95;
int rotation = 0;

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

bool screen_to_world(int sx, int sy, int *out_r, int *out_c) {
    int dx = sx - pan_x;
    int dy = sy - pan_y;
    int vc = (dx + 2 * dy) / ISO_W;
    int vr = (2 * dy - dx) / ISO_W;
    if (vr < 0 || vr >= ROWS || vc < 0 || vc >= COLS) return false;
    view_to_world(vr, vc, out_r, out_c);
    return true;
}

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

static void draw_iso_box(int cx, int ty, int inset, int h, color_t top_c, color_t left_c, color_t right_c) {
    int hw = (ISO_W / 2) - inset;
    int hh = (ISO_H / 2) - (inset / 2);
    if (hw < 1) hw = 1;
    if (hh < 1) hh = 1;

    /* Top vertex of the building's ground footprint */
    int base_y = ty + (inset / 2);

    /* Left wall: slopes down-right from (-hw, base_y + hh) to (0, base_y + 2*hh) */
    for (int x = -hw; x <= 0; x++) {
        int y_bot = base_y + 2 * hh + (x * hh) / hw;
        dline(cx + x, y_bot - h, cx + x, y_bot, left_c);
    }

    /* Right wall: slopes up-right from (0, base_y + 2*hh) to (+hw, base_y + hh) */
    for (int x = 1; x <= hw; x++) {
        int y_bot = base_y + 2 * hh - (x * hh) / hw;
        dline(cx + x, y_bot - h, cx + x, y_bot, right_c);
    }

    /* Roof diamond: sits flush on top of the extruded walls */
    int roof_ty = base_y - h;
    int roof_h = hh * 2;
    for (int dy = 0; dy <= roof_h; dy++) {
        int rw = (dy <= hh) ? ((dy * hw) / hh) : (((roof_h - dy) * hw) / hh);
        dline(cx - rw, roof_ty + dy, cx + rw, roof_ty + dy, top_c);
    }
}

static void draw_iso_tile(int r, int c, int cx, int ty) {
    uint8_t t = grid[r][c];
    uint8_t d = density[r][c];

    if (cx < -32 || cx > SCREEN_W + 32 || ty < HUD_TOP - 48 || ty > HUD_BOT + 16) return;

    if (t == T_WATER_TILE || t == T_BRIDGE) {
        fill_iso_diamond(cx, ty, C_RGB(4, 12, 26));
        dpixel(cx - 3, ty + 7, C_RGB(14, 24, 31));
        dpixel(cx + 5, ty + 9, C_RGB(14, 24, 31));
    } else {
        color_t grass = (pollution[r][c] > 4) ? C_RGB(12, 16, 6) : C_RGB(7, 21, 7);
        fill_iso_diamond(cx, ty, grass);
        draw_iso_outline(cx, ty, C_RGB(5, 16, 5));
    }

    if (t == T_ROAD || t == T_BRIDGE) {
        int elev = (t == T_BRIDGE) ? 3 : 0;
        fill_iso_diamond(cx, ty - elev, C_RGB(9, 9, 10));
        if (t == T_BRIDGE) {
            dline(cx - 14, ty + 5, cx, ty + 12, C_RGB(22, 16, 10));
            dline(cx, ty + 12, cx + 14, ty + 5, C_RGB(22, 16, 10));
        }
        int n_r, n_c;
        world_to_view(r, c, &n_r, &n_c);
        dpixel(cx, ty + 8 - elev, C_RGB(30, 26, 6));
        if (r > 0 && is_road_or_bridge(grid[r-1][c])) dline(cx, ty + 8 - elev, cx - 8 + (rotation%2)*16, ty + 4 - elev, C_WHITE);
        if (r < ROWS-1 && is_road_or_bridge(grid[r+1][c])) dline(cx, ty + 8 - elev, cx + 8 - (rotation%2)*16, ty + 12 - elev, C_WHITE);
        if (c > 0 && is_road_or_bridge(grid[r][c-1])) dline(cx, ty + 8 - elev, cx + 8 - ((rotation+1)%2)*16, ty + 4 - elev, C_WHITE);
        if (c < COLS-1 && is_road_or_bridge(grid[r][c+1])) dline(cx, ty + 8 - elev, cx - 8 + ((rotation+1)%2)*16, ty + 12 - elev, C_WHITE);
    }
    else if (t == T_ZONE_R) {
        draw_iso_outline(cx, ty, C_RGB(6, 28, 6));
        if (d == 1) {
            draw_iso_box(cx, ty, 5, 7, C_RGB(24, 8, 8), C_RGB(26, 24, 20), C_RGB(18, 16, 14));
        } else if (d == 2) {
            draw_iso_box(cx, ty, 4, 16, C_RGB(22, 18, 14), C_RGB(26, 23, 19), C_RGB(17, 15, 12));
            dpixel(cx - 5, ty + 2, C_RGB(31, 29, 10));
            dpixel(cx + 5, ty + 2, C_RGB(31, 29, 10));
        } else if (d >= 3) {
            draw_iso_box(cx, ty, 3, 28, C_RGB(25, 25, 28), C_RGB(22, 22, 25), C_RGB(14, 14, 17));
            for (int wy = -16; wy <= 4; wy += 5) {
                dpixel(cx - 6, ty + wy, C_RGB(31, 29, 12));
                dpixel(cx - 3, ty + wy + 2, C_RGB(31, 29, 12));
                dpixel(cx + 4, ty + wy + 1, C_RGB(31, 29, 12));
            }
        }
    }
    else if (t == T_ZONE_C) {
        draw_iso_outline(cx, ty, C_RGB(6, 16, 31));
        if (d == 1) {
            draw_iso_box(cx, ty, 4, 8, C_RGB(8, 22, 31), C_RGB(12, 18, 28), C_RGB(7, 11, 18));
        } else if (d == 2) {
            draw_iso_box(cx, ty, 3, 20, C_RGB(12, 24, 31), C_RGB(10, 20, 30), C_RGB(6, 12, 20));
        } else if (d >= 3) {
            draw_iso_box(cx, ty, 3, 36, C_RGB(18, 29, 31), C_RGB(10, 22, 31), C_RGB(5, 13, 22));
            draw_iso_box(cx, ty - 36, 8, 8, C_RGB(24, 31, 31), C_RGB(14, 26, 31), C_RGB(8, 16, 24));
            dline(cx, ty - 42, cx, ty - 34, C_WHITE);
        }
    }
    else if (t == T_ZONE_I) {
        draw_iso_outline(cx, ty, C_RGB(30, 26, 6));
        if (d >= 1) {
            int h = 14 + d * 6;
            draw_iso_box(cx, ty, 3, h, C_RGB(18, 16, 12), C_RGB(22, 19, 14), C_RGB(13, 11, 8));
            draw_iso_box(cx - 4, ty - h, 12, 8, C_RGB(12, 12, 12), C_RGB(16, 16, 16), C_RGB(9, 9, 9));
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

void draw_ui(void) {
    dclear(C_RGB(3, 5, 8));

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

    drect(0, 0, SCREEN_W - 1, HUD_TOP - 1, C_RGB(4, 6, 10));
    dline(0, HUD_TOP - 1, SCREEN_W - 1, HUD_TOP - 1, C_RGB(14, 18, 24));

    int total_pop = pop_r + pop_c + pop_i;
    dprint(4, 4, (cash >= 0) ? C_RGB(10, 31, 10) : C_RED, "$%d (%+d)", cash, net_income);
    dprint(4, 20, C_WHITE, "Pop:%d  Tax:%d%%", total_pop, tax_rate);
    dprint(4, 36, C_RGB(18, 22, 28), "%02d/%d  P:%d/%d W:%d/%d", month, year, pwr_used, pwr_cap, wtr_used, wtr_cap);

    draw_rci_bars(282, 10);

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

#include "city.h"
#include <stdlib.h>
#include <string.h>

const char *TOOL_LABELS[TOOL_COUNT] = {
    "DEL", "ROAD", "RES", "COM", "IND", "PWR", "WTR", "POL", "PRK"
};

const char *TOOL_NAMES[TOOL_COUNT] = {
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

const int TOOL_COSTS[TOOL_COUNT] = { 5, 10, 20, 25, 25, 300, 150, 200, 40 };

uint8_t grid[ROWS][COLS];
uint8_t density[ROWS][COLS];
uint8_t pollution[ROWS][COLS];
bool powered[ROWS][COLS];
bool watered[ROWS][COLS];
bool road_ok[ROWS][COLS];
bool policed[ROWS][COLS];

int cash = 2500;
int pop_r = 0, pop_c = 0, pop_i = 0;
int pwr_used = 0, pwr_cap = 0;
int wtr_used = 0, wtr_cap = 0;
int tax_rate = 7;
int net_income = 0;
int year = 2000, month = 1;
int dem_r = 65, dem_c = 25, dem_i = 45;
char ticker[64] = "2.5D Mayor Mode! Use [x]/[÷] to rotate map 90 deg.";

static int clamp(int v, int lo, int hi) {
    return (v < lo) ? lo : (v > hi ? hi : v);
}

bool is_road_or_bridge(uint8_t t) {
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

void run_simulation(bool advance_month) {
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

void apply_tool(int r, int c) {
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

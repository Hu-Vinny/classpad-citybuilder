#ifndef CITY_H
#define CITY_H

#include <gint/display.h>
#include <stdbool.h>
#include <stdint.h>

#define SCREEN_W 320
#define SCREEN_H 528
#define HUD_TOP  54
#define HUD_BOT  454

#define COLS 24
#define ROWS 24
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

extern const char *TOOL_LABELS[TOOL_COUNT];
extern const char *TOOL_NAMES[TOOL_COUNT];
extern const int TOOL_COSTS[TOOL_COUNT];

extern uint8_t grid[ROWS][COLS];
extern uint8_t density[ROWS][COLS];
extern uint8_t pollution[ROWS][COLS];
extern bool powered[ROWS][COLS];
extern bool watered[ROWS][COLS];
extern bool road_ok[ROWS][COLS];
extern bool policed[ROWS][COLS];

extern int pan_x, pan_y;
extern int rotation;
extern int cur_x, cur_y;
extern int tool;

extern int cash;
extern int pop_r, pop_c, pop_i;
extern int pwr_used, pwr_cap;
extern int wtr_used, wtr_cap;
extern int tax_rate;
extern int net_income;
extern int year, month;
extern int dem_r, dem_c, dem_i;
extern char ticker[64];

/* sim.c */
bool is_road_or_bridge(uint8_t t);
void run_simulation(bool advance_month);
void apply_tool(int r, int c);

/* render.c */
void draw_ui(void);
bool screen_to_world(int sx, int sy, int *out_r, int *out_c);

#endif

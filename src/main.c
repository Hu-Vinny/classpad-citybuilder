#include "city.h"
#include <gint/keyboard.h>
#include <gint/timer.h>
#include <gint/clock.h>

int cur_x = 8, cur_y = 8;
int tool = TOOL_ROAD;

static volatile bool sim_tick = false;

static int on_timer(void) {
    sim_tick = true;
    return TIMER_CONTINUE;
}

int main(void) {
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
                if (ev.key == KEY_LEFT)  { pan_x += 24; dirty = true; }
                if (ev.key == KEY_RIGHT) { pan_x -= 24; dirty = true; }
                if (ev.key == KEY_UP)    { pan_y += 20; dirty = true; }
                if (ev.key == KEY_DOWN)  { pan_y -= 20; dirty = true; }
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

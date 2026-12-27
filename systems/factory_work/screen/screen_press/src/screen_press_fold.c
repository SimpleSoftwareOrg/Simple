#include <stdint.h>

#include "systems/factory_work/screen/screen_press/src/screen_press_glue.h"

static void one_more_window(screen_count *count) {
    if (count->opened < UINT64_MAX) count->opened++;
}

void screen_press_count_on_opened(void *state, const ev_head *head, const ui_opened *event) {
    (void)head;
    (void)event;
    one_more_window(state);
}

void screen_press_count_on_viewer(void *state, const ev_head *head, const ui_viewer *event) {
    (void)head;
    (void)event;
    one_more_window(state);
}

void screen_press_count_on_closed(void *state, const ev_head *head, const ui_closed *event) {
    screen_count *count = state;
    (void)head;
    (void)event;
    if (count->closed < UINT64_MAX) count->closed++;
}

void screen_press_count_on_pressed(void *state, const ev_head *head, const screen_pressed *event) {
    screen_count *count = state;
    (void)head;
    (void)event;
    if (count->presses < INT64_MAX) count->presses++;
}

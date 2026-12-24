#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_screen/src/run_screen_glue.h"

static bool starts_run(const run_answered *event) {
    if (event->answer != RUN_ANSWER_TAKEN) return false;
    return event->verb == RUN_VERB_START || event->verb == RUN_VERB_RETRY;
}

void run_screen_view_on_again_asked(run_view *screen, const ev_head *head, const run_again_asked *event) {
    (void)head;
    if (event->source != RUN_SOURCE_SCREEN) return;
    screen->again = RUN_SCREEN_AGAIN_ASKED;
    screen->again_run = event->run_id;
}

static uint8_t again_after(const run_view *screen, const run_answered *event) {
    if (screen->again != RUN_SCREEN_AGAIN_ASKED) return RUN_SCREEN_AGAIN_NONE;
    return event->verb == RUN_VERB_RETRY ? RUN_SCREEN_AGAIN_ANSWERED : RUN_SCREEN_AGAIN_ASKED;
}

void run_screen_view_on_answered(run_view *screen, const ev_head *head, const run_answered *event) {
    bool taken = event->answer == RUN_ANSWER_TAKEN;
    if (starts_run(event)) run_screen_begin(screen, event->run_id);
    screen->now_us = head->time_us;
    if (taken && event->verb == RUN_VERB_STOP && event->run_id == screen->run_id) screen->stopping = 1;
    if (event->source != RUN_SOURCE_SCREEN) return;
    screen->answer = taken ? 0u : event->answer;
    screen->again = again_after(screen, event);
    screen->verb = event->verb;
    screen->refused_issue = event->issue;
    screen->refused_run = event->run_id;
}

void run_screen_view_on_patch_ready(run_view *screen, const ev_head *head, const run_patch_ready *event, ev_bytes tail) {
    (void)head;
    if (event->run_id != screen->run_id || tail.len != event->rows_bytes) return;
    run_screen_keep_rows(screen, (const char *)tail.bytes, tail.len);
}

void run_screen_view_on_window(run_view *screen, const ev_head *head, const run_output_window *event, ev_bytes tail) {
    (void)head;
    if (tail.len != event->text_bytes) return;
    run_screen_merge(screen, event, tail.bytes);
}

void run_screen_view_on_tick(run_view *screen, const ev_head *head, const clock_tick *event) {
    (void)event;
    screen->wake_s = 0;
    screen->now_us = head->time_us;
}

void run_screen_view_on_wake(run_view *screen, const ev_head *head, const clock_wake *event) {
    (void)head;
    screen->wake_s = clockwake_fold(screen->wake_s, event);
}

void run_screen_view_on_boot(run_view *screen, const ev_head *head, const ev_started *event) {
    (void)event;
    screen->wake_s = 0;
    screen->now_us = head->time_us;
    screen->patch.read = (run_screen_read){.run_id = 0};
    if (screen->again == RUN_SCREEN_AGAIN_ASKED) screen->again = RUN_SCREEN_AGAIN_NONE;
}

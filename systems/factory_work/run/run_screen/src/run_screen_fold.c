#include <stddef.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "systems/factory_work/run/run_screen/src/run_screen_glue.h"

static void end_run(run_view *screen, uint64_t run_id, uint8_t ending) {
    if (run_id != screen->run_id || !run_screen_live(screen)) return;
    screen->phase = RUN_SCREEN_ENDED;
    screen->ending = ending;
    screen->stopping = 0;
}

void run_screen_view_on_pressed(run_view *screen, const ev_head *head, const run_screen_pressed *event) {
    if (event->button == RUN_BUTTON_STOP && run_screen_stoppable(screen)) screen->stopping = 1;
    if (event->button == RUN_BUTTON_START && !run_screen_live(screen)) run_screen_begin(screen, head->seq);
}

void run_screen_view_on_started(run_view *screen, const ev_head *head, const proc_started *event) {
    (void)head;
    if (screen->phase != RUN_SCREEN_STARTING || event->run_id != screen->run_id) return;
    screen->phase = RUN_SCREEN_RUNNING;
}

void run_screen_view_on_exited(run_view *screen, const ev_head *head, const proc_exited *event) {
    (void)head;
    if (event->run_id != screen->run_id || !run_screen_live(screen)) return;
    screen->code = event->exit_code;
    if (event->term_kind != PROC_TERM_EXITED) screen->code = RUN_SCREEN_SIGNALED + event->signal;
    end_run(screen, event->run_id, RUN_SCREEN_END_EXITED);
}

void run_screen_view_on_killed(run_view *screen, const ev_head *head, const proc_killed *event) {
    (void)head;
    end_run(screen, event->run_id, RUN_SCREEN_END_KILLED);
}

void run_screen_view_on_timed_out(run_view *screen, const ev_head *head, const proc_timed_out *event) {
    (void)head;
    end_run(screen, event->run_id, RUN_SCREEN_END_TIMED_OUT);
}

void run_screen_view_on_unknown(run_view *screen, const ev_head *head, const proc_unknown *event) {
    (void)head;
    end_run(screen, event->run_id, RUN_SCREEN_END_UNKNOWN);
}

void run_screen_view_on_start_refused(run_view *screen, const ev_head *head, const proc_start_refused *event) {
    (void)head;
    end_run(screen, event->run_id, RUN_SCREEN_END_REFUSED);
}

void run_screen_view_on_refused(run_view *screen, const ev_head *head, const run_refused *event) {
    (void)head;
    end_run(screen, event->run_id, RUN_SCREEN_END_REFUSED);
}

void run_screen_view_on_lost(run_view *screen, const ev_head *head, const run_lost *event) {
    (void)head;
    end_run(screen, event->run_id, RUN_SCREEN_END_UNKNOWN);
}

void run_screen_view_on_briefed(run_view *screen, const ev_head *head, const run_brief_ready *event) {
    (void)head;
    if (event->run_id == screen->run_id && run_screen_live(screen)) screen->briefed = 1;
}

void run_screen_view_on_brief_failed(run_view *screen, const ev_head *head, const run_brief_failed *event) {
    (void)head;
    end_run(screen, event->run_id, RUN_SCREEN_END_REFUSED);
}

void run_screen_view_on_clone_failed(run_view *screen, const ev_head *head, const run_clone_failed *event) {
    (void)head;
    end_run(screen, event->run_id, event->reason == RUN_CLONE_WHY_STOPPED ? RUN_SCREEN_END_KILLED : RUN_SCREEN_END_REFUSED);
}

void run_screen_view_on_window(run_view *screen, const ev_head *head, const run_output_window *event, ev_bytes tail) {
    (void)head;
    if (tail.len != event->text_bytes) return;
    run_screen_merge(screen, event, tail.bytes);
}

void run_screen_view_on_tick(run_view *screen, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    screen->wake_s = 0;
}

void run_screen_view_on_wake(run_view *screen, const ev_head *head, const clock_wake *event) {
    (void)head;
    screen->wake_s = clockwake_fold(screen->wake_s, event);
}

void run_screen_view_on_boot(run_view *screen, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    screen->wake_s = 0;
}

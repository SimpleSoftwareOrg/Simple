#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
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

void run_screen_view_on_asked(run_view *screen, const ev_head *head, const run_asked *event) {
    (void)head;
    if (event->source != RUN_SOURCE_SCREEN || event->verb != RUN_VERB_RETRY) return;
    if (screen->again != RUN_SCREEN_AGAIN_ASKED) screen->again_run = event->run_id;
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

static run_screen_note *place_for(run_view *screen, uint64_t run_id) {
    run_screen_note *oldest = &screen->notes[0];
    for (uint32_t index = 0; index < RUN_SCREEN_NOTES; index++) {
        if (screen->notes[index].run_id == run_id) return &screen->notes[index];
        if (screen->notes[index].run_id < oldest->run_id) oldest = &screen->notes[index];
    }
    return oldest;
}

void run_screen_blank_note_page(run_screen_patch *patch, uint64_t key) {
    memset(patch->text, 0, sizeof patch->text);
    patch->text_bytes = 0;
    patch->rows = 0;
    patch->status = RUN_SHOW_LOST;
    patch->key = key;
}

void run_screen_view_on_brief_failed(run_view *screen, const ev_head *head, const run_brief_failed *event) {
    run_screen_patch *patch = &screen->patch;
    if (event->reason != RUN_BRIEF_WHY_SECRET && event->reason != RUN_BRIEF_WHY_UNCHECKED) return;
    for (uint32_t index = 0; index < RUN_SCREEN_NOTES; index++) {
        if (screen->notes[index].run_id != event->run_id) continue;
        memset(screen->notes[index].text, 0, sizeof screen->notes[index].text);
        screen->notes[index].bytes = 0;
    }
    if (patch->run_id != event->run_id) return;
    if (patch->what == RUN_SHOW_NOTE) run_screen_blank_note_page(patch, head->seq);
    else memset(patch->text, 0, sizeof patch->text);
}

void run_screen_view_on_follows(run_view *screen, const ev_head *head, const run_follows *event, ev_bytes tail) {
    static const char more[] = "...";
    uint32_t keep = tail.len;
    run_screen_note *place;
    (void)head;
    if (tail.len != event->note_bytes || event->run_id == 0u) return;
    place = place_for(screen, event->run_id);
    memset(place, 0, sizeof *place);
    place->run_id = event->run_id;
    if (keep > RUN_SCREEN_NOTE_MAX) {
        keep = RUN_SCREEN_NOTE_MAX - (sizeof more - 1u);
        while (keep > 0u && (tail.bytes[keep] & ~UTF8_CONTINUATION_MASK) == UTF8_CONTINUATION) keep--;
        place->cut = 1;
    }
    memcpy(place->text, tail.bytes, keep);
    if (place->cut != 0u) memcpy(place->text + keep, more, sizeof more - 1u);
    place->bytes = keep + ((place->cut != 0u ? sizeof more - 1u : 0u) & UINT32_MAX);
}

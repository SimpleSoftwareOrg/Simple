#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/posting/editorial/notices/src/notices_internal.h"

static void look_soon(const ev_view *view, bool enabled, ev_out *out) {
    const notices_state *state = notices_read_notices(view);
    if (state == NULL || !enabled) return;
    (void)clockwake_after_step(out, EDITORIAL_CLOCK_WAKE, clockwake_data(NOTICES_GATHER_S, true), state->wake_s);
}

static void look_if_on(const ev_view *view, ev_out *out) {
    const notices_state *state = notices_read_notices(view);
    look_soon(view, state != NULL && state->settings.enabled != 0, out);
}

void notices_on_notices_set(const ev_view *view, const ev_head *head, const editorial_notices_set *event, ev_out *out) {
    (void)head;
    look_soon(view, event->enabled != 0, out);
}

void notices_on_post_drafted(const ev_view *view, const ev_head *head, const editorial_post_drafted *event, ev_out *out) {
    (void)head;
    (void)event;
    look_if_on(view, out);
}

void notices_on_post_stale(const ev_view *view, const ev_head *head, const editorial_post_stale *event, ev_out *out) {
    (void)head;
    (void)event;
    look_if_on(view, out);
}

void notices_on_pub_failed(const ev_view *view, const ev_head *head, const editorial_pub_failed *event, ev_out *out) {
    (void)head;
    (void)event;
    look_if_on(view, out);
}

void notices_on_pub_waits_person(const ev_view *view, const ev_head *head, const editorial_pub_waits_person *event, ev_out *out) {
    (void)head;
    (void)event;
    look_if_on(view, out);
}

void notices_on_pub_attention_needed(const ev_view *view, const ev_head *head, const editorial_pub_attention *event, ev_out *out) {
    (void)head;
    (void)event;
    look_if_on(view, out);
}

void notices_on_pub_follow_alert(const ev_view *view, const ev_head *head, const editorial_pub_follow_alert *event, ev_out *out) {
    (void)head;
    (void)event;
    look_if_on(view, out);
}

void notices_on_post_missed(const ev_view *view, const ev_head *head, const editorial_post_missed *event, ev_out *out) {
    (void)head;
    (void)event;
    look_if_on(view, out);
}

void notices_on_week_batch_released(const ev_view *view, const ev_head *head, const editorial_week_batch_released *event, ev_out *out) {
    (void)head;
    (void)event;
    look_if_on(view, out);
}

void notices_on_alert(const ev_view *view, const ev_head *head, const channels_alert *event, ev_out *out) {
    (void)head;
    (void)event;
    look_if_on(view, out);
}

void notices_on_ended(const ev_view *view, const ev_head *head, const channels_ended *event, ev_out *out) {
    (void)head;
    (void)event;
    look_if_on(view, out);
}

void notices_on_story_refused(const ev_view *view, const ev_head *head, const channels_story_refused *event, ev_out *out) {
    (void)head;
    (void)event;
    look_if_on(view, out);
}

void notices_on_manual_alerted(const ev_view *view, const ev_head *head, const assist_manual_alerted *event, ev_out *out) {
    (void)head;
    (void)event;
    look_if_on(view, out);
}

void notices_on_job_reported(const ev_view *view, const ev_head *head, const assist_job_reported *event, ev_out *out) {
    (void)head;
    (void)event;
    look_if_on(view, out);
}

void notices_on_notice_ended(const ev_view *view, const ev_head *head, const channels_notice_ended *event, ev_out *out) {
    (void)head;
    (void)event;
    look_if_on(view, out);
}

void notices_on_store_seen(const ev_view *view, const ev_head *head, const channels_store_seen *event, ev_out *out) {
    const notices_state *state = notices_read_notices(view);
    (void)head;
    look_soon(view, state != NULL && notices_key_comes(state, event), out);
}

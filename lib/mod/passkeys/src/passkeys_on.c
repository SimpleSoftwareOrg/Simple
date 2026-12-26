#include <stddef.h>

#include "lib/mod/passkeys/src/passkeys_glue.h"
#include "lib/mod/passkeys/src/passkeys_inner.h"

static bool say_ended(ev_out *out, uint32_t session, uint8_t how) {
    passkeys_session_ended event = {.session = session, .how = how};
    return passkeys_emit_ended(out, &event);
}

static passkeys_sessions *copy_of_sessions(const ev_view *view, ev_out *out) {
    const passkeys_sessions *sessions = passkeys_read_sessions(view);
    uint32_t bytes = 0;
    passkeys_sessions *copy = ev_scratch(out, &bytes);
    if (sessions == NULL || copy == NULL || bytes < sizeof *copy) return NULL;
    *copy = *sessions;
    return copy;
}

void passkeys_on_removed(const ev_view *view, const ev_head *head, const passkeys_removed *event, ev_out *out) {
    const passkeys_keys *keys = passkeys_read_keys(view);
    const passkeys_sessions *sessions = passkeys_read_sessions(view);
    (void)head;
    if (keys == NULL || sessions == NULL || !passkeys_removal_counts(keys, event)) return;
    for (uint32_t index = 0; index < passkeys_sessions_held(sessions); index++) {
        if (sessions->rows[index].key != event->key) continue;
        if (!say_ended(out, sessions->rows[index].session, PASSKEYS_KEY_GONE)) return;
    }
}

static bool key_fits(const passkeys_keys *keys, const passkeys_session_opened *event) {
    const passkeys_key *row = passkeys_key_of(keys, event->key);
    return row != NULL && row->person == event->person;
}

void passkeys_on_opened(const ev_view *view, const ev_head *head, const passkeys_session_opened *event, ev_out *out) {
    const passkeys_keys *keys = passkeys_read_keys(view);
    const passkeys_clock *clock = passkeys_read_clock(view);
    passkeys_sessions *after = copy_of_sessions(view, out);
    uint32_t pushed;
    if (keys == NULL || clock == NULL || after == NULL || !passkeys_opening_counts(after, head, event)) return;
    pushed = passkeys_pushed_by(after, event->person);
    passkeys_sessions_on_opened(after, head, event);
    if (pushed != 0u && !say_ended(out, pushed, PASSKEYS_PUSHED_OUT)) return;
    if (!key_fits(keys, event)) {
        if (!say_ended(out, event->session, PASSKEYS_KEY_GONE)) return;
        passkeys_drop_session(after, event->session);
    }
    (void)clockwake_after_step(out, PASSKEYS_SLOT_WAKE, passkeys_need(after, head->time_us), clock->wake_s);
}

static bool end_all_of(const passkeys_sessions *sessions, uint32_t person, ev_out *out) {
    for (uint32_t index = 0; index < passkeys_sessions_held(sessions); index++) {
        if (sessions->rows[index].person != person) continue;
        if (!say_ended(out, sessions->rows[index].session, PASSKEYS_PERSON_GONE)) return false;
    }
    return true;
}

void passkeys_on_person_removed(const ev_view *view, const ev_head *head, const people_person_removed *event, ev_out *out) {
    const passkeys_keys *keys = passkeys_read_keys(view);
    const passkeys_sessions *sessions = passkeys_read_sessions(view);
    passkeys_removed removed = {.person = event->person, .by_person = event->by_person, .why = PASSKEYS_REMOVED_WITH_PERSON};
    (void)head;
    if (keys == NULL || sessions == NULL || !end_all_of(sessions, event->person, out)) return;
    for (uint32_t index = 0; index < passkeys_keys_held(keys); index++) {
        if (keys->rows[index].person != event->person) continue;
        removed.key = keys->rows[index].key;
        if (!passkeys_emit_removed(out, &removed)) return;
    }
}

static void end_late(passkeys_sessions *sessions, int64_t now_us, ev_out *out) {
    uint32_t place = 0;
    uint32_t ended = 0;
    while (place < passkeys_sessions_held(sessions) && ended < PASSKEYS_LATE_MOST) {
        uint32_t session = sessions->rows[place].session;
        if (passkeys_session_good(&sessions->rows[place], now_us)) {
            place++;
            continue;
        }
        if (!say_ended(out, session, PASSKEYS_LATE)) return;
        passkeys_drop_session(sessions, session);
        ended++;
    }
}

void passkeys_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    passkeys_sessions *after = copy_of_sessions(view, out);
    if (after == NULL) return;
    if (ev_time_known(head)) end_late(after, head->time_us, out);
    (void)clockwake_after_tick(out, PASSKEYS_SLOT_WAKE, passkeys_need(after, head->time_us), event);
}

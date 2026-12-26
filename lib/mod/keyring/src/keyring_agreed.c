#include <string.h>

#include "lib/mod/keyring/src/keyring_glue.h"
#include "lib/mod/keyring/src/keyring_inner.h"

const clockwake_probe keyring_clock_probe = {
    .selector = "keyring.run", .wake_offset = offsetof(keyring_run, wake_s), .need = keyring_need_view};

uint32_t keyring_agreed_held(const keyring_agreed *agreed) {
    return agreed->count < ACTS_OPEN_MOST ? agreed->count : ACTS_OPEN_MOST;
}

static bool is_ours(const acts_accepted *event) {
    if (event->asking_part != ACTS_PART_KEYS) return false;
    return event->kind == ACTS_MACHINE_IN || event->kind == ACTS_MACHINE_OUT || event->kind == ACTS_PAPER_OPENER;
}

bool keyring_agreed_takes(const keyring_agreed *agreed, const acts_accepted *event) {
    if (!is_ours(event) || agreed->count >= ACTS_OPEN_MOST) return false;
    for (uint32_t index = 0; index < keyring_agreed_held(agreed); index++) {
        if (agreed->rows[index].accepted.act == event->act) return false;
    }
    return true;
}

void keyring_agreed_on_accepted(keyring_agreed *state, const ev_head *head, const acts_accepted *event) {
    if (!keyring_agreed_takes(state, event)) return;
    state->rows[state->count] = (keyring_yes){.accepted = *event, .seq = head->seq};
    state->count++;
}

static void drop_yes(keyring_agreed *state, uint32_t place) {
    uint32_t last = keyring_agreed_held(state) - 1u;
    memmove(&state->rows[place], &state->rows[place + 1u], (size_t)(last - place) * sizeof state->rows[0]);
    memset(&state->rows[last], 0, sizeof state->rows[0]);
    state->count = last;
}

void keyring_agreed_on_ended(keyring_agreed *state, const ev_head *head, const acts_ended *event) {
    (void)head;
    for (uint32_t place = 0; place < keyring_agreed_held(state); place++) {
        const acts_accepted *accepted = &state->rows[place].accepted;
        if (event->asking_part != ACTS_PART_KEYS || accepted->act != event->act || accepted->reference != event->reference) continue;
        drop_yes(state, place);
        return;
    }
}

void keyring_agreed_on_tick(keyring_agreed *state, const ev_head *head, const clock_tick *event) {
    uint32_t place = 0;
    (void)event;
    while (ev_time_known(head) && place < keyring_agreed_held(state)) {
        if (state->rows[place].accepted.until_us <= head->time_us) {
            drop_yes(state, place);
        } else {
            place++;
        }
    }
}

clockwake_need keyring_need_of(uint32_t waits, int64_t time_us) {
    if (waits == 0u) return (clockwake_need){.seconds = 0};
    return clockwake_data(0, time_us != INT64_MIN);
}

clockwake_need keyring_need(const keyring_agreed *agreed, int64_t time_us) {
    return keyring_need_of(keyring_agreed_held(agreed), time_us);
}

clockwake_need keyring_need_view(const ev_view *view, int64_t time_us) {
    const keyring_agreed *agreed = keyring_read_agreed(view);
    return agreed == NULL ? (clockwake_need){.seconds = 0} : keyring_need(agreed, time_us);
}

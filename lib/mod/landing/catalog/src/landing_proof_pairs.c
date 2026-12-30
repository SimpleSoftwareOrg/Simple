#include <string.h>

#include "lib/mod/landing/catalog/src/landing_pairs.h"
#include "lib/mod/landing/catalog/src/landing_rules.h"

enum { MACHINE_LAST = 31 };

static bool check_named_fits(ev_bytes payload) {
    landing_check_named event;
    memcpy(&event, payload.bytes, sizeof event);
    return event.key != 0 && payload.len == sizeof event + event.name_bytes + event.folder_bytes;
}

static bool asked_form_fits(const landing_asked *event) {
    bool green = event->form == LANDING_FORM_GREEN;
    bool lists = event->form == LANDING_FORM_LIST;
    if (lists == landing_digest_set(event->question) || green != (event->question_bytes != 0)) return false;
    if (event->form == LANDING_FORM_HOSTED && event->use != LANDING_USE_LATEST) return false;
    return (event->use == LANDING_USE_CHECK) == (event->check != 0) && (event->not_machines & 1u) == 0;
}

static bool asked_change_fits(const landing_asked *event) {
    if (!landing_together(event->change, event->version)) return false;
    if (event->why == LANDING_ASKS_ALONE) return event->change != 0 && event->seat == 0;
    return event->change == 0 || (event->why == LANDING_ASKS_AGAIN && event->seat == 0);
}

static bool asked_about_fits(const landing_asked *event) {
    bool must = event->why == LANDING_ASKS_WHOSE_RED || event->why == LANDING_ASKS_AGAIN;
    if (must != (event->about != 0) || !landing_together(event->about, event->place)) return false;
    return event->landing != 0 || (event->place == LANDING_PLACE_AHEAD && event->alone == 0);
}

static bool asked_fits(ev_bytes payload) {
    landing_asked event;
    memcpy(&event, payload.bytes, sizeof event);
    if (payload.len != sizeof event + event.question_bytes) return false;
    return asked_form_fits(&event) && asked_change_fits(&event) && asked_about_fits(&event);
}

static bool answer_came_fits(ev_bytes payload) {
    landing_answer_came event;
    memcpy(&event, payload.bytes, sizeof event);
    bool named = landing_digest_set(event.answer);
    if (event.what == LANDING_CAME_ANSWER && event.answer_bytes == 0) return false;
    if (!named && (event.what == LANDING_CAME_WITHDRAWN || event.answer_bytes != 0)) return false;
    if (named && event.what == LANDING_CAME_NOT_READABLE && event.answer_bytes == 0) return false;
    return landing_stored(event.log, event.log_bytes) && landing_stored(event.ahead_log, event.ahead_log_bytes);
}

static bool listed_fits(ev_bytes payload) {
    landing_listed event;
    memcpy(&event, payload.bytes, sizeof event);
    return landing_stored(event.targets, event.count);
}

static bool told_rows_fit(const landing_told *event, ev_bytes rows) {
    landing_red row;
    if (rows.len != event->named * sizeof row) return false;
    for (uint32_t index = 0; index < event->named; index++) {
        memcpy(&row, rows.bytes + index * sizeof row, sizeof row);
        if (row.machine > MACHINE_LAST || (event->machine != 0 && row.machine != event->machine)) return false;
    }
    return true;
}

static bool told_verdict_fits(const landing_told *event) {
    if ((event->verdict == LANDING_VERDICT_RED) != (event->reds != 0) || event->named > event->reds) return false;
    if ((event->verdict == LANDING_VERDICT_NOT_PROVEN) != (event->reason != 0)) return false;
    bool silent = event->verdict == LANDING_VERDICT_NO_ANSWER;
    return silent != landing_digest_set(event->answer) && !(silent && (event->late != 0 || event->machines != 0));
}

static bool told_fits(ev_bytes payload) {
    landing_told event;
    memcpy(&event, payload.bytes, sizeof event);
    if (!landing_stored(event.answer, event.answer_bytes) || !landing_stored(event.log, event.log_bytes)) return false;
    if ((event.machines == 1) != (event.machine != 0) || event.machine > MACHINE_LAST) return false;
    return told_verdict_fits(&event) && told_rows_fit(&event, landing_behind(payload, sizeof event));
}

static bool cleared_fits(ev_bytes payload) {
    landing_cleared event;
    memcpy(&event, payload.bytes, sizeof event);
    if ((event.why == LANDING_CLEARED_UNSTEADY) != (event.green_build != 0)) return false;
    if ((event.why == LANDING_CLEARED_OWED) != (event.landing != 0)) return false;
    bool agreed = event.why == LANDING_CLEARED_AGREED;
    return agreed == (event.change != 0) && agreed == (event.version != 0);
}

static bool machine_doubted_fits(ev_bytes payload) {
    landing_machine_doubted event;
    memcpy(&event, payload.bytes, sizeof event);
    bool doubted = event.state == LANDING_MACHINE_DOUBTED;
    if (doubted != (event.check != 0) || doubted != (event.build != 0) || doubted != (event.times != 0)) return false;
    return event.machine <= MACHINE_LAST;
}

const landing_pairs landing_proof_pairs[] = {
    {&landing_check_named_entry, check_named_fits}, {&landing_asked_entry, asked_fits}, {&landing_answer_came_entry, answer_came_fits},
    {&landing_listed_entry, listed_fits}, {&landing_told_entry, told_fits}, {&landing_cleared_entry, cleared_fits},
    {&landing_machine_doubted_entry, machine_doubted_fits}, {NULL, NULL},
};

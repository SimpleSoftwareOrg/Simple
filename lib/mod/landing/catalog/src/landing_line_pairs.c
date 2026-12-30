#include <string.h>

#include "lib/mod/landing/catalog/src/landing_pairs.h"
#include "lib/mod/landing/catalog/src/landing_rules.h"

static bool opened_rows_fit(const landing_opened *event, ev_bytes rows) {
    landing_opened_row row;
    if (rows.len != event->changes * sizeof row) return false;
    for (uint32_t index = 0; index < event->changes; index++) {
        memcpy(&row, rows.bytes + index * sizeof row, sizeof row);
        if (!landing_key_fits(&row.item) || !landing_digest_set(row.commit)) return false;
        if (!landing_id_fits(row.commit, event->id_bytes)) return false;
    }
    return true;
}

static bool opened_fits(ev_bytes payload) {
    landing_opened event;
    memcpy(&event, payload.bytes, sizeof event);
    bool stands = landing_digest_set(event.from_commit);
    if (stands != landing_digest_set(event.from_tree) || event.landing <= event.before) return false;
    if (!opened_rows_fit(&event, landing_behind(payload, sizeof event))) return false;
    if (event.line == LANDING_LINE_LATEST) return stands && event.changes != 0 && event.landing - event.before == 1;
    return event.changes == 0 && (stands || event.before == 0);
}

static bool said_result_fits(const landing_said *event) {
    bool refused = event->result == LANDING_SAID_REFUSED;
    if (refused != (event->refusal != 0) || (event->change != 0 && !refused)) return false;
    return event->exit_code == 0 || event->result != LANDING_SAID_NOT_KNOWN;
}

static bool said_fits(ev_bytes payload) {
    landing_said event;
    memcpy(&event, payload.bytes, sizeof event);
    bool move = event.program == LANDING_PROGRAM_MOVE;
    if (move != (event.attempt != 0) || !landing_stored(event.output, event.output_bytes) || !said_result_fits(&event)) return false;
    if (move && landing_digest_set(event.commit)) return true;
    return event.newest_landing == 0 && !landing_digest_set(event.tree);
}

static bool landed_fits(ev_bytes payload) {
    landing_landed event;
    memcpy(&event, payload.bytes, sizeof event);
    return event.taken_back <= event.changes;
}

static bool moved_outside_fits(ev_bytes payload) {
    landing_moved_outside event;
    memcpy(&event, payload.bytes, sizeof event);
    if (event.line == LANDING_LINE_LATEST) return event.landing > event.before;
    return event.landing == 0 || event.landing >= event.before;
}

static bool marked_fits(ev_bytes payload) {
    landing_marked event;
    memcpy(&event, payload.bytes, sizeof event);
    if ((event.fault == LANDING_FAULT_THIS_LANDING) != (event.landing != 0)) return false;
    return (event.state == LANDING_MARK_GREEN_AGAIN) == (event.fault == LANDING_FAULT_NONE);
}

static bool owed_fits(ev_bytes payload) {
    landing_owed event;
    memcpy(&event, payload.bytes, sizeof event);
    if (payload.len != sizeof event + event.folder_bytes) return false;
    if (event.state == LANDING_OWES_ITEM_KNOWN && event.item.seq == 0) return false;
    return (event.state == LANDING_OWES_PAID) == (event.red_landing == 0);
}

static bool good_fits(ev_bytes payload) {
    landing_good event;
    memcpy(&event, payload.bytes, sizeof event);
    return event.before < event.landing && (event.state != LANDING_GOOD_DOUBTED || event.before == 0);
}

static bool door_fits(ev_bytes payload) {
    landing_door event;
    memcpy(&event, payload.bytes, sizeof event);
    bool withdrawn = event.reason == LANDING_REASON_ANSWER_WITHDRAWN;
    if (!landing_together(event.wish, event.person)) return false;
    if (event.state == LANDING_DOOR_BEGINS && event.way == LANDING_WAY_OPEN) return false;
    if (landing_digest_set(event.question)) return withdrawn;
    return !withdrawn || (event.state == LANDING_DOOR_ENDS && event.person != 0);
}

static bool place_fits(uint32_t line, uint32_t sort, uint32_t landing) {
    if (line == 0 || (line == LANDING_LINE_LATEST && sort == LANDING_SORT_PUBLIC)) return false;
    return landing != 0 || line == LANDING_LINE_RELEASE_MARK;
}

static bool copy_wanted_fits(ev_bytes payload) {
    landing_copy_wanted event;
    memcpy(&event, payload.bytes, sizeof event);
    if (payload.len != sizeof event + event.place_bytes + event.name_bytes) return false;
    return place_fits(event.line, event.sort, event.landing);
}

static bool copied_fits(ev_bytes payload) {
    landing_copied event;
    memcpy(&event, payload.bytes, sizeof event);
    bool again = event.result == LANDING_COPIED_NOT_REACHED || event.result == LANDING_COPIED_NOT_KNOWN;
    if (payload.len != sizeof event + event.place_bytes || (event.again_us != 0 && !again)) return false;
    return place_fits(event.line, event.sort, event.landing);
}

static bool task_check_fits(const landing_task_wanted *event) {
    bool must = event->why >= LANDING_TASK_UNSTEADY && event->why <= LANDING_TASK_OUTSIDE;
    if (event->check == 0) return !must && event->folder_bytes == 0;
    return event->name_bytes != 0;
}

static bool task_change_fits(const landing_task_wanted *event) {
    if (!landing_together(event->change, event->version)) return false;
    return event->why != LANDING_TASK_OWED || event->change != 0;
}

enum { LANDING_REASONS_FACTOR = 2 };

static bool task_wanted_fits(ev_bytes payload) {
    landing_task_wanted event;
    memcpy(&event, payload.bytes, sizeof event);
    if (payload.len != sizeof event + event.name_bytes + event.folder_bytes || !landing_stored(event.proof, event.proof_bytes)) return false;
    if ((event.why == LANDING_TASK_RED_LANDING) != (event.reasons != 0)) return false;
    return event.reasons < LANDING_REASONS_FACTOR * LANDING_WHY_NOT_PROTECTED && task_check_fits(&event) && task_change_fits(&event);
}

const landing_pairs landing_line_pairs[] = {
    {&landing_opened_entry, opened_fits}, {&landing_said_entry, said_fits}, {&landing_landed_entry, landed_fits},
    {&landing_moved_outside_entry, moved_outside_fits}, {&landing_marked_entry, marked_fits}, {&landing_owed_entry, owed_fits},
    {&landing_good_entry, good_fits}, {&landing_door_entry, door_fits}, {&landing_copy_wanted_entry, copy_wanted_fits},
    {&landing_copied_entry, copied_fits}, {&landing_task_wanted_entry, task_wanted_fits}, {NULL, NULL},
};

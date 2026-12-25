#include <string.h>

#include "lib/mod/landing/catalog/src/landing_pairs.h"
#include "lib/mod/landing/catalog/src/landing_rules.h"

typedef struct offer {
    uint64_t item;
    uint64_t word;
    uint32_t takes_back;
    uint32_t folders;
    uint32_t folders_bytes;
    uint8_t word_kind;
    uint8_t class;
    uint8_t source;
} offer;

static bool folders_fit(ev_bytes text, uint32_t bytes, uint32_t folders) {
    uint32_t count = 0;
    return landing_list_fits(text, 0, bytes, &count) && text.len == bytes && count == folders;
}

static bool offer_fits(const offer *one, ev_bytes text) {
    if (!folders_fit(text, one->folders_bytes, one->folders)) return false;
    if (one->source == LANDING_SOURCE_RULE) {
        return one->takes_back != 0 && one->class == LANDING_CLASS_LATEST && one->word == 0 && one->word_kind == 0;
    }
    if (one->word == 0 || one->word_kind == 0) return false;
    return one->word_kind != LANDING_WORD_ITEM || one->word == one->item;
}

static bool brought_fits(ev_bytes payload) {
    landing_brought event;
    memcpy(&event, payload.bytes, sizeof event);
    offer one = {.item = event.item.seq, .word = event.word, .takes_back = event.takes_back, .folders = event.folders,
                 .folders_bytes = event.folders_bytes, .word_kind = event.word_kind, .class = event.class, .source = event.source};
    if (event.source == LANDING_SOURCE_RULE && event.answer_to != 0) return false;
    return offer_fits(&one, landing_behind(payload, sizeof event));
}

static bool offered_fits(ev_bytes payload) {
    landing_offered event;
    memcpy(&event, payload.bytes, sizeof event);
    offer one = {.item = event.item.seq, .word = event.word, .takes_back = event.takes_back, .folders = event.folders,
                 .folders_bytes = event.folders_bytes, .word_kind = event.word_kind, .class = event.class, .source = event.source};
    return offer_fits(&one, landing_behind(payload, sizeof event));
}

static bool yes_fits(const landing_agreed *event) {
    bool rule = event->kind == LANDING_AGREES_TAKEN_BACK;
    if (rule != (event->role == LANDING_ROLE_RULE)) return false;
    if (rule) return event->class == LANDING_CLASS_LATEST;
    if (event->person == 0 && event->run.seq == 0) return false;
    if (event->role == LANDING_ROLE_OWNER) return event->settled.seq != 0;
    return event->kind != LANDING_AGREES_PROTECTED;
}

static bool agreed_fits(ev_bytes payload) {
    landing_agreed event;
    memcpy(&event, payload.bytes, sizeof event);
    if (!folders_fit(landing_behind(payload, sizeof event), event.folders_bytes, event.folders)) return false;
    if ((event.kind == LANDING_AGREES_BREAKS) != (event.folders != 0)) return false;
    bool undoes = event.kind == LANDING_AGREES_TAKEN_BACK || event.kind == LANDING_AGREES_READ_AFTER;
    return undoes == (event.takes_back != 0) && yes_fits(&event);
}

static bool not_agreed_fits(ev_bytes payload) {
    landing_not_agreed event;
    memcpy(&event, payload.bytes, sizeof event);
    if (event.why == LANDING_SAYS_NO_READER) return event.person != 0 || event.run.seq != 0;
    return event.why != LANDING_SAYS_NO_OWNER || event.person != 0;
}

static bool wished_fits(ev_bytes payload) {
    landing_wished event;
    memcpy(&event, payload.bytes, sizeof event);
    bool of_change = event.what == LANDING_WISH_FIRST || event.what == LANDING_WISH_OUT;
    if (of_change != (event.change != 0) || of_change != (event.version != 0)) return false;
    return (event.what == LANDING_WISH_OPEN) == (event.reason != 0);
}

static bool answered_fits(ev_bytes payload) {
    landing_answered event;
    memcpy(&event, payload.bytes, sizeof event);
    if (!landing_together(event.change, event.version)) return false;
    return (event.result == LANDING_RESULT_REFUSED) == (event.why != 0);
}

static bool held_fits(ev_bytes payload) {
    landing_held event;
    memcpy(&event, payload.bytes, sizeof event);
    bool behind_one = event.why == LANDING_HELD_NO_FIT || event.why == LANDING_HELD_RED_AHEAD;
    return behind_one == (event.behind != 0);
}

static bool left_check_fits(const landing_left *event) {
    bool must = event->why == LANDING_LEFT_RED || event->why == LANDING_LEFT_RED_TOGETHER || event->why == LANDING_LEFT_UNSTEADY;
    if (must && event->check == 0) return false;
    return landing_together(event->check, event->name_bytes) && (event->folder_bytes == 0 || event->check != 0);
}

static bool left_other_fits(const landing_left *event) {
    if (!landing_together(event->other_change, event->other_version)) return false;
    if (event->why == LANDING_LEFT_RED_TOGETHER) return event->other_change != 0;
    return event->other_change == 0 || event->why == LANDING_LEFT_NO_FIT;
}

static bool left_costs_fit(const landing_left *event) {
    bool costs = event->why >= LANDING_LEFT_RED && event->why <= LANDING_LEFT_UNSTEADY;
    bool slow = event->why == LANDING_LEFT_SLOW;
    if (costs != (event->costs != 0) || slow != (event->took_ms != 0) || slow != (event->usual_ms != 0)) return false;
    return event->refusal == 0 || event->why == LANDING_LEFT_REFUSED;
}

static bool left_fits(ev_bytes payload) {
    landing_left event;
    uint32_t paths = 0;
    memcpy(&event, payload.bytes, sizeof event);
    ev_bytes text = landing_behind(payload, sizeof event);
    uint32_t before = (uint32_t)event.name_bytes + event.folder_bytes;
    if (!landing_list_fits(text, before, event.paths_bytes, &paths) || text.len != before + event.paths_bytes) return false;
    if (event.paths_bytes == 0 && event.more_paths != 0) return false;
    if (!landing_stored(event.proof, event.proof_bytes)) return false;
    return left_check_fits(&event) && left_other_fits(&event) && left_costs_fit(&event);
}

static bool fit_rows_fit(const landing_fit_wanted *event, ev_bytes rows) {
    landing_fit_row row;
    if (rows.len != event->changes * sizeof row) return false;
    for (uint32_t index = 0; index < event->changes; index++) {
        memcpy(&row, rows.bytes + index * sizeof row, sizeof row);
        if (!landing_digest_set(row.commit) || !landing_id_fits(row.commit, event->id_bytes)) return false;
    }
    return true;
}

static bool fit_wanted_fits(ev_bytes payload) {
    landing_fit_wanted event;
    memcpy(&event, payload.bytes, sizeof event);
    bool commits = event.what == LANDING_FIT_COMMITS;
    bool undo = event.what == LANDING_FIT_UNDO;
    if (undo != (event.changes == 0) || undo != (event.takes_back != 0)) return false;
    if (commits != (event.landing != 0) || commits != landing_digest_set(event.question)) return false;
    return fit_rows_fit(&event, landing_behind(payload, sizeof event));
}

static bool run_over_fits(ev_bytes payload) {
    landing_run_over event;
    memcpy(&event, payload.bytes, sizeof event);
    if (event.exit_code != 0 && event.how != LANDING_RUN_ENDED) return false;
    return !landing_digest_set(event.output) || event.output_bytes != 0;
}

static bool fitted_step_fits(const landing_fitted *event) {
    if (event->step > event->steps || !landing_together(event->change, event->version)) return false;
    if ((event->change == 0) != (event->takes_back != 0)) return false;
    bool fits = event->result == LANDING_FITTED_FITS;
    if (fits != landing_digest_set(event->tree) || (!fits && landing_digest_set(event->commit))) return false;
    bool ahead = event->result == LANDING_FITTED_NOT_AHEAD;
    return ahead == (event->other_change != 0) && ahead == (event->other_version != 0);
}

static bool built_on_fits(const landing_fitted *event) {
    if (event->built_on != 0 && event->takes_back == 0) return false;
    return event->built_on_landing == 0 || event->built_on > LANDING_BUILT_ON_NOTHING;
}

static bool fitted_facts_fit(const landing_fitted *event) {
    if (!built_on_fits(event)) return false;
    if (event->result != LANDING_FITTED_NOT_KNOWN && event->result != LANDING_FITTED_NOT_HERE) return true;
    return event->built_on == 0 && event->layout == 0 && event->protected == 0 && event->folders_bytes == 0;
}

static bool fitted_paths_fit(const landing_fitted *event) {
    bool must = event->result == LANDING_FITTED_NOT_LATEST || event->result == LANDING_FITTED_NOT_AHEAD;
    if (must && event->paths_bytes == 0) return false;
    if (event->more_paths != 0 && event->paths_bytes == 0) return false;
    return must || event->result == LANDING_FITTED_MAKE_AGAIN || event->paths_bytes == 0;
}

static bool fitted_fits(ev_bytes payload) {
    landing_fitted event;
    uint32_t paths = 0;
    uint32_t folders = 0;
    memcpy(&event, payload.bytes, sizeof event);
    ev_bytes text = landing_behind(payload, sizeof event);
    if (!landing_list_fits(text, 0, event.paths_bytes, &paths)) return false;
    if (!landing_list_fits(text, event.paths_bytes, event.folders_bytes, &folders) || folders > LANDING_FOLDERS_MOST) return false;
    if (text.len != (uint32_t)event.paths_bytes + event.folders_bytes) return false;
    return fitted_step_fits(&event) && fitted_facts_fit(&event) && fitted_paths_fit(&event);
}

const landing_pairs landing_change_pairs[] = {
    {&landing_brought_entry, brought_fits}, {&landing_offered_entry, offered_fits}, {&landing_agreed_entry, agreed_fits},
    {&landing_not_agreed_entry, not_agreed_fits}, {&landing_wished_entry, wished_fits}, {&landing_answered_entry, answered_fits},
    {&landing_held_entry, held_fits}, {&landing_left_entry, left_fits}, {&landing_fit_wanted_entry, fit_wanted_fits},
    {&landing_run_over_entry, run_over_fits}, {&landing_fitted_entry, fitted_fits}, {NULL, NULL},
};

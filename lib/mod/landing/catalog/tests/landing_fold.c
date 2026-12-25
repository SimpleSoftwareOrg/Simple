#include "lib/mod/landing/catalog/tests/landing_fold.h"

#include <string.h>

#include "lib/fmt/nameno/nameno.h"

enum { AGREED_BYTES = sizeof(landing_agreed) };

typedef struct taker {
    const ev_entry *entry;
    void (*take)(landing_fold *fold, uint64_t number, ev_bytes payload);
} taker;

static bool is_in(landing_fold *fold, uint32_t number, uint32_t room) {
    if (number < room) return true;
    fold->refused++;
    return false;
}

static void put_place(landing_fold_place *place, const uint8_t *commit, const uint8_t *tree, uint32_t landing) {
    memset(place, 0, sizeof *place);
    memcpy(place->commit, commit, LANDING_DIGEST_BYTES);
    memcpy(place->tree, tree, LANDING_DIGEST_BYTES);
    place->landing = landing;
}

static void owe(landing_fold *fold, const landowed_fact *fact) {
    if (landowed_apply(&fold->owed, fact) != LANDOWED_APPLIED) fold->refused++;
}

static void take_offered(landing_fold *fold, uint64_t number, ev_bytes payload) {
    landing_offered event;
    memcpy(&event, payload.bytes, sizeof event);
    if (number == 0 || !is_in(fold, event.change, LANDING_FOLD_CHANGES)) return;
    landing_fold_change *change = &fold->changes[event.change];
    memset(change, 0, sizeof *change);
    change->version = event.version;
    change->on_way = 1;
}

static void take_agreed(landing_fold *fold, uint64_t number, ev_bytes payload) {
    if (!is_in(fold, fold->yes_count, LANDING_FOLD_YESES)) return;
    landing_fold_yes *yes = &fold->yeses[fold->yes_count];
    uint32_t text = payload.len - AGREED_BYTES;
    if (!is_in(fold, text, sizeof yes->folders)) return;
    memcpy(&yes->said, payload.bytes, sizeof yes->said);
    if (text != 0) memcpy(yes->folders, payload.bytes + sizeof yes->said, text);
    yes->number = number;
    fold->yes_count++;
}

static uint32_t folder_numbers(const landing_fold_yes *yes, uint64_t *numbers) {
    core_str_t rest = {yes->folders, yes->said.folders_bytes};
    uint32_t count = 0;
    while (rest.len > 0 && count < LANDING_FOLDERS_MOST) {
        core_str_t name;
        core_str_split_once(rest, (core_str_t){"", 1}, &name, &rest);
        count += nameno_of(name, &numbers[count]);
    }
    return count;
}

static void take_answered(landing_fold *fold, uint64_t number, ev_bytes payload) {
    static uint64_t folders[LANDING_FOLDERS_MOST];
    landing_answered event;
    memcpy(&event, payload.bytes, sizeof event);
    for (uint32_t index = 0; index < fold->yes_count; index++) {
        landing_fold_yes *yes = &fold->yeses[index];
        if (yes->number != event.about || event.result != LANDING_RESULT_TAKEN) continue;
        yes->taken = number;
        if (yes->said.kind != LANDING_AGREES_BREAKS) continue;
        landowed_fact fact = {.kind = LANDOWED_BREAKS_NAMED, .change = {event.change, event.version}, .folders = folders};
        fact.folder_count = folder_numbers(yes, folders);
        owe(fold, &fact);
        fact.kind = LANDOWED_BREAKS_AGREED;
        owe(fold, &fact);
    }
}

static void take_joined(landing_fold *fold, uint64_t number, ev_bytes payload) {
    landing_joined event;
    memcpy(&event, payload.bytes, sizeof event);
    if (number == 0 || !is_in(fold, event.change, LANDING_FOLD_CHANGES)) return;
    landing_fold_change *change = &fold->changes[event.change];
    change->seat = event.seat;
    change->class = event.class;
    change->alone = event.alone;
}

static void take_put_first(landing_fold *fold, uint64_t number, ev_bytes payload) {
    landing_put_first event;
    memcpy(&event, payload.bytes, sizeof event);
    if (is_in(fold, event.change, LANDING_FOLD_CHANGES)) fold->changes[event.change].first = number;
}

static void take_held(landing_fold *fold, uint64_t number, ev_bytes payload) {
    landing_held event;
    memcpy(&event, payload.bytes, sizeof event);
    if (number != 0 && is_in(fold, event.change, LANDING_FOLD_CHANGES)) fold->changes[event.change].behind = event.behind;
}

static void take_left(landing_fold *fold, uint64_t number, ev_bytes payload) {
    landing_left event;
    memcpy(&event, payload.bytes, sizeof event);
    if (number == 0 || !is_in(fold, event.change, LANDING_FOLD_CHANGES)) return;
    fold->changes[event.change].on_way = 0;
    fold->changes[event.change].seat = 0;
    landowed_fact fact = {.kind = LANDOWED_OFFER_GONE, .change = {event.change, event.version}};
    if (landowed_apply(&fold->owed, &fact) == LANDOWED_UNKNOWN_FACT) fold->refused++;
}

static void take_check_named(landing_fold *fold, uint64_t number, ev_bytes payload) {
    landing_check_named event;
    memcpy(&event, payload.bytes, sizeof event);
    if (number == 0 || !is_in(fold, event.check, LANDING_FOLD_CHECKS)) return;
    landing_fold_check *check = &fold->checks[event.check];
    const char *text = (const char *)payload.bytes + sizeof event;
    memcpy(check->name, text, event.name_bytes);
    check->name_bytes = event.name_bytes;
    check->known = 1;
    if (!nameno_of((core_str_t){text + event.name_bytes, event.folder_bytes}, &check->folder)) check->folder = 0;
}

static void take_asked(landing_fold *fold, uint64_t number, ev_bytes payload) {
    landing_asked event;
    memcpy(&event, payload.bytes, sizeof event);
    if (number == 0 || !is_in(fold, event.build, LANDING_FOLD_BUILDS)) return;
    landing_fold_build *build = &fold->builds[event.build];
    build->asked = event;
    if (event.question_bytes != 0) memcpy(build->question, payload.bytes + sizeof event, event.question_bytes);
}

static void take_told(landing_fold *fold, uint64_t number, ev_bytes payload) {
    landing_told event;
    memcpy(&event, payload.bytes, sizeof event);
    if (number == 0 || !is_in(fold, event.build, LANDING_FOLD_BUILDS) || event.verdict == LANDING_VERDICT_NO_ANSWER) return;
    fold->builds[event.build].told = event;
    if (event.named != 0) memcpy(fold->builds[event.build].reds, payload.bytes + sizeof event, event.named * sizeof(landing_red));
}

static void take_cleared(landing_fold *fold, uint64_t number, ev_bytes payload) {
    if (number == 0 || !is_in(fold, fold->cleared_count, LANDING_FOLD_CLEARED)) return;
    memcpy(&fold->cleared[fold->cleared_count], payload.bytes, sizeof fold->cleared[0]);
    fold->cleared_count++;
}

const landing_cleared *landing_fold_cleared(const landing_fold *fold, uint32_t build, uint32_t check) {
    for (uint32_t index = fold->cleared_count; index > 0; index--) {
        const landing_cleared *one = &fold->cleared[index - 1];
        if (one->build == build && one->check == check) return one;
    }
    return NULL;
}

static void take_opened(landing_fold *fold, uint64_t number, ev_bytes payload) {
    landing_opened event;
    memcpy(&event, payload.bytes, sizeof event);
    if (number == 0 || !is_in(fold, event.changes, LANDING_STACK_MOST + 1)) return;
    landing_fold_open *open = &fold->open[event.line - 1];
    memset(open, 0, sizeof *open);
    open->said = event;
    if (event.changes != 0) memcpy(open->rows, payload.bytes + sizeof event, event.changes * sizeof open->rows[0]);
}

static void close_open(landing_fold *fold, uint32_t attempt) {
    for (uint32_t line = 0; line < 2; line++) {
        if (fold->open[line].said.attempt == attempt) memset(&fold->open[line], 0, sizeof fold->open[line]);
    }
}

static void take_said(landing_fold *fold, uint64_t number, ev_bytes payload) {
    landing_said event;
    memcpy(&event, payload.bytes, sizeof event);
    if (number == 0 || event.program != LANDING_PROGRAM_MOVE) return;
    if (event.result >= LANDING_SAID_REFUSED && event.result <= LANDING_SAID_STOP_THE_LINE) close_open(fold, event.attempt);
}

static uint32_t reds_owed(const landing_fold *fold, const landing_fold_build *build, landowed_red *reds) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < build->told.named; index++) {
        uint32_t check = build->reds[index].check;
        const landing_cleared *cleared = landing_fold_cleared(fold, build->asked.build, check);
        if (cleared == NULL || cleared->why == LANDING_CLEARED_UNSTEADY) continue;
        reds[count] = (landowed_red){.folder = fold->checks[check % LANDING_FOLD_CHECKS].folder, .check = check};
        count++;
    }
    return count;
}

static void take_landed(landing_fold *fold, uint64_t number, ev_bytes payload) {
    static landowed_change changes[LANDING_STACK_MOST];
    static landowed_red reds[LANDING_REDS_MOST];
    landing_landed event;
    memcpy(&event, payload.bytes, sizeof event);
    const landing_fold_open *open = &fold->open[0];
    if (number == 0 || open->said.attempt != event.attempt || !is_in(fold, open->said.build, LANDING_FOLD_BUILDS)) return;
    put_place(&fold->latest, event.commit, event.tree, event.landing);
    for (uint32_t index = 0; index < open->said.changes; index++) {
        const landing_opened_row *row = &open->rows[index];
        changes[index] = (landowed_change){row->change, row->version};
        memset(&fold->changes[row->change % LANDING_FOLD_CHANGES], 0, sizeof fold->changes[0]);
    }
    landowed_fact fact = {.kind = LANDOWED_LANDED, .landing = event.landing, .time_s = 1};
    uint32_t red_count = reds_owed(fold, &fold->builds[open->said.build], reds);
    fact.build = (landowed_build){.changes = changes, .reds = reds, .change_count = open->said.changes, .red_count = red_count};
    owe(fold, &fact);
    close_open(fold, event.attempt);
}

static void take_moved_outside(landing_fold *fold, uint64_t number, ev_bytes payload) {
    landing_moved_outside event;
    memcpy(&event, payload.bytes, sizeof event);
    bool latest = event.line == LANDING_LINE_LATEST;
    if (number != 0) put_place(latest ? &fold->latest : &fold->good, event.commit, event.tree, event.landing != 0 ? event.landing : event.before);
}

static void take_owed(landing_fold *fold, uint64_t number, ev_bytes payload) {
    landing_owed event;
    memcpy(&event, payload.bytes, sizeof event);
    if (number == 0 || event.state != LANDING_OWES_PAID || !is_in(fold, event.check, LANDING_FOLD_CHECKS)) return;
    landowed_fact fact = {.kind = LANDOWED_CHECK_GREEN, .red = {fold->checks[event.check].folder, event.check}, .landing = fold->latest.landing};
    owe(fold, &fact);
}

static void take_good(landing_fold *fold, uint64_t number, ev_bytes payload) {
    landing_good event;
    memcpy(&event, payload.bytes, sizeof event);
    if (number == 0) return;
    if (event.state != LANDING_GOOD_STANDS) {
        fold->good.doubted = 1;
        return;
    }
    put_place(&fold->good, event.commit, event.tree, event.landing);
    memset(&fold->open[1], 0, sizeof fold->open[1]);
}

static void take_door(landing_fold *fold, uint64_t number, ev_bytes payload) {
    landing_door event;
    memcpy(&event, payload.bytes, sizeof event);
    if (number != 0) fold->way = event.way;
}

static const taker takers[] = {
    {&landing_offered_entry, take_offered},
    {&landing_agreed_entry, take_agreed},
    {&landing_answered_entry, take_answered},
    {&landing_joined_entry, take_joined},
    {&landing_put_first_entry, take_put_first},
    {&landing_held_entry, take_held},
    {&landing_left_entry, take_left},
    {&landing_check_named_entry, take_check_named},
    {&landing_asked_entry, take_asked},
    {&landing_told_entry, take_told},
    {&landing_cleared_entry, take_cleared},
    {&landing_opened_entry, take_opened},
    {&landing_said_entry, take_said},
    {&landing_landed_entry, take_landed},
    {&landing_moved_outside_entry, take_moved_outside},
    {&landing_owed_entry, take_owed},
    {&landing_good_entry, take_good},
    {&landing_door_entry, take_door},
};

void landing_fold_begin(landing_fold *fold) {
    memset(fold, 0, sizeof *fold);
    fold->way = LANDING_WAY_SHUT;
}

void landing_fold_record(landing_fold *fold, uint64_t number, const ev_entry *entry, ev_bytes payload) {
    for (size_t index = 0; index < sizeof takers / sizeof takers[0]; index++) {
        if (takers[index].entry == entry) takers[index].take(fold, number, payload);
    }
}

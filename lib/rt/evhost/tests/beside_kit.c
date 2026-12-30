#include "lib/rt/evhost/tests/beside_kit.h"

#include <string.h>

#include "lib/rt/evhost/tests/unread.h"

enum { DRAIN_MOST = 400, SORTS = 5, AFTER = 7, OPS = 8, ARG_SHIFT = 3, SMALL_COST = 3000, BIG_COST = 200000, HEAD_ROWS = 64, WAIT_MOST = 3000 };

typedef struct made_box {
    ev_application application;
    const ev_system *listed[BESIDE_SYSTEMS];
    ev_system systems[BESIDE_SYSTEMS];
    ev_subsystem parts[BESIDE_SYSTEMS][BESIDE_PARTS];
    ev_instance instances[BESIDE_SYSTEMS][BESIDE_PARTS];
    beside_states states;
    evhost_code codes[BESIDE_SYSTEMS];
    evlink_head heads[HEAD_ROWS];
} made_box;

typedef struct kept_file {
    _Alignas(8) unsigned char bytes[BESIDE_FILE_BYTES];
    uint64_t size;
    simclock_t clock;
} kept_file;

evhost_beside beside_fold;
uint32_t beside_apart;

static made_box boxes[BESIDE_BOXES];
static kept_file kept;
static _Alignas(8) unsigned char written[BESIDE_FILE_BYTES];
static ev_module loud_module;
static ev_selector loud_selector;
static ev_fold loud_folds[BESIDE_FOLDS];

static void loud_fold(void *state, const ev_head *head, const unsigned char *payload) {
    desk_tally *tally = state;
    (void)head;
    (void)payload;
    tally->asks += BESIDE_LOUD;
}

static const ev_module *loud_clerk(void) {
    loud_module = desk_clerk_module;
    loud_selector = desk_clerk_module.selectors[0];
    memcpy(loud_folds, loud_selector.folds, sizeof loud_folds);
    loud_folds[0].fold = loud_fold;
    loud_selector.folds = loud_folds;
    loud_module.selectors = &loud_selector;
    return &loud_module;
}

static void *own_state(made_box *box, const ev_module *module) {
    if (module == &desk_clerk_module) return &box->states.front;
    if (module == &work_doer_module) return &box->states.back;
    return module == &log_keeper_module ? &box->states.audit : NULL;
}

static void make_system(made_box *box, uint16_t system, const ev_system *from) {
    box->systems[system] = *from;
    for (uint16_t part = 0; part < from->subsystem_count && part < BESIDE_PARTS; part++) {
        box->parts[system][part] = from->subsystems[part];
        box->instances[system][part] = from->subsystems[part].instances[0];
        box->instances[system][part].state = own_state(box, box->instances[system][part].module);
        box->parts[system][part].instances = &box->instances[system][part];
    }
    box->systems[system].subsystems = box->parts[system];
    box->listed[system] = &box->systems[system];
    box->codes[system].form = EV_VERSION_SHARED_OBJECT;
}

static void make_box(beside_box number, const ev_application *from) {
    made_box *box = &boxes[number];
    memset(box, 0, sizeof *box);
    box->application = *from;
    for (uint16_t system = 0; system < from->system_count && system < BESIDE_SYSTEMS; system++) {
        make_system(box, system, from->systems[system]);
        box->codes[system].digest[0] = number == BESIDE_OLD ? 0xA0 : 0xB0;
    }
    box->codes[BACK].digest[0] = 0xC0;
    box->application.systems = box->listed;
}

static const ev_application *old_of(beside_change change) {
    if (change == BESIDE_FEWER_KINDS) return evhost_unread_newer();
    if (change == BESIDE_FEWER_SYSTEMS) return &trio_backfill_application;
    return change == BESIDE_OLD_LINK ? &trio_late_application : &pair_application;
}

static const ev_application *new_of(beside_change change) {
    if (change == BESIDE_NEW_KINDS) return evhost_unread_newer();
    if (change == BESIDE_NEW_SYSTEMS) return evhost_unread_wider();
    if (change == BESIDE_NEW_LINK || change == BESIDE_OLD_LINK) return &trio_backfill_application;
    return change == BESIDE_LATE_LINK ? pair_after_application() : &pair_application;
}

evhost_config beside_config(beside_box box) {
    made_box *made = &boxes[box];
    evhost_config config = box == BESIDE_OLD ? evhost_kit_config(&made->application) : kit_second_config(&made->application);
    config.codes = made->codes;
    config.code_count = made->application.system_count;
    config.head_rows = made->heads;
    config.head_cap = HEAD_ROWS;
    return config;
}

const beside_states *beside_states_of(beside_box box) {
    return &boxes[box].states;
}

static bool wrote_before(void) {
    if (kit_open_app(&pair_application) != EVHOST_OK || evhost_kit_ask(BESIDE_VALUE, ACT_ORDER) != EVHOST_OK) return false;
    if (kit_drain(NULL) != EVHOST_IDLE) return false;
    evhost_close(&kit_host);
    kit_clear_outlet();
    return true;
}

bool beside_start(beside_change change) {
    static evhost_config config;
    evhost_kit_reset();
    memset(&beside_fold, 0, sizeof beside_fold);
    memset(evhost_unread_wanted, 0, sizeof evhost_unread_wanted);
    evhost_unread_wanted[0] = 1;
    evhost_unread_wanted[2] = 3;
    make_box(BESIDE_OLD, old_of(change));
    make_box(BESIDE_NEW, new_of(change));
    if (change == BESIDE_LOUD_FOLD) boxes[BESIDE_NEW].instances[FRONT][0].module = loud_clerk();
    config = beside_config(BESIDE_OLD);
    if (change == BESIDE_FEWER_SYSTEMS && !wrote_before()) return false;
    return evhost_kit_open(&config, NULL) == EVHOST_OK;
}

static evhost_rc push_one(uint64_t value) {
    static const uint16_t acts[SORTS] = {ACT_REPLY, ACT_ORDER, ACT_EFFECT, ACT_QUIET, ACT_ORDER};
    if (value % (SORTS + 1u) == SORTS) return evhost_kit_job(BESIDE_VALUE + value);
    return evhost_kit_ask(BESIDE_VALUE + value, acts[value % SORTS]);
}

static bool went_on(evhost_rc result) {
    simclock_advance(&kit_clock, 1);
    return result == EVHOST_OK || result == EVHOST_IDLE;
}

bool beside_traffic(uint64_t from, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (push_one(from + index) != EVHOST_OK) return false;
        if (!went_on(evhost_run(&kit_host, NULL))) return false;
    }
    return true;
}

evhost_rc beside_begin(void) {
    evhost_config config = beside_config(BESIDE_NEW);
    return evhost_beside_open(&beside_fold, &kit_host, &config);
}

bool beside_catch_up(uint64_t cost) {
    evhost_behind behind = {.bytes = 1};
    for (uint32_t turns = 0; turns < KIT_RECORDS && behind.bytes > 0; turns++) {
        if (evhost_beside_turn(&beside_fold, cost, &behind) != EVHOST_OK) return false;
    }
    return behind.bytes == 0;
}

static bool drained(void) {
    evhost_rc result = EVHOST_OK;
    for (uint32_t groups = 0; groups < DRAIN_MOST && result == EVHOST_OK; groups++) result = evhost_run(&kit_host, NULL);
    return result == EVHOST_IDLE;
}

static void keep_given(beside_ending *end) {
    for (uint32_t index = 0; index < kit_outlet.count && index < KIT_SEEN; index++) {
        const kit_seen *seen = &kit_outlet.seen[index];
        const uint64_t words[BESIDE_GIVEN_WORDS] = {seen->system, seen->again,      seen->kind,   seen->seq,      (uint64_t)seen->time_us, seen->number,
                                                    seen->value,  seen->synced_end, seen->starts, seen->next_seq, seen->file_end};
        memcpy(end->given[index], words, sizeof words);
    }
}

static void keep_ending(beside_ending *end) {
    keep_given(end);
    for (uint16_t system = 0; system < EV_MAX_SYSTEMS; system++) end->next_seq[system] = evhost_next_seq(&kit_host, system);
    end->starts = evhost_starts(&kit_host);
    end->states = boxes[BESIDE_NEW].states;
    end->delivered = kit_outlet.count;
    if (kit_read_file(written, sizeof written, &end->file_bytes)) end->file_crc = rawfile_crc32c(written, end->file_bytes);
}

static void keep_report(beside_ending *end, const evhost_report *report) {
    const uint64_t words[BESIDE_REPORT_WORDS] = {
        report->result, report->wiring.finding, report->wiring.bytes, report->file, report->links, report->system, report->saved,
        report->more_skipped_kinds, report->seq, report->offset, report->records, report->torn_bytes, report->redelivered, report->free_bytes,
        report->skipped, (uint64_t)report->future_systems + ((uint64_t)report->ahead_catalogs << 16u), report->skipped_kind_count,
        report->saved_at};
    memcpy(end->report, words, sizeof words);
    memcpy(end->skipped, kit_host.skipped_kinds, sizeof end->skipped);
}

static bool same_skipped(const evhost_skipped *left, const evhost_skipped *right) {
    if (left->system != right->system || left->kind != right->kind || left->count != right->count) return false;
    return memcmp(left->system_name, right->system_name, sizeof left->system_name) == 0;
}

static uint32_t skipped_apart(const beside_ending *left, const beside_ending *right) {
    for (uint32_t row = 0; row < EVHOST_MAX_SKIPPED_KINDS; row++) {
        if (!same_skipped(&left->skipped[row], &right->skipped[row])) return 4u;
    }
    return 0;
}

static uint32_t endings_apart(const beside_ending *left, const beside_ending *right) {
    uint32_t apart = skipped_apart(left, right) | (left->result == right->result ? 0u : 1u);
    if (memcmp(left->report, right->report, sizeof left->report) != 0) apart |= 2u;
    if (memcmp(&left->states, &right->states, sizeof left->states) != 0) apart |= 8u;
    if (memcmp(left->next_seq, right->next_seq, sizeof left->next_seq) != 0) apart |= 16u;
    if (left->starts != right->starts || left->delivered != right->delivered) apart |= 32u;
    if (memcmp(left->given, right->given, sizeof left->given) != 0) apart |= 128u;
    return apart | (left->file_bytes == right->file_bytes && left->file_crc == right->file_crc ? 0u : 64u);
}

static bool ended(beside_ending *end, evhost_beside *resume) {
    static evhost_report report;
    evhost_config config = beside_config(BESIDE_NEW);
    config.resume = resume;
    memset(end, 0, sizeof *end);
    kit_clear_outlet();
    end->result = evhost_kit_open(&config, &report);
    keep_report(end, &report);
    if (end->result == EVHOST_OK && !(drained() && beside_traffic(0, AFTER) && drained())) return false;
    keep_ending(end);
    evhost_close(&kit_host);
    return true;
}

static void spoil_owned_states(made_box *box) {
    for (uint16_t system = 0; system < box->application.system_count; system++) {
        for (uint16_t part = 0; part < box->systems[system].subsystem_count; part++) {
            const ev_instance *instance = &box->instances[system][part];
            if (instance->state != NULL) memset(instance->state, 0xFF, instance->state_bytes);
        }
    }
}

static bool back_to_the_switch(void) {
    kit_clock = kept.clock;
    spoil_owned_states(&boxes[BESIDE_NEW]);
    return kit_write_file(kept.bytes, kept.size);
}

bool beside_switch_is_a_start(void) {
    static beside_ending resumed;
    static beside_ending started;
    bool open = beside_fold.open;
    evhost_close(&kit_host);
    if (!kit_read_file(kept.bytes, sizeof kept.bytes, &kept.size)) return false;
    kept.clock = kit_clock;
    if (!open || !ended(&resumed, &beside_fold) || beside_fold.open) return false;
    if (!back_to_the_switch() || !ended(&started, NULL)) return false;
    beside_apart = endings_apart(&resumed, &started);
    return beside_apart == 0;
}

static bool play_turn(uint64_t cost) {
    evhost_behind behind;
    return evhost_beside_turn(&beside_fold, cost, &behind) == EVHOST_OK && behind.cost <= cost + (uint64_t)KIT_GROUP_BYTES * EVHOST_FOLD_RECORD_COST;
}

static bool again_from_the_start(uint32_t choice) {
    if (choice != 0) {
        simclock_advance(&kit_clock, choice * WAIT_MOST / OPS);
        return true;
    }
    evhost_beside_close(&beside_fold);
    return beside_begin() == EVHOST_OK;
}

static bool play_step(uint8_t byte, uint64_t value) {
    uint32_t choice = (uint32_t)byte >> ARG_SHIFT;
    evhost_rc pushed;
    if (byte % OPS < 3u) {
        pushed = push_one(value + choice);
        return pushed == EVHOST_OK || pushed == EVHOST_FULL;
    }
    if (byte % OPS < 5u) return went_on(evhost_run(&kit_host, NULL));
    if (byte % OPS == 5u) return play_turn((uint64_t)choice * SMALL_COST);
    if (byte % OPS == 6u) return play_turn((uint64_t)choice * BIG_COST);
    return again_from_the_start(choice);
}

static const beside_change CHANGES[BESIDE_CHANGES] = {BESIDE_SAME,     BESIDE_LOUD_FOLD, BESIDE_NEW_KINDS, BESIDE_NEW_SYSTEMS,
                                                      BESIDE_NEW_LINK, BESIDE_LATE_LINK, BESIDE_OLD_LINK,  BESIDE_FEWER_KINDS,
                                                      BESIDE_FEWER_SYSTEMS};

bool beside_play(const uint8_t *bytes, size_t count) {
    if (count == 0) return true;
    if (!beside_start(CHANGES[bytes[0] % BESIDE_CHANGES]) || beside_begin() != EVHOST_OK) return false;
    for (size_t index = 1; index < count; index++) {
        if (!play_step(bytes[index], index)) return false;
    }
    return beside_switch_is_a_start();
}

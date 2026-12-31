#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/clubd/clubd_states.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/rt/evdecl/evdecl.h"

typedef struct states_walk {
    const evplan *plan;
    clubd_status_sink sink;
    uint32_t total;
    uint32_t fixed;
} states_walk;

typedef struct states_one {
    const evplan_instance *instance;
    const ev_selector *declared;
    uint16_t selector;
} states_one;

static char states_line[CLUBD_STATUS_LINE_BYTES];

static void put_name(core_buf_t *text, const states_walk *walk, const states_one *one) {
    const ev_system *system = walk->plan->application->systems[one->instance->system];
    clubd_put_word(text, "system=");
    clubd_put_word(text, system->name);
    clubd_put_word(text, " name=");
    if (one->instance->subsystem != EVPLAN_NONE) {
        clubd_put_word(text, system->subsystems[one->instance->subsystem].name);
        core_buf_put_char(text, '/');
    }
    clubd_put_word(text, one->declared->name);
}

static const uint32_t STATES_NIBBLE_SHIFT = 4u;
static const uint32_t STATES_NIBBLE_MASK = 15u;

static void put_hash(core_buf_t *text, const uint8_t *hash) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < SHA256_BYTES; index++) {
        core_buf_put_char(text, digits[hash[index] >> STATES_NIBBLE_SHIFT]);
        core_buf_put_char(text, digits[hash[index] & STATES_NIBBLE_MASK]);
    }
}

static bool say_unreadable(const states_walk *walk, const states_one *one) {
    core_buf_t text;
    CORE_BUF_START(&text, states_line);
    clubd_put_word(&text, "clubd states: cannot read the state ");
    put_name(&text, walk, one);
    clubd_say_error(walk->sink, &text);
    return false;
}

static bool say_hashed(states_walk *walk, const states_one *one, const uint8_t *hash) {
    core_buf_t text;
    if (!core_buf_init(&text, states_line, sizeof states_line)) return false;
    clubd_put_word(&text, "state ");
    put_name(&text, walk, one);
    clubd_put_word(&text, " bytes=");
    core_buf_put_u64(&text, one->declared->bytes);
    clubd_put_word(&text, hash == NULL ? " fixed" : " sha256=");
    if (hash != NULL) put_hash(&text, hash);
    walk->total++;
    walk->fixed += hash == NULL ? 1u : 0u;
    return clubd_say_text(walk->sink, &text);
}

static bool say_state(states_walk *walk, const states_one *one) {
    uint8_t hash[SHA256_BYTES];
    uint32_t bytes = 0;
    const void *state = evplan_state(walk->plan, one->instance->system, one->selector, &bytes);
    bool fixed = one->declared->fold_count == 0;
    if (state == NULL || bytes == 0 || bytes != one->declared->bytes) return say_unreadable(walk, one);
    if (!fixed && !sha256_of(state, bytes, hash)) return say_unreadable(walk, one);
    return say_hashed(walk, one, fixed ? NULL : hash);
}

static bool say_instance(states_walk *walk, const evplan_instance *instance) {
    states_one one = {.instance = instance};
    if (instance == NULL || instance->module == NULL) return false;
    one.selector = instance->first_selector;
    for (uint16_t position = 0; position < instance->module->selector_count; position++) {
        one.declared = &instance->module->selectors[position];
        if (!say_state(walk, &one)) return false;
        one.selector++;
    }
    return true;
}

static bool say_total(const states_walk *walk) {
    core_buf_t text;
    if (!core_buf_init(&text, states_line, sizeof states_line)) return false;
    clubd_put_word(&text, "states total=");
    core_buf_put_u64(&text, walk->total);
    clubd_put_word(&text, " hashed=");
    core_buf_put_u64(&text, walk->total - walk->fixed);
    clubd_put_word(&text, " fixed=");
    core_buf_put_u64(&text, walk->fixed);
    return clubd_say_text(walk->sink, &text);
}

int32_t clubd_states_say(const evplan *plan, clubd_status_sink sink) {
    states_walk walk = {.plan = plan, .sink = sink};
    if (sink.ops == NULL || sink.ops->line == NULL || evplan_system_count(plan) == 0) return CLUBD_STATUS_FAILED;
    for (uint16_t system = 0; system < evplan_system_count(plan); system++) {
        for (uint16_t number = 0; number < evplan_instance_count(plan, system); number++) {
            if (!say_instance(&walk, evplan_instance_at(plan, system, number))) return CLUBD_STATUS_FAILED;
        }
    }
    return say_total(&walk) ? CLUBD_STATUS_OK : CLUBD_STATUS_FAILED;
}

static int32_t say_unread(clubd_status_sink sink, const evreplay_report *report) {
    core_buf_t text;
    CORE_BUF_START(&text, states_line);
    clubd_put_word(&text, "clubd states: cannot read the event file: replay result ");
    core_buf_put_u64(&text, (uint64_t)report->result);
    clubd_put_word(&text, " system ");
    core_buf_put_u64(&text, report->system);
    clubd_put_word(&text, " step ");
    core_buf_put_u64(&text, report->step_seq);
    clubd_put_word(&text, " offset ");
    core_buf_put_u64(&text, report->offset);
    clubd_say_error(sink, &text);
    return CLUBD_STATUS_FAILED;
}

int32_t clubd_states_print(ports_kfs_t files, clubd_status_sink sink, evreplay_report *report) {
    const evreplay *replay;
    if (sink.ops == NULL || sink.ops->line == NULL || report == NULL || files.ops == NULL) return CLUBD_STATUS_FAILED;
    replay = clubd_replay_run(files, report);
    if (replay == NULL) return say_unread(sink, report);
    if (report->skipped != 0) {
        clubd_say_newer(sink, "clubd states", report);
        return CLUBD_STATUS_FAILED;
    }
    if (report->torn_bytes != 0) {
        return clubd_say_failed(sink, "clubd states: the event file has a torn end, bytes: ", report->torn_bytes);
    }
    return clubd_say_replay(sink, report) ? clubd_states_say(&replay->plan, sink) : CLUBD_STATUS_FAILED;
}

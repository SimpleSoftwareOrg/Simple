#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/clubd_states.h"
#include "apps/club/clubd/tests/kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"

enum {
    LINES_MAX = 256,
    LINE_BYTES = 192,
    NAME_BYTES = 96,
    FILE_ROOM = 8388608,
    STATE_ROOM = 33554432,
    TORN_BYTES = 5,
    GAP_MAX = 8,
    DECLARED_TABLES = 23,
    FIXED_STATES = 24
};

typedef struct lines {
    char text[LINES_MAX][LINE_BYTES];
    uint32_t count;
    uint32_t errors;
} lines;

typedef struct range {
    uintptr_t low;
    uintptr_t high;
} range;

typedef bool (*visit_fn)(const evplan_instance *instance, const ev_selector *declared);

static const char FIXED_NAME[] = "declare.table";
static const char PRESS_NAME[] = "press.settings";
static const char FIXED_END[] = " fixed";

static lines said;
static lines earlier;
static lines served;
static range program;
static uint32_t visited;
static uint32_t line_limit;
static unsigned char file_bytes[FILE_ROOM];
static bool covered[STATE_ROOM];

static bool collect(void *context, core_str_t text) {
    (void)context;
    if (said.count >= line_limit || text.len >= LINE_BYTES) return false;
    memcpy(said.text[said.count], text.ptr, text.len);
    said.text[said.count][text.len] = '\0';
    said.count++;
    return true;
}

static void collect_line(void *context, clubd_line *line) {
    line->lost = !collect(context, line->text);
    if (line->error && !line->lost) said.errors++;
}

static const clubd_status_sink_ops collect_sink_ops = {collect_line};

static clubd_status_sink fresh_sink(void) {
    memset(&said, 0, sizeof said);
    line_limit = LINES_MAX;
    return (clubd_status_sink){NULL, &collect_sink_ops};
}

static ports_kfs_t data_files(void) {
    return hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA);
}

static int32_t run_states(void) {
    evreplay_report report;
    return clubd_states_print(data_files(), fresh_sink(), &report);
}

static bool said_only(const char *start) {
    return said.count == 1 && said.errors == 1 && strncmp(said.text[0], start, strlen(start)) == 0;
}

static void put_hash(char *text, const uint8_t *hash) {
    for (uint32_t index = 0; index < SHA256_BYTES; index++) snprintf(text + 2u * index, 3, "%02x", hash[index]);
}

static bool serve_state(uint16_t system, const char *qualified, const ev_selector *declared) {
    char digits[2u * SHA256_BYTES + 1u];
    uint8_t hash[SHA256_BYTES];
    uint32_t bytes = 0;
    const void *state = hostsim_state(&clubd_kit_sim, system, qualified, &bytes);
    const char *owner = club_application.systems[system]->name;
    if (state == NULL || bytes != declared->bytes || served.count >= LINES_MAX) return false;
    if (strcmp(declared->name, FIXED_NAME) == 0 || strcmp(declared->name, PRESS_NAME) == 0) return true;
    if (!sha256_of(state, bytes, hash)) return false;
    put_hash(digits, hash);
    snprintf(served.text[served.count], LINE_BYTES, "state system=%s name=%s bytes=%u sha256=%s", owner, qualified,
             (unsigned)bytes, digits);
    served.count++;
    return true;
}

static bool serve_module(uint16_t system, const char *subsystem, const ev_module *module) {
    char qualified[NAME_BYTES];
    for (uint16_t position = 0; position < module->selector_count; position++) {
        const ev_selector *declared = &module->selectors[position];
        snprintf(qualified, sizeof qualified, "%s%s%s", subsystem, subsystem[0] == '\0' ? "" : "/", declared->name);
        if (!serve_state(system, qualified, declared)) return false;
    }
    return true;
}

static bool serve_system(uint16_t number) {
    const ev_system *system = club_application.systems[number];
    bool good = true;
    for (uint16_t shared = 0; shared < system->shared_count; shared++) {
        good = good && serve_module(number, "", system->shared[shared].module);
    }
    for (uint16_t part = 0; part < system->subsystem_count; part++) {
        const ev_subsystem *subsystem = &system->subsystems[part];
        for (uint16_t instance = 0; instance < subsystem->instance_count; instance++) {
            good = good && serve_module(number, subsystem->name, subsystem->instances[instance].module);
        }
    }
    return good;
}

static bool serve_and_stop(void) {
    bool good = clubd_kit_serving() && kit_declared();
    memset(&served, 0, sizeof served);
    for (uint16_t system = 0; system < club_application.system_count; system++) good = good && serve_system(system);
    return good && clubd_kit_stopped();
}

static uint32_t times_said(const char *line) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < said.count; index++) count += strcmp(said.text[index], line) == 0 ? 1u : 0u;
    return count;
}

static uint32_t lines_with(const char *text) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < said.count; index++) count += strstr(said.text[index], text) != NULL ? 1u : 0u;
    return count;
}

static void t_prints_every_declared_state_as_the_server_held_it(ctest_t *test) {
    char total[LINE_BYTES];
    CHECK(test, serve_and_stop());
    CHECK_EQ_I64(test, run_states(), CLUBD_STATUS_OK);
    CHECK_EQ_U64(test, said.errors, 0);
    CHECK(test, strncmp(said.text[0], "replay records=", 15) == 0);
    CHECK(test, served.count > 100);
    for (uint32_t index = 0; index < served.count; index++) CHECK_EQ_U64(test, times_said(served.text[index]), 1);
    CHECK_EQ_U64(test, said.count, served.count + FIXED_STATES + 2u);
    snprintf(total, sizeof total, "states total=%u hashed=%u fixed=%u", (unsigned)(served.count + FIXED_STATES),
             (unsigned)served.count, (unsigned)FIXED_STATES);
    CHECK_EQ_STR(test, said.text[said.count - 1u], total);
}

static uint32_t fixed_tables(void) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < said.count; index++) {
        size_t length = strlen(said.text[index]);
        size_t end = sizeof FIXED_END - 1u;
        bool fixed = length > end && strcmp(said.text[index] + length - end, FIXED_END) == 0;
        if (fixed && strstr(said.text[index], FIXED_NAME) != NULL) count++;
    }
    return count;
}

static void t_only_the_declared_tables_and_the_press_settings_are_fixed(ctest_t *test) {
    CHECK(test, serve_and_stop());
    CHECK_EQ_I64(test, run_states(), CLUBD_STATUS_OK);
    CHECK_EQ_U64(test, fixed_tables(), DECLARED_TABLES);
    CHECK_EQ_U64(test, lines_with(FIXED_NAME), DECLARED_TABLES);
    CHECK_EQ_U64(test, lines_with(PRESS_NAME), 1);
    CHECK_EQ_U64(test, lines_with("name=mcp/press.settings bytes=3088 fixed"), 1);
    CHECK_EQ_U64(test, lines_with(FIXED_END), FIXED_STATES + 1u);
}

static void fill_memory(int byte) {
    memset(club_host.memory.bytes, byte, club_host.memory.size);
    memset(club_host.scratch, byte, club_host.scratch_bytes);
}

static void t_the_working_memory_never_changes_a_hash(ctest_t *test) {
    CHECK(test, serve_and_stop());
    fill_memory(0);
    CHECK_EQ_I64(test, run_states(), CLUBD_STATUS_OK);
    earlier = said;
    fill_memory(0xA5);
    CHECK_EQ_I64(test, run_states(), CLUBD_STATUS_OK);
    CHECK_EQ_U64(test, said.count, earlier.count);
    CHECK(test, memcmp(&said, &earlier, sizeof said) == 0);
}

static bool visit_instance(const evplan_instance *instance, visit_fn visit) {
    for (uint16_t position = 0; position < instance->module->selector_count; position++) {
        if (!visit(instance, &instance->module->selectors[position])) return false;
    }
    return true;
}

static bool visit_all(const evplan *plan, visit_fn visit) {
    for (uint16_t system = 0; system < evplan_system_count(plan); system++) {
        for (uint16_t number = 0; number < evplan_instance_count(plan, system); number++) {
            if (!visit_instance(evplan_instance_at(plan, system, number), visit)) return false;
        }
    }
    return true;
}

static void widen(const void *start, size_t bytes) {
    uintptr_t low = (uintptr_t)start;
    if (program.low == 0 || low < program.low) program.low = low;
    if (low + bytes > program.high) program.high = low + bytes;
}

static bool widen_by(const evplan_instance *instance, const ev_selector *declared) {
    widen(instance->state, instance->module->state_bytes);
    widen(instance->module, sizeof *instance->module);
    widen(declared->name, 1);
    return true;
}

static bool has_address(const evplan_instance *instance, const ev_selector *declared) {
    const unsigned char *state = (const unsigned char *)instance->state + declared->offset;
    uintptr_t word;
    for (uint32_t place = 0; place + sizeof word <= declared->bytes; place += (uint32_t)sizeof word) {
        memcpy(&word, state + place, sizeof word);
        if (word >= program.low && word < program.high) return true;
    }
    return false;
}

static bool address_only_if_fixed(const evplan_instance *instance, const ev_selector *declared) {
    if (has_address(instance, declared)) {
        visited++;
        return declared->fold_count == 0;
    }
    return declared->fold_count > 0 || strcmp(declared->name, PRESS_NAME) == 0;
}

static void t_no_hashed_state_holds_a_memory_address(ctest_t *test) {
    evreplay_report report;
    const evreplay *replay;
    CHECK(test, serve_and_stop());
    replay = clubd_replay_run(data_files(), &report);
    CHECK(test, replay != NULL);
    memset(&program, 0, sizeof program);
    visited = 0;
    widen(club_host.memory.bytes, club_host.memory.size);
    widen(club_host.scratch, club_host.scratch_bytes);
    CHECK(test, visit_all(&replay->plan, widen_by));
    CHECK(test, visit_all(&replay->plan, address_only_if_fixed));
    CHECK_EQ_U64(test, visited, DECLARED_TABLES);
}

static bool all_declared(const evplan_instance *instance) {
    const ev_module *module = instance->module;
    uint32_t gap = 0;
    if (module->state_bytes > STATE_ROOM) return false;
    memset(covered, 0, module->state_bytes);
    for (uint16_t position = 0; position < module->selector_count; position++) {
        memset(covered + module->selectors[position].offset, 1, module->selectors[position].bytes);
    }
    for (uint32_t place = 0; place < module->state_bytes; place++) {
        gap = covered[place] ? 0 : gap + 1u;
        if (gap >= GAP_MAX || (gap > 0 && ((const unsigned char *)instance->state)[place] != 0)) return false;
    }
    return true;
}

static void t_no_module_keeps_anything_outside_its_declared_states(ctest_t *test) {
    evreplay_report report;
    const evreplay *replay;
    CHECK(test, serve_and_stop());
    replay = clubd_replay_run(data_files(), &report);
    CHECK(test, replay != NULL);
    for (uint16_t system = 0; system < evplan_system_count(&replay->plan); system++) {
        for (uint16_t number = 0; number < evplan_instance_count(&replay->plan, system); number++) {
            CHECK(test, all_declared(evplan_instance_at(&replay->plan, system, number)));
        }
    }
}

static void t_an_unreadable_state_is_named(ctest_t *test) {
    evreplay_report report;
    const evreplay *replay;
    evplan_instance *instance;
    void *state;
    char expected[LINE_BYTES];
    CHECK(test, serve_and_stop());
    replay = clubd_replay_run(data_files(), &report);
    CHECK(test, replay != NULL);
    instance = evplan_instance_at(&replay->plan, CLUB_OUTSIDE, 0);
    CHECK(test, instance != NULL && instance->module->selector_count > 0);
    state = instance->state;
    instance->state = NULL;
    CHECK_EQ_I64(test, clubd_states_say(&replay->plan, fresh_sink()), CLUBD_STATUS_FAILED);
    instance->state = state;
    snprintf(expected, sizeof expected, "clubd states: cannot read the state system=%s name=",
             club_application.systems[CLUB_OUTSIDE]->name);
    CHECK_EQ_U64(test, said.errors, 1);
    CHECK(test, strncmp(said.text[said.count - 1u], expected, strlen(expected)) == 0);
    CHECK(test, strstr(said.text[said.count - 1u], instance->module->selectors[0].name) != NULL);
    CHECK_EQ_U64(test, lines_with("states total="), 0);
}

static void t_a_torn_end_is_a_failure_and_kept(ctest_t *test) {
    static const char torn[TORN_BYTES] = {1, 2, 3, 4, 5};
    core_str_t name = core_str_from_cstr("events.raw");
    ports_kfs_t files;
    size_t before = 0;
    size_t after = 0;
    CHECK(test, serve_and_stop());
    files = data_files();
    CHECK(test, files.ops->append_sync(files.ctx, name, torn, sizeof torn) == PORTS_KFS_OK);
    CHECK(test, files.ops->read_all(files.ctx, name, (ports_room_t){file_bytes, FILE_ROOM}, &before) == PORTS_KFS_OK);
    CHECK_EQ_I64(test, run_states(), CLUBD_STATUS_FAILED);
    CHECK(test, said_only("clubd states: the event file has a torn end, bytes: 5"));
    CHECK(test, files.ops->read_all(files.ctx, name, (ports_room_t){file_bytes, FILE_ROOM}, &after) == PORTS_KFS_OK);
    CHECK_EQ_U64(test, after, before);
}

static void t_a_failed_replay_is_a_failure(ctest_t *test) {
    core_str_t name = core_str_from_cstr("events.raw");
    ports_kfs_t files;
    size_t size = 0;
    CHECK(test, serve_and_stop());
    files = data_files();
    CHECK(test, files.ops->read_all(files.ctx, name, (ports_room_t){file_bytes, FILE_ROOM}, &size) == PORTS_KFS_OK);
    CHECK(test, size > 0);
    file_bytes[size / 2u] ^= 1u;
    CHECK(test, files.ops->replace(files.ctx, name, (ports_bytes_t){file_bytes, size}, 0600) == PORTS_KFS_OK);
    CHECK_EQ_I64(test, run_states(), CLUBD_STATUS_FAILED);
    CHECK(test, said_only("clubd states: cannot read the event file: replay result "));
}

static void t_a_missing_event_file_is_a_failure_and_not_made(ctest_t *test) {
    CHECK(test, kit_ready(NULL));
    CHECK_EQ_I64(test, run_states(), CLUBD_STATUS_FAILED);
    CHECK(test, said_only("clubd states: cannot read the event file: replay result "));
    CHECK(test, !kit_data_has("events.raw"));
}

static void t_output_that_stops_is_a_failure(ctest_t *test) {
    evreplay_report report;
    clubd_status_sink sink = fresh_sink();
    CHECK(test, serve_and_stop());
    line_limit = served.count + FIXED_STATES + 1u;
    CHECK_EQ_I64(test, clubd_states_print(data_files(), sink, &report), CLUBD_STATUS_FAILED);
    CHECK_EQ_U64(test, said.count, line_limit);
    CHECK_EQ_U64(test, lines_with("states total="), 0);
}

CTEST_SUITE("clubd_states", {"prints_every_declared_state_as_the_server_held_it", t_prints_every_declared_state_as_the_server_held_it},
            {"only_the_declared_tables_and_the_press_settings_are_fixed", t_only_the_declared_tables_and_the_press_settings_are_fixed},
            {"the_working_memory_never_changes_a_hash", t_the_working_memory_never_changes_a_hash},
            {"no_hashed_state_holds_a_memory_address", t_no_hashed_state_holds_a_memory_address},
            {"no_module_keeps_anything_outside_its_declared_states", t_no_module_keeps_anything_outside_its_declared_states},
            {"an_unreadable_state_is_named", t_an_unreadable_state_is_named},
            {"a_torn_end_is_a_failure_and_kept", t_a_torn_end_is_a_failure_and_kept},
            {"a_failed_replay_is_a_failure", t_a_failed_replay_is_a_failure},
            {"a_missing_event_file_is_a_failure_and_not_made", t_a_missing_event_file_is_a_failure_and_not_made},
            {"output_that_stops_is_a_failure", t_output_that_stops_is_a_failure})

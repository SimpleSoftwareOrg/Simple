#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/pagewatch/clubd_pagewatch.h"
#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/tests/till_kit.h"
#include "ctest/ctest.h"
#include "lib/base/core/bytes.h"
#include "lib/base/core/narrow.h"
#include "lib/base/ports/ports.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evfollow/evfollow.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/money/money/catalog/money_catalog.h"

enum {
    FOLLOW_OWNER_PERSON = 1,
    FOLLOW_OFF_SYSTEM_ON = 1u << CLUBD_PLAN_SYSTEM_ON,
    FOLLOW_START_S = 1800075000,
    FOLLOW_IDLE_POLLS = 10,
    FOLLOW_K_EVENTS = 3,
    FOLLOW_SCALE_FACTOR = 20,
    FOLLOW_BATCH_EVENTS = 8,
    FOLLOW_MAX_BATCHES = 4000,
    FOLLOW_FLIP_OFFSET = 20,
    FOLLOW_SEQ_JUMP = 5,
    FOLLOW_IDLE_PRESS = 1u,
    FOLLOW_BAD_PLACE_STEP = 8,
    FOLLOW_PAGES = 17,
    FOLLOW_BAD_SYSTEM_AT = 8
};

typedef enum follow_fault {
    FAULT_NONE = 0,
    FAULT_TAKEN_BACK,
    FAULT_CORRUPT,
    FAULT_MISSING,
    FAULT_IO,
    FAULT_REFUSED
} follow_fault;

typedef struct follow_probe {
    ports_kfs_t inner;
    uint64_t read_all_calls;
    uint64_t read_at_calls;
    uint64_t bytes_read;
    follow_fault fault;
    uint64_t place_offset;
    uint64_t prev_end;
    bool fault_hit;
} follow_probe;

static const char *const follow_addresses[FOLLOW_PAGES] = {
    "/", "/nights", "/night/2027-01-13", "/shifts", "/bar", "/bar/group/10", "/bar/101", "/knowhow",
    "/knowhow/1", "/posts", "/posts/00000000000000000000000000000001", "/menu", "/money",
    "/money/2027-01", "/night/2027-01-13/money", "/night/2027-01-13/sold", "/system"
};

static clubd_pagewatch follow_watch;
static evfollow follow_reader;
static follow_probe follow_port;
static _Alignas(CLUBD_PAGEWATCH_FOLLOW_ALIGN) unsigned char follow_buffer[CLUBD_PAGEWATCH_FOLLOW_BUFFER_BYTES];
static int64_t follow_now;
static int64_t follow_tick_s;
static keycard_ask follow_keys;

static void probe_reset(follow_probe *probe) {
    probe->read_all_calls = 0;
    probe->read_at_calls = 0;
    probe->bytes_read = 0;
    probe->fault_hit = false;
}

static bool probe_covers(uint64_t offset, size_t got, uint64_t target) {
    return target >= offset && target < offset + got;
}

static void probe_corrupt_refused(follow_probe *probe, uint64_t offset, unsigned char *bytes, size_t got) {
    uint64_t record_at = probe->place_offset;
    uint64_t system_at = record_at + FOLLOW_BAD_SYSTEM_AT;
    if (!probe_covers(offset, got, system_at + 1u)) return;
    if (!probe_covers(offset, got, record_at)) return;
    uint32_t rel = 0;
    if (!core_narrow_u32(record_at - offset, &rel)) return;
    uint32_t size = core_load_le32(bytes + rel + RAWFILE_SIZE_AT);
    if (size < RAWFILE_FRAME_BYTES || rel + size > got) return;
    uint64_t seq_at = record_at + RAWFILE_EVENT_HEAD_AT + RAWFILE_HEAD_SEQ_AT;
    if (probe_covers(offset, got, seq_at + sizeof(uint64_t))) {
        uint64_t old_seq = core_load_le64(bytes + (seq_at - offset));
        core_store_le64(bytes + (seq_at - offset), old_seq + FOLLOW_SEQ_JUMP);
        probe->fault_hit = rawfile_seal(bytes + rel, size);
    }
}

static void probe_apply_fault(follow_probe *probe, uint64_t offset, void *buf, size_t got) {
    unsigned char *bytes = buf;
    if (bytes == NULL || got == 0) return;
    if (probe->fault == FAULT_TAKEN_BACK && probe->prev_end > RAWFILE_COMMIT_BYTES) {
        uint64_t target = probe->prev_end - RAWFILE_COMMIT_BYTES - 1u;
        if (probe_covers(offset, got, target)) {
            bytes[target - offset] ^= 0xFFu;
            probe->fault_hit = true;
        }
    } else if (probe->fault == FAULT_CORRUPT) {
        uint64_t target = probe->place_offset + FOLLOW_FLIP_OFFSET;
        if (probe_covers(offset, got, target)) {
            bytes[target - offset] ^= 0xFFu;
            probe->fault_hit = true;
        }
    } else if (probe->fault == FAULT_REFUSED) {
        probe_corrupt_refused(probe, offset, bytes, got);
    }
}

static ports_kfs_err_t probe_read_all(void *ctx, core_str_t name, void *buf, size_t cap, size_t *out_bytes) {
    follow_probe *probe = ctx;
    probe->read_all_calls += 1u;
    if (probe->fault == FAULT_MISSING) {
        probe->fault_hit = true;
        return PORTS_KFS_E_NOT_FOUND;
    }
    ports_kfs_err_t result = probe->inner.ops->read_all(probe->inner.ctx, name, buf, cap, out_bytes);
    if (buf != NULL && out_bytes != NULL) probe->bytes_read += *out_bytes;
    return result;
}

static ports_kfs_err_t probe_read_at(void *ctx, core_str_t name, uint64_t offset, void *buf, size_t cap, size_t *out_bytes) {
    follow_probe *probe = ctx;
    probe->read_at_calls += 1u;
    if (probe->fault == FAULT_IO) {
        probe->fault_hit = true;
        return PORTS_KFS_E_IO;
    }
    ports_kfs_err_t result = probe->inner.ops->read_at(probe->inner.ctx, name, offset, buf, cap, out_bytes);
    if (result == PORTS_KFS_OK && out_bytes != NULL) {
        probe->bytes_read += *out_bytes;
        probe_apply_fault(probe, offset, buf, *out_bytes);
    }
    return result;
}

static const ports_kfs_ops_t probe_ops = {
    .read_all = probe_read_all,
    .read_at = probe_read_at,
};

static ports_kfs_t probe_kfs(void) {
    return (ports_kfs_t){.ops = &probe_ops, .ctx = &follow_port};
}

static clubd_pagewatch_world follow_world(uint64_t press_bits) {
    return (clubd_pagewatch_world){.host = &clubd_kit_sim.memory.host, .follower = &follow_reader,
                                   .plan = clubd_plan_held(), .ports = &clubd_kit_sim.memory.pages.ports,
                                   .keys = &follow_keys, .now_utc = follow_now,
                                   .off_bits = FOLLOW_OFF_SYSTEM_ON, .press_bits = press_bits, .has_keys = true};
}

static bool follow_open(const evfollow_place *from) {
    const evfollow_args args = {.files = probe_kfs(), .name = core_str_from_cstr("events.raw"),
                                .buffer = follow_buffer, .buffer_bytes = sizeof follow_buffer, .from = from};
    return evfollow_open(&follow_reader, &args) == EVFOLLOW_OK;
}

static bool follow_setup_empty(void) {
    follow_now = FOLLOW_START_S;
    follow_tick_s = FOLLOW_START_S;
    follow_keys = (keycard_ask){.linked = true, .state = KEYCARD_OPEN, .late_limit_s = 60,
                                .entries = {"telegram-bot-token-test"}, .held = {KEYCARD_HELD_THERE}};
    if (!page_kit_start("PAGE_BLOCKS=on\nPAGE_OFF=system-on\n")) return false;
    follow_port = (follow_probe){.inner = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA)};
    if (!follow_open(NULL)) return false;
    const clubd_pagewatch_world world = follow_world(0);
    return clubd_pagewatch_init(&follow_watch, &world);
}

static bool follow_setup(void) {
    follow_now = FOLLOW_START_S;
    follow_tick_s = FOLLOW_START_S;
    follow_keys = (keycard_ask){.linked = true, .state = KEYCARD_OPEN, .late_limit_s = 60,
                                .entries = {"telegram-bot-token-test"}, .held = {KEYCARD_HELD_THERE}};
    if (!till_kit_club("PAGE_BLOCKS=on\nPAGE_OFF=system-on\n")) return false;
    follow_port = (follow_probe){.inner = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA)};
    if (!follow_open(NULL)) return false;
    const clubd_pagewatch_world world = follow_world(0);
    return clubd_pagewatch_init(&follow_watch, &world);
}

static bool follow_push_ticks(uint32_t count) {
    evhost *host = &clubd_kit_sim.memory.host;
    uint64_t before = evhost_next_seq(host, CLUB_MONEY);
    clock_tick tick = {0};
    evhost_input input = {.system = CLUB_MONEY, .kind = MONEY_CLOCK_TICK, .len = sizeof tick, .payload = &tick};
    evhost_ran ran = {0};
    for (uint32_t index = 0; index < count; index++) {
        follow_tick_s += 1;
        tick.at_s = (uint32_t)follow_tick_s;
        tick.asked_s = (uint32_t)follow_tick_s;
        if (evhost_push(host, &input) != EVHOST_OK) return false;
    }
    return evhost_run(host, &ran) == EVHOST_OK && evhost_next_seq(host, CLUB_MONEY) >= before + count;
}

static bool follow_push_k_groups(uint32_t groups) {
    for (uint32_t index = 0; index < groups; index++) {
        if (!follow_push_ticks(1u)) return false;
    }
    return true;
}

static uint64_t follow_total_events(void) {
    const evhost *host = &clubd_kit_sim.memory.host;
    uint64_t total = 0;
    for (uint16_t system = 0; system < CLUB_SYSTEMS; system++) {
        uint64_t next = evhost_next_seq(host, system);
        if (next > 1u) total += next - 1u;
    }
    return total;
}

static bool follow_find_clock_kind(const evhost *host, uint16_t system, uint16_t *out_kind) {
    const evplan_system *layout = &host->plan.systems[system];
    for (uint16_t scope = 0; scope < EV_SCOPE_COUNT; scope++) {
        for (uint16_t index = 0; index < layout->scope_entries[scope]; index++) {
            uint16_t kind = core_at_most_u16((uint32_t)scope * EV_SCOPE_KINDS + index, UINT16_MAX);
            const evplan_kind *row = evplan_kind_of(&host->plan, system, kind);
            if (row != NULL && row->entry != NULL && strcmp(row->entry->name, "clock.tick") == 0) {
                *out_kind = kind;
                return true;
            }
        }
    }
    return false;
}

static bool follow_push_batch_all(const uint16_t kinds[CLUB_SYSTEMS], const bool has_kind[CLUB_SYSTEMS]) {
    evhost *host = &clubd_kit_sim.memory.host;
    clock_tick tick = {0};
    evhost_ran ran = {0};
    uint32_t pushed = 0;
    follow_tick_s += 1;
    tick.at_s = (uint32_t)follow_tick_s;
    tick.asked_s = (uint32_t)follow_tick_s;
    for (uint16_t system = 0; system < CLUB_SYSTEMS; system++) {
        if (!has_kind[system]) continue;
        evhost_input input = {.system = system, .kind = kinds[system], .len = sizeof tick, .payload = &tick};
        for (uint32_t slot = 0; slot < FOLLOW_BATCH_EVENTS; slot++) {
            if (evhost_push(host, &input) != EVHOST_OK) break;
            pushed += 1u;
        }
    }
    return pushed > 0 && evhost_run(host, &ran) == EVHOST_OK;
}

static bool follow_grow_log(uint64_t min_events, uint64_t min_bytes) {
    uint16_t kinds[CLUB_SYSTEMS] = {0};
    bool has_kind[CLUB_SYSTEMS] = {false};
    for (uint16_t system = 0; system < CLUB_SYSTEMS; system++) {
        has_kind[system] = follow_find_clock_kind(&clubd_kit_sim.memory.host, system, &kinds[system]);
    }
    for (uint32_t batch = 0; batch < FOLLOW_MAX_BATCHES; batch++) {
        uint64_t events = follow_total_events();
        uint64_t size = evhost_synced_end(&clubd_kit_sim.memory.host);
        if (events >= min_events && size >= min_bytes) return true;
        if (!follow_push_batch_all(kinds, has_kind)) return false;
    }
    return false;
}

static void check_all_pages_changed(ctest_t *test, uint64_t since) {
    for (size_t index = 0; index < FOLLOW_PAGES; index++) {
        clubd_pagewatch_ask ask = {.host = &clubd_kit_sim.memory.host,
                                   .ports = &clubd_kit_sim.memory.pages.ports,
                                   .address = core_str_from_cstr(follow_addresses[index]),
                                   .since = since, .now_utc = follow_now, .person = FOLLOW_OWNER_PERSON};
        CHECK_EQ_U64(test, clubd_pagewatch_state(&follow_watch, &ask), CLUBD_PAGEWATCH_CHANGED);
    }
}

static void check_idle_zero_reads(ctest_t *test) {
    const clubd_pagewatch_world world = follow_world(0);
    probe_reset(&follow_port);
    for (uint32_t poll = 0; poll < FOLLOW_IDLE_POLLS; poll++) {
        CHECK(test, clubd_pagewatch_sync(&follow_watch, &world));
    }
    CHECK_EQ_U64(test, follow_port.read_all_calls, 0);
    CHECK_EQ_U64(test, follow_port.read_at_calls, 0);
    CHECK_EQ_U64(test, follow_port.bytes_read, 0);
}

static void t_idle_sync_reads_no_file(ctest_t *test) {
    uint64_t since;
    clubd_pagewatch_world config_world;
    CHECK(test, follow_setup());
    since = clubd_pagewatch_now(&follow_watch);
    CHECK(test, since != 0);
    check_idle_zero_reads(test);
    config_world = follow_world(FOLLOW_IDLE_PRESS);
    probe_reset(&follow_port);
    CHECK(test, clubd_pagewatch_sync(&follow_watch, &config_world));
    CHECK_EQ_U64(test, follow_port.read_all_calls, 0);
    CHECK_EQ_U64(test, follow_port.read_at_calls, 0);
    CHECK_EQ_U64(test, follow_port.bytes_read, 0);
    check_all_pages_changed(test, since);
}

static bool follow_settle_one_tick(void) {
    const clubd_pagewatch_world world = follow_world(0);
    return follow_push_ticks(1u) && clubd_pagewatch_sync(&follow_watch, &world);
}

typedef struct follow_sample {
    uint64_t events;
    uint64_t size;
    uint64_t bytes;
    uint64_t reads;
} follow_sample;

static void follow_measure_k(ctest_t *test, follow_sample *sample) {
    const clubd_pagewatch_world world = follow_world(0);
    CHECK(test, follow_settle_one_tick());
    sample->events = follow_total_events();
    sample->size = evhost_synced_end(&clubd_kit_sim.memory.host);
    check_idle_zero_reads(test);
    CHECK(test, follow_push_k_groups(FOLLOW_K_EVENTS));
    probe_reset(&follow_port);
    CHECK(test, clubd_pagewatch_sync(&follow_watch, &world));
    sample->bytes = follow_port.bytes_read;
    sample->reads = follow_port.read_at_calls;
    CHECK(test, sample->bytes > 0 && sample->reads > 0);
}

static void t_sync_bytes_depend_on_k_not_n(ctest_t *test) {
    follow_sample small = {0};
    follow_sample large = {0};
    CHECK(test, follow_setup_empty());
    follow_measure_k(test, &small);
    CHECK(test, follow_grow_log(small.events * FOLLOW_SCALE_FACTOR, 0));
    follow_measure_k(test, &large);
    fprintf(stderr, "pagewatch follow scale: n_small=%llu size_small=%llu bytes_small=%llu n_large=%llu size_large=%llu bytes_large=%llu\n",
            (unsigned long long)small.events, (unsigned long long)small.size, (unsigned long long)small.bytes,
            (unsigned long long)large.events, (unsigned long long)large.size, (unsigned long long)large.bytes);
    CHECK(test, large.events >= small.events * FOLLOW_SCALE_FACTOR);
    CHECK(test, large.size > small.size);
    CHECK_EQ_U64(test, large.bytes, small.bytes);
    CHECK_EQ_U64(test, large.reads, small.reads);
    CHECK(test, large.bytes * FOLLOW_SCALE_FACTOR < large.size);
}

static void check_fault_triggered(ctest_t *test, follow_fault fault, uint64_t before) {
    const clubd_pagewatch_world world = follow_world(0);
    follow_port.fault = fault;
    CHECK(test, follow_push_ticks(1u));
    CHECK(test, !clubd_pagewatch_sync(&follow_watch, &world));
    CHECK(test, follow_port.fault_hit);
    CHECK_EQ_U64(test, evfollow_is_open(&follow_reader), fault != FAULT_REFUSED);
    CHECK_EQ_U64(test, clubd_pagewatch_now(&follow_watch), 0);
    check_all_pages_changed(test, before);
}

static void check_fault_and_recovery(ctest_t *test, follow_fault fault, bool reopen_start) {
    const clubd_pagewatch_world world = follow_world(0);
    uint64_t before = clubd_pagewatch_now(&follow_watch);
    evfollow_place place = evfollow_at(&follow_reader);
    follow_port.place_offset = place.offset;
    follow_port.prev_end = place.offset;
    probe_reset(&follow_port);
    check_fault_triggered(test, fault, before);
    follow_port.fault = FAULT_NONE;
    if (reopen_start) CHECK(test, follow_open(NULL));
    else if (!evfollow_is_open(&follow_reader)) CHECK(test, follow_open(&place));
    CHECK(test, clubd_pagewatch_sync(&follow_watch, &world));
    uint64_t after = clubd_pagewatch_now(&follow_watch);
    CHECK(test, after > before);
    check_all_pages_changed(test, before);
    clubd_pagewatch_ask after_ask = {.host = &clubd_kit_sim.memory.host, .ports = &clubd_kit_sim.memory.pages.ports,
                                     .address = core_str_from_cstr("/bar"), .since = after,
                                     .now_utc = follow_now, .person = FOLLOW_OWNER_PERSON};
    CHECK_EQ_U64(test, clubd_pagewatch_state(&follow_watch, &after_ask), CLUBD_PAGEWATCH_SAME);
}

static void t_follow_errors_unsure_and_recover(ctest_t *test) {
    static const struct {
        follow_fault fault;
        bool reopen_start;
    } cases[] = {
        {FAULT_TAKEN_BACK, true},
        {FAULT_CORRUPT, false},
        {FAULT_MISSING, false},
        {FAULT_IO, false},
        {FAULT_REFUSED, false},
    };
    CHECK(test, follow_setup());
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        check_fault_and_recovery(test, cases[index].fault, cases[index].reopen_start);
        check_idle_zero_reads(test);
    }
}

static void t_follow_bad_place_and_buffer_check(ctest_t *test) {
    clubd_pagewatch_world world;
    evfollow_place bad = {.offset = RAWFILE_HEADER_BYTES + FOLLOW_BAD_PLACE_STEP, .group = 1u, .crc = 0u};
    evfollow_args args;
    uint64_t before;
    uint64_t after;
    CHECK(test, follow_setup());
    world = follow_world(0);
    before = clubd_pagewatch_now(&follow_watch);
    args = (evfollow_args){.files = probe_kfs(), .name = core_str_from_cstr("events.raw"),
                           .buffer = follow_buffer, .buffer_bytes = CLUBD_PAGEWATCH_FOLLOW_BUFFER_BYTES - 1u};
    CHECK_EQ_U64(test, evfollow_open(&follow_reader, &args), EVFOLLOW_ARG);
    args.buffer_bytes = sizeof follow_buffer;
    args.from = &bad;
    CHECK_EQ_U64(test, evfollow_open(&follow_reader, &args), EVFOLLOW_PLACE);
    CHECK(test, !clubd_pagewatch_sync(&follow_watch, &world));
    CHECK_EQ_U64(test, clubd_pagewatch_now(&follow_watch), 0);
    check_all_pages_changed(test, before);
    CHECK(test, follow_open(NULL));
    CHECK(test, clubd_pagewatch_sync(&follow_watch, &world));
    after = clubd_pagewatch_now(&follow_watch);
    CHECK(test, after > before);
    check_idle_zero_reads(test);
}

CTEST_SUITE("clubd_pagewatch_follow",
            {"idle_sync_reads_no_file", t_idle_sync_reads_no_file},
            {"sync_bytes_depend_on_k_not_n", t_sync_bytes_depend_on_k_not_n},
            {"follow_errors_unsure_and_recover", t_follow_errors_unsure_and_recover},
            {"follow_bad_place_and_buffer_check", t_follow_bad_place_and_buffer_check})

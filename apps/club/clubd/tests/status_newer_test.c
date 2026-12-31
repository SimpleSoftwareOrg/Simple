#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/clubd_states.h"
#include "apps/club/clubd/clubd_status.h"
#include "apps/club/clubd/tests/kit.h"
#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"

enum {
    SAID_MAX = 8,
    SAID_BYTES = 192,
    BUFFER_BYTES = 8388608,
    START_AT = 8,
    CATALOG_AT = 80,
    COUNT_AT = 84,
    NOTE_BYTES = 8,
    NEWER_RECORDS = 2
};

typedef struct last_open {
    unsigned char body[RAWFILE_MAX_BODY_BYTES];
    uint32_t bytes;
    uint64_t next_seq;
    uint16_t kind;
} last_open;

static const char NEWER_LINE[] = "clubd status: newer build: 0 systems, 1 catalogs ahead, 2 records skipped";
static const char STATES_LINE[] = "clubd states: newer build: 0 systems, 1 catalogs ahead, 2 records skipped";

static _Alignas(8) unsigned char buffer[BUFFER_BYTES];
static _Alignas(8) unsigned char group[RAWFILE_FIRST_GROUP_MAX];
static char said[SAID_MAX][SAID_BYTES];
static uint32_t said_count;
static uint32_t said_errors;
static last_open last;

static bool collect(void *context, core_str_t text) {
    (void)context;
    if (said_count >= SAID_MAX || text.len >= SAID_BYTES) return false;
    memcpy(said[said_count], text.ptr, text.len);
    said[said_count][text.len] = '\0';
    said_count++;
    return true;
}

static void collect_line(void *context, clubd_line *line) {
    line->lost = !collect(context, line->text);
    if (line->error && !line->lost) said_errors++;
}

static const clubd_status_sink_ops collect_sink_ops = {collect_line};

static void said_nothing(void) {
    memset(said, 0, sizeof said);
    said_count = 0;
    said_errors = 0;
}

static int32_t run_states(evreplay_report *report) {
    said_nothing();
    return clubd_states_print(hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA), (clubd_status_sink){NULL, &collect_sink_ops}, report);
}

static int32_t run_status(evreplay_report *report) {
    said_nothing();
    return clubd_status_print(hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA), (clubd_status_sink){NULL, &collect_sink_ops}, report);
}

static bool keep_last(void *context, const rawfile_record *record) {
    (void)context;
    if (record->type == RAWFILE_OPEN && record->body_bytes <= sizeof last.body) {
        memcpy(last.body, record->body, record->body_bytes);
        last.bytes = record->body_bytes;
    }
    if ((record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED) && record->system == 1) {
        last.next_seq = record->head.seq + 1u;
    }
    return true;
}

static bool open_file(rawfile *file, rawfile_guard *guard) {
    rawfile_opened opened;
    rawfile_open_args args = {.files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA),
                              .name = core_str_from_cstr("events.raw"), .guard = guard,
                              .group_max = club_host.group_bytes, .buffer = buffer, .buffer_bytes = sizeof buffer,
                              .visit = keep_last};
    memset(&last, 0, sizeof last);
    return rawfile_open(file, &args, &opened) == RAWFILE_OK && last.bytes > COUNT_AT && last.next_seq > 0;
}

static bool commit_open(rawfile *file) {
    ev_bytes body = {.bytes = last.body, .len = last.bytes};
    uint16_t scope = last.body[CATALOG_AT];
    uint32_t size;
    last.kind = (uint16_t)(scope * EV_SCOPE_KINDS + last.body[COUNT_AT]);
    last.body[START_AT]++;
    last.body[COUNT_AT]++;
    memset(group, 0, sizeof group);
    size = rawfile_put_body(group, sizeof group, RAWFILE_OPEN, body);
    return size > 0 && rawfile_commit(file, group, size, sizeof group) == RAWFILE_OK;
}

static bool commit_newer(rawfile *file) {
    rawfile_event event = {.system = 1, .head = {.len = NOTE_BYTES, .kind = last.kind, .seq = last.next_seq, .time_us = 7}};
    uint32_t size;
    memset(group, 0, sizeof group);
    size = rawfile_put_event(group, sizeof group, &event);
    last.next_seq++;
    if (size == 0 || !rawfile_seal(group, size)) return false;
    return rawfile_commit(file, group, size, sizeof group) == RAWFILE_OK;
}

static bool newer_file(void) {
    rawfile file;
    rawfile_guard guard = {.poisoned = false};
    bool written;
    if (!clubd_kit_serving() || !kit_declared() || !clubd_kit_stopped() || !open_file(&file, &guard)) return false;
    written = commit_open(&file);
    for (uint32_t index = 0; index < NEWER_RECORDS; index++) written = written && commit_newer(&file);
    rawfile_close(&file);
    return written;
}

static void t_a_newer_log_is_read_and_the_skipped_records_are_said(ctest_t *test) {
    evreplay_report report;
    CHECK(test, newer_file());
    CHECK_EQ_I64(test, run_status(&report), CLUBD_STATUS_OK);
    CHECK_EQ_U64(test, report.skipped, NEWER_RECORDS);
    CHECK_EQ_U64(test, said_count, 6);
    CHECK_EQ_U64(test, said_errors, 1);
    CHECK_EQ_STR(test, said[0], NEWER_LINE);
    CHECK(test, strncmp(said[1], "replay records=", 15) == 0);
    CHECK(test, strstr(said[1], " torn_bytes=0") != NULL);
    CHECK(test, strncmp(said[2], "pull system=pos ", 16) == 0);
    CHECK(test, strncmp(said[5], "pull system=viva ", 17) == 0);
}

static void t_the_states_of_a_newer_log_are_refused(ctest_t *test) {
    evreplay_report report;
    CHECK(test, newer_file());
    CHECK_EQ_I64(test, run_states(&report), CLUBD_STATUS_FAILED);
    CHECK_EQ_U64(test, report.skipped, NEWER_RECORDS);
    CHECK_EQ_U64(test, said_count, 1);
    CHECK_EQ_U64(test, said_errors, 1);
    CHECK_EQ_STR(test, said[0], STATES_LINE);
}

CTEST_SUITE("clubd_status_newer", {"a_newer_log_is_read_and_the_skipped_records_are_said",
                                   t_a_newer_log_is_read_and_the_skipped_records_are_said},
            {"the_states_of_a_newer_log_are_refused", t_the_states_of_a_newer_log_are_refused})

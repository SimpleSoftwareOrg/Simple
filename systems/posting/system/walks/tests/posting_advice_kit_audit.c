#include "systems/posting/system/walks/tests/posting_advice_kit.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "systems/posting/system/tests/posting_kit_checks.h"

enum {
    ADVICE_MAX_SEEN = 512,
    ADVICE_MAX_FILE_RECORDS = 512,
    ADVICE_PATH_BYTES = 128,
    ADVICE_CASES = 4,
    ADVICE_SEEN_DONE = 0
};

typedef struct advice_kind_row {
    uint32_t counts[4];
    const char *why;
    uint16_t tool;
    uint8_t step;
    uint8_t reason;
    uint8_t reserved[4];
} advice_kind_row;

typedef struct advice_seen {
    uint32_t delay_s;
    uint16_t tool;
    uint8_t step;
    uint8_t reason;
    uint8_t finding;
    uint8_t setup;
    uint8_t reserved[2];
    char history[ADVICE_MAX_HISTORY];
} advice_seen;

static const uint8_t ADVICE_CASE_TOTALS[ADVICE_CASES] = {29u, 19u, 25u, 9u};

static const advice_kind_row ADVICE_KIND_ROWS[] = {
    {.counts = {2u, 0u, 18u, 0u}, .why = "unknown lead or unhandled sentence", .tool = 0u, .step = 0u, .reason = 0u},
    {.counts = {0u, 1u, 0u, 0u}, .why = "waiting reply has unknown lead", .tool = 0u, .step = 0u, .reason = 6u},
    {.counts = {0u, 2u, 12u, 0u}, .why = "waiting reply names edit on approved post", .tool = 0u, .step = 2u, .reason = 6u},
    {.counts = {0u, 0u, 2u, 0u}, .why = "waiting reply names schedule on quiet day", .tool = 0u, .step = 6u, .reason = 52u},
    {.counts = {0u, 0u, 0u, 4u}, .why = "show reply has unknown lead", .tool = 1u, .step = 0u, .reason = 0u},
    {.counts = {1u, 0u, 0u, 0u}, .why = "show reply names edit on approved post", .tool = 1u, .step = 2u, .reason = 6u},
    {.counts = {0u, 4u, 0u, 0u}, .why = "show reply names approve with no new answer", .tool = 1u, .step = 3u, .reason = 0u},
    {.counts = {0u, 8u, 0u, 0u}, .why = "show reply names approve on approved post", .tool = 1u, .step = 3u, .reason = 6u},
    {.counts = {0u, 2u, 0u, 0u}, .why = "show reply names approve on unpublished event", .tool = 1u, .step = 3u, .reason = 54u},
    {.counts = {0u, 0u, 2u, 0u}, .why = "show reply names schedule on quiet day", .tool = 1u, .step = 6u, .reason = 52u},
    {.counts = {0u, 10u, 0u, 0u}, .why = "show reply names schedule on live post", .tool = 1u, .step = 6u, .reason = 54u},
    {.counts = {0u, 2u, 0u, 0u}, .why = "edit reply names schedule on withdrawn post", .tool = 2u, .step = 6u, .reason = 0u},
    {.counts = {0u, 0u, 29u, 0u}, .why = "edit reply names schedule on quiet day", .tool = 2u, .step = 6u, .reason = 52u},
    {.counts = {0u, 10u, 0u, 0u}, .why = "reject reply names approve list row", .tool = 5u, .step = 3u, .reason = 0u},
    {.counts = {10u, 40u, 19u, 16u}, .why = "reject reply names approve on unpublished event", .tool = 5u, .step = 3u, .reason = 54u},
    {.counts = {0u, 5u, 0u, 0u}, .why = "withdraw reply names resolve on live post", .tool = 6u, .step = 7u, .reason = 6u},
    {.counts = {0u, 2u, 0u, 0u}, .why = "schedule reply names edit on live post", .tool = 7u, .step = 2u, .reason = 6u},
    {.counts = {0u, 8u, 0u, 0u}, .why = "schedule reply names approve list row", .tool = 7u, .step = 3u, .reason = 0u},
    {.counts = {1u, 0u, 0u, 4u}, .why = "schedule reply names approve with restricted term", .tool = 7u, .step = 3u, .reason = 45u},
    {.counts = {3u, 0u, 0u, 0u}, .why = "schedule reply names approve with forbidden price", .tool = 7u, .step = 3u, .reason = 46u},
    {.counts = {0u, 6u, 2u, 8u}, .why = "schedule reply names approve on unpublished event", .tool = 7u, .step = 3u, .reason = 54u},
    {.counts = {0u, 3u, 4u, 0u}, .why = "schedule repeats its advice after accepting", .tool = 7u, .step = 6u, .reason = 0u},
    {.counts = {0u, 12u, 0u, 0u}, .why = "schedule reply names schedule on live post", .tool = 7u, .step = 6u, .reason = 54u},
    {.counts = {1u, 0u, 10u, 0u}, .why = "where reply has unknown lead", .tool = 8u, .step = 0u, .reason = 0u},
    {.counts = {14u, 1u, 12u, 0u}, .why = "alerts reply has unknown lead", .tool = 19u, .step = 0u, .reason = 0u},
    {.counts = {1u, 2u, 0u, 0u}, .why = "alerts reply has unknown lead after refusal", .tool = 19u, .step = 0u, .reason = 37u},
    {.counts = {0u, 2u, 12u, 0u}, .why = "alerts reply names edit on approved post", .tool = 19u, .step = 2u, .reason = 6u}
};

static advice_seen advice_seen_list[ADVICE_MAX_SEEN];
static uint32_t advice_seen_count;
static advice_seen advice_file_list[ADVICE_MAX_FILE_RECORDS];
static advice_seen advice_done_record;
static char advice_base_path[ADVICE_PATH_BYTES];
static char advice_full_path[ADVICE_PATH_BYTES];
static unsigned char advice_io_bytes[sizeof(advice_seen)];

static bool advice_has_quiet_day(void) {
    const rules_state *rules = posting_bench_rules(approval_kit_bench());
    return rules != NULL && rules->quiet_count > 0u;
}

static bool advice_end_expects_one(const advice_way *way, uint8_t last) {
    const walk_world *world = walk_now();
    bool open_ok = world->status == WALK_PUBLISHED && !walk_event_is_over() && world->is_by_hand == 0u;
    if (!open_ok || world->place == WALK_PLACE_NONE || world->is_off != 0u || walk_is_paused_now()) {
        return false;
    }
    if (advice_has_quiet_day()) {
        return false;
    }
    return last == ADVICE_STEP_SCHEDULE || (last == ADVICE_STEP_APPROVE && way->schedule_not_needed != 0u);
}

static bool advice_kind_changes(uint8_t kind) {
    return kind >= ADVICE_STEP_EDIT && kind <= ADVICE_STEP_ROUTE_IDS;
}

static uint8_t advice_last_mutating(const advice_way *way) {
    uint8_t last = ADVICE_STEP_NONE;
    for (uint32_t index = 0u; index < way->count; index++) {
        if (advice_kind_changes(way->steps[index].kind)) {
            last = way->steps[index].kind;
        }
    }
    return last;
}

static advice_context advice_end_snapshot(const advice_context *context, uint8_t last) {
    advice_context snapshot = *context;
    snapshot.step = last;
    snapshot.reason = advice_last_reason();
    return snapshot;
}

static bool advice_withdraw_still_online(const walk_world *world, bool can_del) {
    return can_del && world->place == WALK_PLACE_USUAL && world->is_off == 0u &&
           !walk_is_paused_now() && walk_online() > 0u;
}

void advice_check_end(ctest_t *test, const advice_context *context, const advice_way *way) {
    uint8_t last = advice_last_mutating(way);
    const walk_world *world = walk_now();
    advice_context snapshot = advice_end_snapshot(context, last);
    bool can_del = (world->flags & EDITORIAL_CHAN_CAN_DELETE) != 0u && world->is_by_hand == 0u;
    if (last == ADVICE_STEP_WITHDRAW) {
        walk_settle(test);
        if (advice_withdraw_still_online(world, can_del)) {
            advice_emit_finding(test, &snapshot, ADVICE_FIND_BAD_END, "after withdraw, still online");
        }
        return;
    }
    if (!advice_end_expects_one(way, last)) {
        return;
    }
    walk_settle(test);
    if (walk_online() != 1u) {
        advice_emit_finding(test, &snapshot, ADVICE_FIND_BAD_END, "after schedule/approve, not one online");
    }
}

void advice_remember_finding(const advice_context *context, uint8_t finding) {
    advice_seen *slot;
    if (advice_seen_count >= ADVICE_MAX_SEEN) {
        return;
    }
    slot = &advice_seen_list[advice_seen_count];
    memset(slot, 0, sizeof *slot);
    slot->delay_s = context->delay_s;
    slot->tool = context->tool;
    slot->step = context->step;
    slot->reason = context->reason;
    slot->finding = finding;
    slot->setup = context->setup;
    memcpy(slot->history, context->history, sizeof slot->history);
    advice_seen_count += 1u;
}

static size_t advice_base_length(const char *temp) {
    size_t length = strlen(temp);
    while (length > 1u && temp[length - 1u] == '/') {
        length -= 1u;
    }
    while (length > 0u && temp[length - 1u] != '/') {
        length -= 1u;
    }
    return length > 1u ? length - 1u : 0u;
}

static bool advice_parent_temp(void) {
    const char *temp = getenv("TMPDIR");
    size_t length;
    if (temp == NULL || temp[0] == '\0') {
        temp = "/tmp";
    }
    length = advice_base_length(temp);
    if (length == 0u) {
        temp = "/tmp";
        length = 4u;
    }
    if (length + 1u > sizeof advice_base_path) {
        return false;
    }
    memcpy(advice_base_path, temp, length);
    advice_base_path[length] = '\0';
    return true;
}

static const char *advice_file_path(uint8_t program) {
    int written;
    if (program >= ADVICE_CASES || !advice_parent_temp()) {
        return NULL;
    }
    written = snprintf(advice_full_path, sizeof advice_full_path, "%s/posting_advice_%ld_%u.dat",
                       advice_base_path, (long)getppid(), (unsigned)program);
    return written > 0 && (size_t)written < sizeof advice_full_path ? advice_full_path : NULL;
}

static bool advice_write_bytes(int file, const void *bytes, size_t length) {
    const unsigned char *cursor = bytes;
    while (length > 0u) {
        ssize_t done = write(file, cursor, length);
        if (done <= 0) {
            return false;
        }
        cursor += (size_t)done;
        length -= (size_t)done;
    }
    return true;
}

static bool advice_write_seen(int file, uint8_t program) {
    bool written_ok = true;
    for (uint32_t index = 0u; index < advice_seen_count && written_ok; index++) {
        written_ok = advice_write_bytes(file, &advice_seen_list[index], sizeof advice_seen_list[index]);
    }
    memset(&advice_done_record, 0, sizeof advice_done_record);
    advice_done_record.finding = ADVICE_SEEN_DONE;
    advice_done_record.setup = program;
    if (written_ok) {
        written_ok = advice_write_bytes(file, &advice_done_record, sizeof advice_done_record);
    }
    return written_ok;
}

static bool advice_append_records(const char *path, uint8_t program) {
    int file = open(path, O_WRONLY | O_CREAT | O_APPEND, 0600);
    bool written_ok;
    if (file < 0) {
        return false;
    }
    written_ok = advice_write_seen(file, program);
    if (close(file) != 0) {
        written_ok = false;
    }
    return written_ok;
}

static bool advice_read_record(int file, advice_seen *out) {
    size_t have = 0u;
    while (have < sizeof advice_io_bytes) {
        ssize_t got = read(file, advice_io_bytes + have, sizeof advice_io_bytes - have);
        if (got <= 0) {
            return false;
        }
        have += (size_t)got;
    }
    memcpy(out, advice_io_bytes, sizeof advice_io_bytes);
    return true;
}

static uint32_t advice_collect_records(int file, uint32_t *out_marks) {
    advice_seen record;
    uint32_t count = 0u;
    uint32_t marks = 0u;
    memset(advice_file_list, 0, sizeof advice_file_list);
    while (advice_read_record(file, &record)) {
        if (record.finding == ADVICE_SEEN_DONE) {
            marks += 1u;
        } else if (count < ADVICE_MAX_FILE_RECORDS) {
            advice_file_list[count] = record;
            count += 1u;
        }
    }
    *out_marks = marks;
    return count;
}

static uint32_t advice_load_file(const char *path, uint32_t *out_marks) {
    int file = open(path, O_RDONLY);
    uint32_t count;
    if (file < 0) {
        *out_marks = 0u;
        return 0u;
    }
    count = advice_collect_records(file, out_marks);
    if (close(file) != 0) {
        *out_marks = 0u;
    }
    return count;
}

static bool advice_row_matches(const advice_kind_row *row, const advice_seen *seen) {
    return row->tool == seen->tool && row->step == seen->step && row->reason == seen->reason;
}

static size_t advice_row_find(const advice_seen *seen) {
    for (size_t index = 0u; index < sizeof ADVICE_KIND_ROWS / sizeof ADVICE_KIND_ROWS[0]; index++) {
        if (advice_row_matches(&ADVICE_KIND_ROWS[index], seen)) {
            return index;
        }
    }
    return sizeof ADVICE_KIND_ROWS / sizeof ADVICE_KIND_ROWS[0];
}

static uint32_t advice_row_count(const advice_kind_row *row, uint32_t record_count) {
    uint32_t count = 0u;
    for (uint32_t index = 0u; index < record_count; index++) {
        if (advice_row_matches(row, &advice_file_list[index])) {
            count += 1u;
        }
    }
    return count;
}

static void advice_audit_rows(ctest_t *test, uint8_t program, uint32_t record_count) {
    for (size_t index = 0u; index < sizeof ADVICE_KIND_ROWS / sizeof ADVICE_KIND_ROWS[0]; index++) {
        const advice_kind_row *row = &ADVICE_KIND_ROWS[index];
        uint32_t expected = row->counts[program];
        uint32_t observed = advice_row_count(row, record_count);
        if (observed != expected) {
            (void)fprintf(stderr, "ADVICE COUNT tool=%u step=%u reason=%u observed=%u expected=%u\n",
                          (unsigned)row->tool, (unsigned)row->step, (unsigned)row->reason,
                          (unsigned)observed, (unsigned)expected);
            posting_kit_u64(test, observed, expected, __LINE__);
        }
    }
}

static bool advice_key_same(const advice_seen *left, const advice_seen *right) {
    return left->tool == right->tool && left->step == right->step && left->reason == right->reason;
}

static bool advice_unknown_seen_earlier(uint32_t position, const advice_seen *seen) {
    for (uint32_t index = 0u; index < position; index++) {
        if (advice_key_same(&advice_file_list[index], seen)) {
            return true;
        }
    }
    return false;
}

static const advice_seen *advice_shortest_unknown(const advice_seen *seen, uint32_t record_count) {
    const advice_seen *best = NULL;
    for (uint32_t index = 0u; index < record_count; index++) {
        const advice_seen *other = &advice_file_list[index];
        size_t found;
        if (!advice_key_same(other, seen)) {
            continue;
        }
        found = advice_row_find(other);
        if (found < sizeof ADVICE_KIND_ROWS / sizeof ADVICE_KIND_ROWS[0]) {
            continue;
        }
        if (best == NULL || strlen(other->history) < strlen(best->history) ||
            (strlen(other->history) == strlen(best->history) && strcmp(other->history, best->history) < 0)) {
            best = other;
        }
    }
    return best;
}

static void advice_audit_unknown(ctest_t *test, uint32_t record_count) {
    size_t rows = sizeof ADVICE_KIND_ROWS / sizeof ADVICE_KIND_ROWS[0];
    for (uint32_t index = 0u; index < record_count; index++) {
        const advice_seen *seen = &advice_file_list[index];
        const advice_seen *shortest;
        if (advice_row_find(seen) != rows || advice_unknown_seen_earlier(index, seen)) {
            continue;
        }
        shortest = advice_shortest_unknown(seen, record_count);
        (void)fprintf(stderr, "ADVICE UNKNOWN tool=%u step=%u reason=%u shortest='%s' delay=%u setup=%u\n",
                      (unsigned)seen->tool, (unsigned)seen->step, (unsigned)seen->reason,
                      shortest == NULL ? "" : shortest->history,
                      shortest == NULL ? 0u : (unsigned)shortest->delay_s,
                      shortest == NULL ? 0u : (unsigned)shortest->setup);
        posting_kit_true(test, false, __LINE__);
    }
}

static void advice_finish_case(ctest_t *test, const char *path, uint8_t program, uint32_t count) {
    advice_audit_rows(test, program, count);
    advice_audit_unknown(test, count);
    if (unlink(path) != 0) {
        posting_kit_true(test, false, __LINE__);
    }
}

void advice_case_done(ctest_t *test, uint8_t program) {
    const char *path = advice_file_path(program);
    uint32_t marks = 0u;
    uint32_t count;
    if (path == NULL || !advice_append_records(path, program)) {
        posting_kit_true(test, false, __LINE__);
        return;
    }
    count = advice_load_file(path, &marks);
    if (marks == ADVICE_CASE_TOTALS[program]) {
        advice_finish_case(test, path, program, count);
    }
}

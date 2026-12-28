#include "posting_switch_source_proof.h"

#include <stdio.h>
#include <string.h>

#include "lib/rt/evplan/evplan.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/switch_source/switch_source.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/system/tests/posting_bench.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum {
    SWITCH_PROOF_MAX_STORIES = 768,
    SWITCH_PROOF_STORY_BYTES = 64,
    SWITCH_PROOF_ROWS = 64,
    SWITCH_PROOF_CALLS = 128,
    SWITCH_PROOF_PER_CASE = 32,
    SWITCH_PROOF_WAITS = 8,
    SWITCH_PROOF_FIRST_STEPS = 16,
    SWITCH_PROOF_STEP_S = 600,
    SWITCH_PROOF_STEPS = 288,
    SWITCH_PROOF_QUIET_STEPS = 3
};

typedef struct switch_proof_row {
    switch_list_item item;
} switch_proof_row;

typedef struct switch_proof_call {
    uint8_t post_id[POSTING_BOOK_ID_BYTES];
    uint8_t kind;
    uint8_t operation;
    uint8_t reserved[6];
} switch_proof_call;

typedef struct switch_proof_tally {
    uint32_t stories;
    uint32_t refused;
    uint32_t rows;
    uint32_t calls;
    uint32_t missing;
    uint32_t wrong;
    uint32_t waits[SWITCH_PROOF_WAITS];
} switch_proof_tally;

static const char *const switch_proof_bases[] = {
    "hleaIAm", "hlea^IAm", "hsd", "hsm", "leac", "leac^", "leas", "leasO", "leasV", "leasd", "leask", "leasm",
    "leasq", "leax", "lea", "hk", "hz", "WH", "WHs", "3Tw", "3Ow", "3cwx", "3xHw", "3ck", "3lk", "3lCk",
    "3lOw", "3lwT", "lz", "3xCw", "3xk", "hsk", "hsz", "3x", "4x", "3xs", "4xs", "4c", "4v", "Qq", "Wq",
    "n", "nl", "nle", "nlea", "nc", "nx", "ns", "nIK", "nI", "n^", "Q", "Qb", "Qp",
    "n5", "n6", "n7", "n8", "n9", "n0", "nl5", "nl6", "nl7", "nl8", "nl9", "nle5", "nle6", "nle7", "nle8", "nle9",
    "nlea5", "nlea6", "nlea7", "nlea8", "nlea9", "nlea0", "nc5", "nc6", "nc7", "nc8", "nc9", "nx5", "nx6", "nx7",
    "nx8", "nx9", "ns5", "ns6", "ns7", "ns8", "ns9", "nIK5", "nIK6", "nIK7", "nIK8", "nIK9", "nI5", "nI6", "nI7",
    "nI8", "nI9", "n^5", "n^6", "n^7", "n^8", "n^9", "Q5", "Q6", "Q7", "Q8", "Q9", "Q0", "Qb5", "Qb6", "Qb7",
    "Qb8", "Qb9", "Qp5", "Qp6", "Qp7", "Qp8", "Qp9", "h", "hq", "hd", "hV", "hm", "h^", "Zd", "Zdq", "Zdd",
    "ZdV", "Zdm", "Zdk", "Zd^", "Qd", "QV", "Qm", "Qk", "Q^", "QN", "QNq", "QNd", "QNV", "QNm", "QNk", "QN^",
    "QB", "QBq", "QBd", "QBV", "QBm", "QBk", "QB^", "lw", "lwq", "lwd", "lwV", "lwm", "lwk", "lw^", "lew",
    "lewq", "lewd", "lewV", "lewm", "lewk", "lew^", "leaw", "leawq", "leawd", "leawV", "leawm", "leawk", "leaw^",
    "hsVm", "hsVmq", "hsVmd", "hsVmV", "hsVmm", "hsVmk", "hsVm^", "hC", "hCq", "hCd", "hCV", "hCm", "hCk", "hC^",
    "hS", "hSq", "hSd", "hSV", "hSm", "hSk", "hS^", "N", "L", "E", "W", "C", "S", "X"
};

static char switch_proof_stories[SWITCH_PROOF_MAX_STORIES][SWITCH_PROOF_STORY_BYTES];
static uint32_t switch_proof_story_count;
static switch_proof_row switch_proof_rows[SWITCH_PROOF_ROWS];
static uint32_t switch_proof_row_count;
static switch_proof_call switch_proof_calls[SWITCH_PROOF_CALLS];
static uint32_t switch_proof_call_count;
static char switch_proof_story[SWITCH_PROOF_STORY_BYTES];
static switch_proof_tally switch_proof_counts;
static int64_t switch_proof_final_now;
static uint32_t switch_proof_look_calls;

static size_t switch_proof_prefix(const char *base) {
    size_t length = strlen(base);
    size_t prefix = 0u;
    if (length == 0u) return 0u;
    if (strchr("342", base[0]) != NULL) prefix++;
    if (prefix < length && strchr("hnWQZ", base[prefix]) != NULL) prefix++;
    return prefix;
}

static bool switch_proof_known_story(const char *story) {
    for (uint32_t index = 0u; index < switch_proof_story_count; index++) {
        if (strcmp(switch_proof_stories[index], story) == 0) return true;
    }
    return false;
}

static void switch_proof_keep_story(const char *story) {
    if (switch_proof_known_story(story)) return;
    if (switch_proof_story_count >= SWITCH_PROOF_MAX_STORIES) return;
    (void)snprintf(switch_proof_stories[switch_proof_story_count], SWITCH_PROOF_STORY_BYTES, "%s", story);
    switch_proof_story_count++;
}

static void switch_proof_prepare(void) {
    if (switch_proof_story_count != 0u) return;
    for (uint32_t base_index = 0u; base_index < sizeof switch_proof_bases / sizeof switch_proof_bases[0]; base_index++) {
        const char *base = switch_proof_bases[base_index];
        size_t length = strlen(base);
        size_t prefix = switch_proof_prefix(base);
        char story[SWITCH_PROOF_STORY_BYTES];
        for (size_t place = prefix; place <= length; place++) {
            (void)snprintf(story, sizeof story, "%.*ss%s", (int)place, base, base + place);
            switch_proof_keep_story(story);
            (void)snprintf(story, sizeof story, "%.*ss", (int)place, base);
            switch_proof_keep_story(story);
        }
    }
}

static void switch_proof_id_hex(const uint8_t *bytes, char out[33]) {
    static const char digits[16] = "0123456789abcdef";
    for (uint32_t index = 0u; index < POSTING_BOOK_ID_BYTES; index++) {
        uint32_t wide = bytes[index];
        out[index * 2u] = digits[wide >> 4];
        out[index * 2u + 1u] = digits[wide & 15u];
    }
    out[32] = '\0';
}

static const void *switch_proof_state(const char *name) {
    const evplan *plan = &approval_kit_bench()->plan;
    uint32_t bytes = 0u;
    return evplan_state(plan, 0u, evplan_selector_named(plan, 0u, name), &bytes);
}

static void switch_proof_read_rows(void) {
    const posting_bench *bench = approval_kit_bench();
    const posting_content_state *content = posting_bench_content(bench);
    const publications_book *pubs = posting_bench_pubs(bench);
    const posting_alerts_state *alerts = posting_bench_alerts(bench);
    const change_held_facts held = {.alerts = alerts, .follow = switch_proof_state("editorial.pub_follow"),
                                    .channels = pubs->channels, .now_utc = walk_clock()};
    const goes_out_facts goes = {.content = content, .rules = posting_bench_rules(bench),
                                 .refuses = rules_refuse_text, .held = held,
                                 .keys_gone = goes_out_keys_gone(alerts)};
    const switch_source_facts facts = {.goes = &goes, .channel = walk_now()->channel};
    switch_proof_row_count = 0u;
    for (uint32_t place = 0u; place < SWITCH_SOURCE_PLACES; place++) {
        switch_list_item item;
        if (!switch_source_read(&facts, place, &item)) continue;
        switch_proof_counts.rows++;
        if (item.waits < SWITCH_PROOF_WAITS) switch_proof_counts.waits[item.waits]++;
        if (switch_proof_row_count < SWITCH_PROOF_ROWS) switch_proof_rows[switch_proof_row_count].item = item;
        switch_proof_row_count++;
    }
}

static uint8_t switch_proof_kind_of(uint16_t operation) {
    if (operation == CHANNELS_OP_SEND || operation == CHANNELS_OP_PUBLISH_STEP) return SWITCH_LIST_NEW_POST;
    if (operation == CHANNELS_OP_EDIT) return SWITCH_LIST_NEW_TEXT;
    return SWITCH_LIST_DELETION;
}

static const posting_content_pub *switch_proof_pub_of(const posting_content_state *content, const uint8_t *pub_id) {
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_PUBS_CAP; slot++) {
        const posting_content_pub *pub = &content->pubs[slot];
        if (pub->used != 0u && memcmp(pub->pub_id, pub_id, POSTING_BOOK_ID_BYTES) == 0) return pub;
    }
    return NULL;
}

static void switch_proof_take_call(const posting_content_pub *pub, uint8_t operation, const uint8_t *fallback) {
    switch_proof_call *call;
    if (switch_proof_call_count >= SWITCH_PROOF_CALLS) return;
    call = &switch_proof_calls[switch_proof_call_count];
    memset(call, 0, sizeof(switch_proof_call));
    if (pub != NULL) {
        memcpy(call->post_id, pub->post_id, POSTING_BOOK_ID_BYTES);
    } else {
        memcpy(call->post_id, fallback, POSTING_BOOK_ID_BYTES);
    }
    call->operation = operation;
    call->kind = switch_proof_kind_of(operation);
    switch_proof_call_count++;
}

static void switch_proof_note_started(const rawfile_record *record, channels_started *started, bool *has_started) {
    if (record->head.kind == CHANNELS_STARTED && record->head.len == sizeof *started) {
        memcpy(started, record->payload, sizeof *started);
        *has_started = true;
    }
    if (record->head.kind == CHANNELS_WATCH_STARTED) {
        memset(started, 0, sizeof *started);
        started->operation = CHANNELS_OP_CHECK;
        *has_started = true;
    }
}

static bool switch_proof_call_record(const rawfile_record *record, uint32_t cursor, uint32_t minimum_offset) {
    if (cursor < minimum_offset) return false;
    if (record->head.kind == CHANNELS_OUTCALL_REQUEST) return true;
    return record->head.kind == CHANNELS_OUTCALL_REQUEST_HEADERS;
}

static void switch_proof_parse_calls(uint32_t minimum_offset) {
    const posting_bench *bench = approval_kit_bench();
    const posting_content_state *content = posting_bench_content(bench);
    rawfile_record record;
    uint32_t cursor = 0u;
    channels_started started = {0};
    bool has_started = false;
    switch_proof_call_count = 0u;
    switch_proof_look_calls = 0u;
    while (cursor < bench->area.used &&
           rawfile_parse(bench->area.bytes + cursor, bench->area.used - cursor, cursor, &record)) {
        switch_proof_note_started(&record, &started, &has_started);
        if (has_started && switch_proof_call_record(&record, cursor, minimum_offset)) {
            if (started.operation == CHANNELS_OP_CHECK) switch_proof_look_calls++;
            else if (started.operation != CHANNELS_OP_TOKEN_REFRESH) {
                switch_proof_take_call(switch_proof_pub_of(content, started.pub_id), (uint8_t)started.operation, started.pub_id);
            }
        }
        cursor += record.size;
    }
}

static void switch_proof_settle(ctest_t *test) {
    for (uint32_t turn = 0u; turn < 8u && walk_now()->call.is_open != 0; turn++) {
        (void)walk_answer_call(test, WALK_OK);
        walk_pass(0u);
    }
}

static void switch_proof_first_look(ctest_t *test, uint32_t *previous, uint32_t *quiet) {
    for (uint32_t round = 0u; round < SWITCH_PROOF_FIRST_STEPS; round++) {
        uint32_t current;
        walk_pass(5u);
        switch_proof_settle(test);
        current = approval_kit_calls();
        if (current == *previous && walk_now()->call.is_open == 0) (*quiet)++;
        else *quiet = 0u;
        *previous = current;
        if (*quiet >= SWITCH_PROOF_QUIET_STEPS) break;
    }
}

static void switch_proof_two_days(ctest_t *test) {
    for (uint32_t step = 0u; step < SWITCH_PROOF_STEPS; step++) {
        walk_pass(SWITCH_PROOF_STEP_S);
        switch_proof_settle(test);
    }
}

static void switch_proof_run_after(ctest_t *test, uint32_t offset) {
    uint32_t previous = approval_kit_calls();
    uint32_t before = previous;
    uint32_t quiet = 0u;
    if (walk_now()->is_off != 0u) (void)walk_act(test, 's');
    switch_proof_settle(test);
    switch_proof_first_look(test, &previous, &quiet);
    switch_proof_two_days(test);
    switch_proof_final_now = walk_clock();
    previous = approval_kit_calls();
    switch_proof_parse_calls(offset);
    if (previous - before != switch_proof_call_count + switch_proof_look_calls) {
        (void)fprintf(stderr, "STORY %s KIT delta=%u log=%u look=%u\n", switch_proof_story,
                      (unsigned)(previous - before), (unsigned)switch_proof_call_count, (unsigned)switch_proof_look_calls);
        CHECK(test, false);
    }
    switch_proof_counts.calls += switch_proof_call_count;
}

static const switch_list_item *switch_proof_row_of_call(const switch_proof_call *call) {
    for (uint32_t index = 0u; index < switch_proof_row_count && index < SWITCH_PROOF_ROWS; index++) {
        const switch_list_item *item = &switch_proof_rows[index].item;
        if (item->kind != call->kind) continue;
        if (memcmp(item->post_id, call->post_id, POSTING_BOOK_ID_BYTES) == 0) return item;
    }
    return NULL;
}

static void switch_proof_print_row(const switch_list_item *item) {
    char post_hex[33];
    char pub_hex[33];
    switch_proof_id_hex(item->post_id, post_hex);
    switch_proof_id_hex(item->pub_id, pub_hex);
    (void)fprintf(stderr, "STORY %s ROW post=%s pub=%s rev=%u kind=%u due=%lld waits=%u under=%u\n",
                  switch_proof_story, post_hex, pub_hex, (unsigned)item->revision, (unsigned)item->kind,
                  (long long)item->due_utc, (unsigned)item->waits, (unsigned)item->is_under_way);
}

static bool switch_proof_row_called(const switch_list_item *item) {
    for (uint32_t call = 0u; call < switch_proof_call_count; call++) {
        const switch_proof_call *found = &switch_proof_calls[call];
        if (found->kind == item->kind && memcmp(found->post_id, item->post_id, POSTING_BOOK_ID_BYTES) == 0) return true;
    }
    return false;
}

static void switch_proof_check_rows(ctest_t *test) {
    switch_proof_parse_calls(0u);
    for (uint32_t index = 0u; index < switch_proof_row_count && index < SWITCH_PROOF_ROWS; index++) {
        const switch_list_item *item = &switch_proof_rows[index].item;
        if (item->waits != SWITCH_LIST_WAITS_NOTHING || item->due_utc > switch_proof_final_now) continue;
        if (switch_proof_row_called(item)) continue;
        switch_proof_counts.missing++;
        switch_proof_print_row(item);
        CHECK(test, false);
    }
}

static bool switch_proof_call_follows_under_way(const switch_proof_call *call) {
    for (uint32_t index = 0u; index < switch_proof_row_count && index < SWITCH_PROOF_ROWS; index++) {
        const switch_list_item *item = &switch_proof_rows[index].item;
        if (item->is_under_way == 0u) continue;
        if (memcmp(item->post_id, call->post_id, POSTING_BOOK_ID_BYTES) == 0) return true;
    }
    return false;
}

static void switch_proof_check_after(ctest_t *test) {
    for (uint32_t index = 0u; index < switch_proof_call_count; index++) {
        const switch_proof_call *call = &switch_proof_calls[index];
        const switch_list_item *row = switch_proof_row_of_call(call);
        if (row == NULL) {
            if (switch_proof_call_follows_under_way(call)) continue;
            (void)fprintf(stderr, "STORY %s UNMATCHED CALL kind=%u op=%u post=%02x%02x\n", switch_proof_story,
                          (unsigned)call->kind, (unsigned)call->operation,
                          (unsigned)call->post_id[0], (unsigned)call->post_id[1]);
            switch_proof_counts.wrong++;
            CHECK(test, false);
            continue;
        }
        if (row->waits != SWITCH_LIST_WAITS_NOTHING) {
            switch_proof_print_row(row);
            switch_proof_counts.wrong++;
            CHECK(test, false);
        }
    }
}

static void switch_proof_one(ctest_t *test, const char *story) {
    uint32_t offset;
    (void)snprintf(switch_proof_story, sizeof switch_proof_story, "%s", story);
    if (!walk_play(test, story)) {
        switch_proof_counts.refused++;
        (void)fprintf(stderr, "STORY %s REFUSED\n", switch_proof_story);
        return;
    }
    switch_proof_counts.stories++;
    if (walk_now()->is_off == 0u) (void)walk_act(test, 's');
    switch_proof_read_rows();
    offset = approval_kit_bench()->area.used;
    switch_proof_run_after(test, offset);
    switch_proof_check_after(test);
    switch_proof_check_rows(test);
}

static void switch_proof_print_case(uint32_t case_index) {
    (void)fprintf(stderr, "CASE %u stories=%u refused=%u rows=%u calls=%u waits=%u,%u,%u,%u,%u,%u,%u,%u\n",
                  (unsigned)case_index, (unsigned)switch_proof_counts.stories, (unsigned)switch_proof_counts.refused,
                  (unsigned)switch_proof_counts.rows, (unsigned)switch_proof_counts.calls,
                  (unsigned)switch_proof_counts.waits[0], (unsigned)switch_proof_counts.waits[1],
                  (unsigned)switch_proof_counts.waits[2], (unsigned)switch_proof_counts.waits[3],
                  (unsigned)switch_proof_counts.waits[4], (unsigned)switch_proof_counts.waits[5],
                  (unsigned)switch_proof_counts.waits[6], (unsigned)switch_proof_counts.waits[7]);
}

void posting_switch_source_proof_case(ctest_t *test, uint32_t case_index) {
    uint32_t start;
    uint32_t end;
    switch_proof_prepare();
    start = case_index * SWITCH_PROOF_PER_CASE;
    end = start + SWITCH_PROOF_PER_CASE;
    if (end > switch_proof_story_count) end = switch_proof_story_count;
    memset(&switch_proof_counts, 0, sizeof switch_proof_counts);
    for (uint32_t index = start; index < end; index++) switch_proof_one(test, switch_proof_stories[index]);
    switch_proof_print_case(case_index);
    CHECK_EQ_U64(test, switch_proof_counts.missing, 0u);
    CHECK_EQ_U64(test, switch_proof_counts.wrong, 0u);
}

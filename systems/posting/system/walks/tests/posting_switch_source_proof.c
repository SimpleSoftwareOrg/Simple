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
#include "systems/posting/system/walks/tests/posting_switch_source_stories.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum {
    SWITCH_PROOF_ROWS = 64,
    SWITCH_PROOF_CALLS = 128,
    SWITCH_PROOF_PER_CASE = 32,
    SWITCH_PROOF_WAITS = 8,
    SWITCH_PROOF_FIRST_STEPS = 16,
    SWITCH_PROOF_STEP_S = 600,
    SWITCH_PROOF_STEPS = 288,
    SWITCH_PROOF_QUIET_STEPS = 3,
    SWITCH_PROOF_LETTERS = 256
};

typedef struct switch_proof_row {
    switch_list_item item;
} switch_proof_row;

typedef struct switch_proof_call {
    uint8_t post_id[POSTING_BOOK_ID_BYTES];
    uint32_t revision;
    uint32_t at_offset;
    uint16_t operation;
    uint8_t kind;
    uint8_t reserved;
} switch_proof_call;

typedef struct switch_proof_tally {
    uint32_t stories;
    uint32_t refused;
    uint32_t rows;
    uint32_t calls;
    uint32_t missing;
    uint32_t wrong;
    uint32_t rows_over;
    uint32_t calls_over;
    uint32_t waits[SWITCH_PROOF_WAITS];
    uint32_t refused_letter[SWITCH_PROOF_LETTERS];
} switch_proof_tally;

static switch_proof_row switch_proof_rows[SWITCH_PROOF_ROWS];
static uint32_t switch_proof_row_count;
static switch_proof_call switch_proof_calls[SWITCH_PROOF_CALLS];
static uint32_t switch_proof_call_count;
static uint32_t switch_proof_call_over;
static char switch_proof_story[SWITCH_STORY_BYTES];
static switch_proof_tally switch_proof_counts;
static int64_t switch_proof_final_now;
static uint32_t switch_proof_look_calls;

static bool switch_proof_play(ctest_t *test, const char *story, char *failed) {
    char head[SWITCH_STORY_BYTES];
    const size_t prefix = switch_stories_prefix(story);
    *failed = '\0';
    memcpy(head, story, prefix);
    head[prefix] = '\0';
    if (!walk_play(test, head)) {
        *failed = prefix == 0u ? '\0' : story[prefix - 1u];
        return false;
    }
    for (const char *step = story + prefix; *step != '\0'; step++) {
        if (walk_act(test, *step)) continue;
        *failed = *step;
        return false;
    }
    return true;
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

static void switch_proof_keep_row(const switch_list_item *item) {
    if (switch_proof_row_count < SWITCH_PROOF_ROWS) switch_proof_rows[switch_proof_row_count].item = *item;
    switch_proof_row_count++;
    if (switch_proof_row_count > SWITCH_PROOF_ROWS) switch_proof_counts.rows_over++;
}

static void switch_proof_note_row(ctest_t *test, uint32_t place, const switch_source_facts *facts) {
    switch_list_item item;
    if (!switch_source_read(facts, place, &item)) return;
    switch_proof_counts.rows++;
    if (item.waits < SWITCH_PROOF_WAITS) switch_proof_counts.waits[item.waits]++;
    switch_proof_keep_row(&item);
    if (switch_proof_counts.rows_over != 0u) CHECK(test, false);
}

static void switch_proof_read_rows(ctest_t *test) {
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
    switch_proof_counts.rows_over = 0u;
    for (uint32_t place = 0u; place < SWITCH_SOURCE_PLACES; place++) {
        switch_proof_note_row(test, place, &facts);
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

static void switch_proof_take_call(const posting_content_state *content, const channels_started *started,
                                   uint32_t revision, uint32_t offset) {
    const posting_content_pub *pub = content == NULL ? NULL : switch_proof_pub_of(content, started->pub_id);
    switch_proof_call *call;
    if (switch_proof_call_count >= SWITCH_PROOF_CALLS) {
        switch_proof_call_over++;
        return;
    }
    call = &switch_proof_calls[switch_proof_call_count];
    *call = (switch_proof_call){0};
    if (pub != NULL) memcpy(call->post_id, pub->post_id, POSTING_BOOK_ID_BYTES);
    else memcpy(call->post_id, started->pub_id, POSTING_BOOK_ID_BYTES);
    call->revision = revision;
    call->at_offset = offset;
    call->operation = started->operation;
    call->kind = switch_proof_kind_of(started->operation);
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

static uint32_t switch_proof_go_revision(const rawfile_record *record) {
    outcall_go event;
    channels_call_arg arg;
    if (record->head.len != sizeof event) return 0u;
    memcpy(&event, record->payload, sizeof event);
    memcpy(&arg, event.arg, sizeof arg);
    return arg.revision;
}

static uint32_t switch_proof_track_started(const rawfile_record *record, channels_started *started,
                                           bool *has_started, uint32_t revision) {
    switch_proof_note_started(record, started, has_started);
    if (record->head.kind == CHANNELS_STARTED || record->head.kind == CHANNELS_WATCH_STARTED) return 0u;
    if (record->head.kind == CHANNELS_OUTCALL_GO) return switch_proof_go_revision(record);
    return revision;
}

static bool switch_proof_call_record(const rawfile_record *record, uint32_t cursor, uint32_t minimum_offset) {
    if (cursor < minimum_offset) return false;
    if (record->head.kind == CHANNELS_OUTCALL_REQUEST) return true;
    return record->head.kind == CHANNELS_OUTCALL_REQUEST_HEADERS;
}

static void switch_proof_note_call(const posting_content_state *content, const channels_started *started,
                                   uint32_t revision, uint32_t cursor) {
    if (started->operation == CHANNELS_OP_CHECK) {
        switch_proof_look_calls++;
        return;
    }
    if (started->operation != CHANNELS_OP_TOKEN_REFRESH) {
        switch_proof_take_call(content, started, revision, cursor);
    }
}

static void switch_proof_check_call_page(ctest_t *test) {
    if (switch_proof_call_over == 0u) return;
    (void)fprintf(stderr, "STORY %s CALLS OVER %u\n", switch_proof_story, (unsigned)switch_proof_call_over);
    switch_proof_counts.calls_over += switch_proof_call_over;
    CHECK(test, false);
}

static void switch_proof_parse_calls(ctest_t *test, uint32_t minimum_offset) {
    const posting_bench *bench = approval_kit_bench();
    rawfile_record record;
    uint32_t cursor = 0u;
    uint32_t revision = 0u;
    channels_started started = {0};
    bool has_started = false;
    switch_proof_call_count = 0u;
    switch_proof_call_over = 0u;
    switch_proof_look_calls = 0u;
    while (cursor < bench->area.used &&
           rawfile_parse(bench->area.bytes + cursor, bench->area.used - cursor, cursor, &record)) {
        revision = switch_proof_track_started(&record, &started, &has_started, revision);
        if (has_started && switch_proof_call_record(&record, cursor, minimum_offset))
            switch_proof_note_call(posting_bench_content(bench), &started, revision, cursor);
        cursor += record.size;
    }
    switch_proof_check_call_page(test);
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
    switch_proof_parse_calls(test, offset);
    if (previous - before != switch_proof_call_count + switch_proof_look_calls) {
        (void)fprintf(stderr, "STORY %s KIT delta=%u log=%u look=%u\n", switch_proof_story,
                      (unsigned)(previous - before), (unsigned)switch_proof_call_count, (unsigned)switch_proof_look_calls);
        CHECK(test, false);
    }
    switch_proof_counts.calls += switch_proof_call_count;
}

static bool switch_proof_call_matches(const switch_proof_call *call, const switch_list_item *item) {
    if (item->kind != call->kind) return false;
    if (memcmp(item->post_id, call->post_id, POSTING_BOOK_ID_BYTES) != 0) return false;
    return item->kind == SWITCH_LIST_DELETION || item->revision == call->revision;
}

static const switch_list_item *switch_proof_row_of_call(const switch_proof_call *call) {
    for (uint32_t index = 0u; index < switch_proof_row_count && index < SWITCH_PROOF_ROWS; index++) {
        const switch_list_item *item = &switch_proof_rows[index].item;
        if (switch_proof_call_matches(call, item)) return item;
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

static bool switch_proof_row_called(const switch_list_item *item, uint32_t switch_offset) {
    for (uint32_t call_index = 0u; call_index < switch_proof_call_count; call_index++) {
        const switch_proof_call *call = &switch_proof_calls[call_index];
        if (!switch_proof_call_matches(call, item)) continue;
        if (item->is_under_way == 0u && call->at_offset < switch_offset) continue;
        return true;
    }
    return false;
}

static bool switch_proof_row_due(const switch_list_item *item) {
    return item->waits == SWITCH_LIST_WAITS_NOTHING && item->due_utc <= switch_proof_final_now;
}

static void switch_proof_note_missing(ctest_t *test, const switch_list_item *item) {
    switch_proof_counts.missing++;
    switch_proof_print_row(item);
    CHECK(test, false);
}

static void switch_proof_check_rows_after(ctest_t *test, uint32_t switch_offset) {
    for (uint32_t index = 0u; index < switch_proof_row_count && index < SWITCH_PROOF_ROWS; index++) {
        const switch_list_item *item = &switch_proof_rows[index].item;
        if (item->is_under_way != 0u || !switch_proof_row_due(item)) continue;
        if (switch_proof_row_called(item, switch_offset)) continue;
        switch_proof_note_missing(test, item);
    }
}

static void switch_proof_check_rows_before(ctest_t *test) {
    switch_proof_parse_calls(test, 0u);
    for (uint32_t index = 0u; index < switch_proof_row_count && index < SWITCH_PROOF_ROWS; index++) {
        const switch_list_item *item = &switch_proof_rows[index].item;
        if (item->is_under_way == 0u || !switch_proof_row_due(item)) continue;
        if (switch_proof_row_called(item, 0u)) continue;
        switch_proof_note_missing(test, item);
    }
}

static void switch_proof_check_rows(ctest_t *test, uint32_t switch_offset) {
    switch_proof_check_rows_after(test, switch_offset);
    switch_proof_check_rows_before(test);
}

static bool switch_proof_post_withdrawn(const uint8_t *post_id) {
    const posting_content_state *content = posting_bench_content(approval_kit_bench());
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        const posting_book_post *post = &content->posts[slot];
        if (post->used != 0u && memcmp(post->post_id, post_id, POSTING_BOOK_ID_BYTES) == 0)
            return post->state == POSTING_BOOK_POST_WITHDRAWN;
    }
    return false;
}

static bool switch_proof_call_follows_under_way(const switch_proof_call *call) {
    if (call->kind != SWITCH_LIST_DELETION) return false;
    if (!switch_proof_post_withdrawn(call->post_id) && walk_now()->is_withdrawn == 0u) return false;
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
            (void)fprintf(stderr, "STORY %s UNMATCHED CALL kind=%u op=%u post=%02x%02x rev=%u\n", switch_proof_story,
                          (unsigned)call->kind, (unsigned)call->operation,
                          (unsigned)call->post_id[0], (unsigned)call->post_id[1], (unsigned)call->revision);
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

static void switch_proof_print_refused(void) {
    for (uint32_t code = 0u; code < SWITCH_PROOF_LETTERS; code++) {
        if (switch_proof_counts.refused_letter[code] == 0u) continue;
        (void)fprintf(stderr, "CASE REFUSED letter=%c count=%u\n", (char)code,
                      (unsigned)switch_proof_counts.refused_letter[code]);
    }
}

static void switch_proof_one(ctest_t *test, const char *story) {
    char failed;
    uint32_t offset;
    (void)snprintf(switch_proof_story, sizeof switch_proof_story, "%s", story);
    if (!switch_proof_play(test, story, &failed)) {
        switch_proof_counts.refused++;
        switch_proof_counts.refused_letter[(unsigned char)failed]++;
        return;
    }
    switch_proof_counts.stories++;
    if (walk_now()->is_off == 0u) (void)walk_act(test, 's');
    switch_proof_read_rows(test);
    offset = approval_kit_bench()->area.used;
    switch_proof_run_after(test, offset);
    switch_proof_check_after(test);
    switch_proof_check_rows(test, offset);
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
    start = case_index * SWITCH_PROOF_PER_CASE;
    end = start + SWITCH_PROOF_PER_CASE;
    CHECK(test, switch_stories_count() < SWITCH_STORIES_MAX && switch_stories_count() <= SWITCH_PROOF_CASES * SWITCH_PROOF_PER_CASE);
    if (end > switch_stories_count()) end = switch_stories_count();
    memset(&switch_proof_counts, 0, sizeof switch_proof_counts);
    for (uint32_t index = start; index < end; index++) switch_proof_one(test, switch_stories_at(index));
    switch_proof_print_case(case_index);
    switch_proof_print_refused();
    CHECK_EQ_U64(test, switch_proof_counts.missing, 0u);
    CHECK_EQ_U64(test, switch_proof_counts.wrong, 0u);
    CHECK_EQ_U64(test, switch_proof_counts.rows_over, 0u);
    CHECK_EQ_U64(test, switch_proof_counts.calls_over, 0u);
}

uint32_t posting_switch_source_proof_row_page(uint32_t count) {
    switch_proof_row_count = 0u;
    switch_proof_counts.rows_over = 0u;
    for (uint32_t index = 0u; index < count; index++) {
        const switch_list_item item = {0};
        switch_proof_keep_row(&item);
    }
    return switch_proof_counts.rows_over;
}

uint32_t posting_switch_source_proof_call_page(uint32_t count) {
    channels_started started = {0};
    started.operation = CHANNELS_OP_SEND;
    switch_proof_call_count = 0u;
    switch_proof_call_over = 0u;
    for (uint32_t index = 0u; index < count; index++) {
        switch_proof_take_call(NULL, &started, 1u, index);
    }
    return switch_proof_call_over;
}

bool posting_switch_source_proof_call_matches_case(uint8_t item_kind, uint32_t item_revision,
                                                  uint8_t call_kind, uint32_t call_revision) {
    switch_list_item item = {0};
    switch_proof_call call = {0};
    item.kind = item_kind;
    item.revision = item_revision;
    call.kind = call_kind;
    call.revision = call_revision;
    return switch_proof_call_matches(&call, &item);
}

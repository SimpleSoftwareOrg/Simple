#include "systems/posting/system/tests/posting_kit_checks.h"
#include "systems/posting/system/tests/posting_names_kit.h"

#include <stdio.h>
#include <string.h>

const uint16_t POSTING_NAMES_FLAGS = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE;
const char POSTING_NAMES_SENT[] = "{\"ok\":true,\"result\":{\"message_id\":42}}";
const char POSTING_NAMES_WITNESS_NAME[] = "Hidden Lantern";
char posting_names_post[2 * EDITORIAL_ID_BYTES + 1];
char posting_names_night[2 * EDITORIAL_ID_BYTES + 1];

void posting_names_kit_hex(char *out, const uint8_t *bytes) {
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        (void)snprintf(out + 2u * index, 3u, "%02x", (unsigned)bytes[index]);
    }
}

void posting_names_kit_event_hex(uint32_t event_num, char *out) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    posting_bench_id(event_id, 0x20u, event_num);
    posting_names_kit_hex(out, event_id);
}

void posting_names_kit_events_from(char *out, size_t cap, const char *const *ids, uint32_t count) {
    size_t used = 0;
    if (count == 0u) {
        (void)snprintf(out, cap, ",\"events\":[]");
        return;
    }
    (void)snprintf(out, cap, ",\"events\":[");
    used = strlen(out);
    for (uint32_t index = 0; index < count && used < cap; index++) {
        (void)snprintf(out + used, cap - used, "%s\"%s\"", index == 0u ? "" : ",", ids[index]);
        used = strlen(out);
    }
    if (used < cap) {
        (void)snprintf(out + used, cap - used, "]");
    }
}

void posting_names_kit_note_post(ctest_t *test) {
    const posts_state *posts = posting_bench_posts(approval_kit_bench());
    posting_names_post[0] = '\0';
    for (uint32_t index = 0; index < posts->count; index++) {
        if (posting_approval_has_no_event(posts->entries[index].event_id)) {
            posting_names_kit_hex(posting_names_post, posts->entries[index].post_id);
        }
    }
    posting_kit_true(test, posting_names_post[0] != '\0', __LINE__);
}

bool posting_names_kit_compose(ctest_t *test, const char *events) {
    static char args[1024];
    (void)snprintf(args, sizeof args,
                   "{\"key\":\"week\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,"
                   "\"text\":\"Tickets are out\"%s}",
                   (long long)POSTING_NAMES_WEEK, events);
    return approval_kit_tool(test, POSTING_NAMES_COMPOSE, args);
}

bool posting_names_kit_compose_numbered(ctest_t *test, uint32_t number, int64_t start_utc, const char *events) {
    static char args[1024];
    (void)snprintf(args, sizeof args,
                   "{\"key\":\"more%u\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,"
                   "\"text\":\"Tickets are out\"%s}",
                   number, (long long)start_utc, events);
    return approval_kit_tool(test, POSTING_NAMES_COMPOSE, args);
}

void posting_names_kit_open(ctest_t *test) {
    uint8_t night[EDITORIAL_ID_BYTES];
    approval_kit_open(test, 1u, POSTING_NAMES_FLAGS);
    approval_kit_event(test, POSTING_NAMES_FAR, POSTING_NAMES_PUBLISHED);
    posting_bench_id(night, 0x20u, APPROVAL_KIT_EVENT);
    posting_names_kit_hex(posting_names_night, night);
}

void posting_names_kit_witness(ctest_t *test) {
    approval_kit_event_until_of(test, POSTING_NAMES_WITNESS, POSTING_NAMES_FAR + POSTING_NAMES_DAY,
                                POSTING_NAMES_HIDDEN);
    approval_kit_name_of(test, POSTING_NAMES_WITNESS, POSTING_NAMES_WITNESS_NAME);
}

const char *posting_names_kit_events(void) {
    static char events[64];
    (void)snprintf(events, sizeof events, ",\"events\":[\"%s\"]", posting_names_night);
    return events;
}

void posting_names_kit_start_bare(ctest_t *test) {
    posting_names_kit_open(test);
    posting_kit_true(test, posting_names_kit_compose(test, ""), __LINE__);
    posting_names_kit_note_post(test);
}

void posting_names_kit_start_named(ctest_t *test) {
    posting_names_kit_open(test);
    posting_kit_true(test, posting_names_kit_compose(test, posting_names_kit_events()), __LINE__);
    posting_names_kit_note_post(test);
}

bool posting_names_kit_tool(ctest_t *test, uint16_t tool, const char *more) {
    static char args[1024];
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"%s}", posting_names_post, more);
    return approval_kit_tool(test, tool, args);
}

bool posting_names_kit_hash(ctest_t *test, char *out) {
    static const char label[] = "content_hash: ";
    const char *found;
    posting_kit_true(test, posting_names_kit_tool(test, POSTING_TOOL_SHOW, ""), __LINE__);
    found = strstr(approval_kit_reply(), label);
    if (found == NULL) return false;
    (void)snprintf(out, POSTING_NAMES_HASH_TEXT, "%.64s", found + strlen(label));
    return true;
}

bool posting_names_kit_approve(ctest_t *test) {
    char hash[POSTING_NAMES_HASH_TEXT];
    char more[96];
    if (!posting_names_kit_hash(test, hash)) return false;
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%s\"", hash);
    return posting_names_kit_tool(test, POSTING_TOOL_APPROVE, more);
}

bool posting_names_kit_approve_period(ctest_t *test, int64_t from_utc, int64_t to_utc, const char *hash) {
    static char args[512];
    (void)snprintf(args, sizeof args,
                   "{\"from_utc\":%lld,\"to_utc\":%lld,\"items\":[{\"post_id\":\"%s\",\"content_hash\":\"%s\"}]}",
                   (long long)from_utc, (long long)to_utc, posting_names_post, hash);
    return approval_kit_tool(test, POSTING_TOOL_APPROVE_PERIOD, args);
}

void posting_names_kit_plan(ctest_t *test) {
    posting_kit_true(test, posting_names_kit_approve(test), __LINE__);
    posting_kit_true(test, posting_names_kit_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""), __LINE__);
}

void posting_names_kit_send(ctest_t *test) {
    posting_names_kit_plan(test);
    approval_kit_run_to_call(test);
    posting_kit_u64(test, approval_kit_calls(), 1u, __LINE__);
    approval_kit_answer(test, POSTING_NAMES_SENT);
    posting_kit_u64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1u, __LINE__);
}

bool posting_names_kit_alerts_say(ctest_t *test, const char *needle) {
    posting_kit_true(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"), __LINE__);
    return approval_kit_says(needle);
}

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/needs_you/needs_you.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"
#include "systems/venue/people/catalog/people_catalog.h"

enum {
    NEED_SYS_OWNER = 1,
    NEED_SYS_APPROVER = 2,
    NEED_SYS_EDITOR = 3,
    NEED_SYS_VIEWER = 4,
    NEED_SYS_STRANGER = 5,
    NEED_SYS_SLOTS = 24,
    NEED_SYS_REPLY_CAP = 8192,
    NEED_SYS_SEEN_CAP = 128,
    NEED_SYS_MOMENTS = 500
};

typedef struct need_sys_parsed {
    uint32_t header_total;
    uint32_t owner_total;
    uint32_t approver_total;
    uint32_t editor_total;
    uint32_t seen_count;
    uint32_t reserved;
    char seen_posts[NEED_SYS_SEEN_CAP][33];
} need_sys_parsed;

typedef struct need_sys_env {
    posting_bench bench;
    needs_you_room room;
    char reply[NEED_SYS_REPLY_CAP];
    unsigned char call_buf[256];
    uint8_t rev[NEED_SYS_SLOTS];
    uint8_t state[NEED_SYS_SLOTS];
    uint64_t seed;
    uint32_t now_s;
    uint32_t next_gen;
    need_sys_parsed parsed;
} need_sys_env;

static need_sys_env need_sys;
static const char NEED_SYS_OWNER_EMAIL[] = "owner@venue-example.test";

static uint64_t need_sys_rand(void) {
    uint64_t value = need_sys.seed;
    value ^= value << 13;
    value ^= value >> 7;
    value ^= value << 17;
    need_sys.seed = value;
    return value;
}

static const void *need_sys_state(const char *selector) {
    uint32_t bytes = 0u;
    uint16_t idx = evplan_selector_named(&need_sys.bench.plan, 0u, selector);
    return evplan_state(&need_sys.bench.plan, 0u, idx, &bytes);
}

static void need_sys_grant_editor(ctest_t *test, uint32_t person, uint8_t role) {
    editorial_posting_editor_set event = {.person = person, .role = role};
    CHECK_EQ_I64(test, posting_bench_step(&need_sys.bench, EDITORIAL_POSTING_EDITOR_SET, &event, sizeof event),
                 EVSTEP_DONE);
}

static void need_sys_grant_approver(ctest_t *test, uint32_t person) {
    editorial_posting_approver_set event = {.person = person, .enabled = 1u};
    CHECK_EQ_I64(test, posting_bench_step(&need_sys.bench, EDITORIAL_POSTING_APPROVER_SET, &event, sizeof event),
                 EVSTEP_DONE);
}

static void need_sys_seed_owner(ctest_t *test) {
    unsigned char *buf = need_sys.call_buf;
    size_t mail_len = strlen(NEED_SYS_OWNER_EMAIL);
    people_added person = {0};
    people_owners_seeded seeded = {0};
    CHECK(test, mail_len < 64u);
    if (mail_len >= 64u) return;
    person = (people_added){.person = NEED_SYS_OWNER, .name_bytes = 5u, .email_bytes = (uint8_t)mail_len};
    seeded = (people_owners_seeded){.count = 1u, .email_1_bytes = (uint8_t)mail_len};
    memcpy(buf, &person, sizeof person);
    memcpy(buf + sizeof person, "Owner", 5u);
    memcpy(buf + sizeof person + 5u, NEED_SYS_OWNER_EMAIL, mail_len);
    CHECK_EQ_I64(test, posting_bench_routed(&need_sys.bench, POSTING_FOREIGN_PEOPLE_ADDED, buf,
                                            (uint32_t)(sizeof person + 5u + mail_len)), EVSTEP_DONE);
    memcpy(buf, &seeded, sizeof seeded);
    memcpy(buf + sizeof seeded, NEED_SYS_OWNER_EMAIL, mail_len);
    CHECK_EQ_I64(test, posting_bench_routed(&need_sys.bench, POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, buf,
                                            (uint32_t)(sizeof seeded + mail_len)), EVSTEP_DONE);
}

static void need_sys_open(ctest_t *test, uint64_t seed) {
    e2e_chan_spec chan = {.channel = 1u, .mode = 1u, .outcome_class = 2u, .service = 1u, .flags = 0u};
    memset(&need_sys.rev, 0, sizeof need_sys.rev);
    memset(&need_sys.state, 0, sizeof need_sys.state);
    need_sys.seed = seed;
    need_sys.now_s = 0u;
    need_sys.next_gen = 1u;
    CHECK(test, e2e_open(&need_sys.bench));
    CHECK_EQ_I64(test, e2e_set_channel(&need_sys.bench, &chan), EVSTEP_DONE);
    need_sys_seed_owner(test);
    need_sys_grant_editor(test, NEED_SYS_OWNER, POSTING_ROLE_EDITOR);
    need_sys_grant_approver(test, NEED_SYS_OWNER);
    need_sys_grant_editor(test, NEED_SYS_APPROVER, POSTING_ROLE_READER);
    need_sys_grant_approver(test, NEED_SYS_APPROVER);
    need_sys_grant_editor(test, NEED_SYS_EDITOR, POSTING_ROLE_EDITOR);
    need_sys_grant_editor(test, NEED_SYS_VIEWER, POSTING_ROLE_READER);
}

static bool need_sys_call_alerts(ctest_t *test, uint32_t person, uint32_t offset, uint8_t *is_error) {
    char args[64];
    int written = snprintf(args, sizeof args, "{\"offset\":%u,\"limit\":16}", offset);
    call_request request = {.ticket = {.conn = 100u, .person = person, .tool = POSTING_TOOL_ALERTS, .caller = 1u},
                            .address = {.system = 1u, .slot = EDITORIAL_SCOPE}};
    const posting_bench_record *record;
    call_reply reply;
    core_buf_t out_buf;
    if (written <= 0 || (size_t)written >= sizeof args) return false;
    request.args_bytes = (uint32_t)written;
    memcpy(need_sys.call_buf, &request, sizeof request);
    memcpy(need_sys.call_buf + sizeof request, args, (size_t)written);
    CHECK_EQ_I64(test, posting_bench_routed(&need_sys.bench, POSTING_FOREIGN_CALL_REQUEST_7, need_sys.call_buf,
                                            (uint32_t)(sizeof request + (size_t)written)), EVSTEP_DONE);
    record = posting_bench_first_kind(&need_sys.bench, EDITORIAL_CALL_REPLY);
    need_sys.reply[0] = '\0';
    if (record == NULL || record->head.len < CALL_REPLY_BYTES) return false;
    memcpy(&reply, record->payload, sizeof reply);
    *is_error = reply.is_error;
    if (!core_buf_init(&out_buf, need_sys.reply, sizeof need_sys.reply - 1u)) return false;
    if (rows_render(record->payload + sizeof reply, record->head.len - CALL_REPLY_BYTES, &out_buf) != ROWS_RENDERED) return false;
    need_sys.reply[out_buf.len] = '\0';
    return true;
}

static uint32_t need_sys_parse_u32(const char *line, const char *key) {
    const char *found = strstr(line, key);
    unsigned long value = 0ul;
    if (found == NULL) return 0u;
    value = strtoul(found + strlen(key), NULL, 10);
    return value > UINT32_MAX ? 0u : (uint32_t)value;
}

static bool need_sys_seen_post(need_sys_parsed *parsed, const char *line, const char *key) {
    const char *found = strstr(line, key);
    if (found == NULL) return false;
    found += strlen(key);
    for (uint32_t idx = 0u; idx < parsed->seen_count; idx++) {
        if (strncmp(parsed->seen_posts[idx], found, 32u) == 0) return true;
    }
    if (parsed->seen_count < NEED_SYS_SEEN_CAP) {
        memcpy(parsed->seen_posts[parsed->seen_count], found, 32u);
        parsed->seen_posts[parsed->seen_count][32] = '\0';
        parsed->seen_count += 1u;
    }
    return false;
}

static bool need_sys_action_is(const char *line, const char *name) {
    const char *found = strstr(line, " action=");
    size_t name_len = strlen(name);
    if (found == NULL) return false;
    found += 8u;
    return strncmp(found, name, name_len) == 0 && (found[name_len] == ' ' || found[name_len] == '\0');
}

static void need_sys_add_role(need_sys_parsed *parsed, const char *line, uint32_t count) {
    bool is_owner_only = need_sys_action_is(line, "rule_set") || need_sys_action_is(line, "switch_set") ||
                         need_sys_action_is(line, "refresh_auth") || need_sys_action_is(line, "route_ids_set");
    bool is_approver = need_sys_action_is(line, "approve") || need_sys_action_is(line, "resolve") ||
                       need_sys_action_is(line, "clear");
    parsed->owner_total += count;
    if (is_owner_only) return;
    if (is_approver) parsed->approver_total += count;
    else parsed->editor_total += count;
}

static bool need_sys_parse_draft(need_sys_parsed *parsed, const char *line) {
    if (strncmp(line, "alert kind=drafts_wait ", 23u) == 0) {
        uint32_t count = need_sys_parse_u32(line, " count=");
        parsed->owner_total += count;
        parsed->approver_total += count;
        return true;
    }
    if (strncmp(line, "alert kind=draft_wait ", 22u) == 0) {
        if (strstr(line, " post_id=") == NULL || !need_sys_seen_post(parsed, line, " post_id=")) {
            parsed->owner_total += 1u;
            parsed->approver_total += 1u;
        }
        return true;
    }
    return false;
}

static bool need_sys_dup_subject(need_sys_parsed *parsed, const char *line) {
    if (strncmp(line, "alert kind=no_destination ", 26u) == 0 ||
        strncmp(line, "alert kind=held_back ", 21u) == 0) {
        return need_sys_seen_post(parsed, line, " subject=");
    }
    return false;
}

static void need_sys_parse_line(need_sys_parsed *parsed, const char *line) {
    if (strncmp(line, "alert ", 6u) != 0) return;
    if (strstr(line, " severity=info") != NULL) return;
    if (need_sys_parse_draft(parsed, line)) return;
    if (strstr(line, " post_id=") != NULL && need_sys_seen_post(parsed, line, " post_id=")) return;
    if (need_sys_dup_subject(parsed, line)) return;
    need_sys_add_role(parsed, line, 1u);
}

static void need_sys_parse_page(need_sys_parsed *parsed, bool is_first) {
    char *cursor = need_sys.reply;
    if (is_first && strncmp(cursor, "alerts: ", 8u) == 0) {
        parsed->header_total = need_sys_parse_u32(cursor, "alerts: ");
    }
    while (*cursor != '\0') {
        char *end = strchr(cursor, '\n');
        if (end != NULL) *end = '\0';
        need_sys_parse_line(parsed, cursor);
        if (end == NULL) break;
        cursor = end + 1;
    }
}

static void need_sys_collect_alerts(ctest_t *test, need_sys_parsed *parsed) {
    uint8_t is_error = 0u;
    memset(parsed, 0, sizeof *parsed);
    CHECK(test, need_sys_call_alerts(test, NEED_SYS_OWNER, 0u, &is_error));
    CHECK_EQ_U64(test, is_error, 0u);
    need_sys_parse_page(parsed, true);
    for (uint32_t offset = 16u; offset < parsed->header_total; offset += 16u) {
        CHECK(test, need_sys_call_alerts(test, NEED_SYS_OWNER, offset, &is_error));
        CHECK_EQ_U64(test, is_error, 0u);
        need_sys_parse_page(parsed, false);
    }
}

static void need_sys_load_view(posting_view_facts *view, needs_you_facts *facts) {
    *view = (posting_view_facts){
        .posts = posting_bench_posts(&need_sys.bench),
        .pubs = posting_bench_pubs(&need_sys.bench),
        .drafting = posting_bench_drafting(&need_sys.bench),
        .alerts = posting_bench_alerts(&need_sys.bench),
        .marks = posting_bench_marks(&need_sys.bench),
        .content = posting_bench_content(&need_sys.bench),
        .follow = need_sys_state("editorial.pub_follow"),
        .rules = posting_bench_rules(&need_sys.bench),
        .week_batch = need_sys_state("editorial.week_batch"),
        .schedule = posting_bench_schedule(&need_sys.bench),
        .owners = need_sys_state("editorial.setup_owners"),
        .now_utc = (int64_t)POSTING_BENCH_START_UTC + (int64_t)need_sys.now_s,
    };
    *facts = (needs_you_facts){.view = view, .access = need_sys_state("editorial.posting_access"), .room = &need_sys.room};
}

static void need_sys_check_role(ctest_t *test, const needs_you_facts *facts, uint32_t person, uint32_t expect) {
    needs_you_out result;
    needs_you_count(facts, person, &result);
    CHECK_EQ_U64(test, result.total, expect);
    if (person == NEED_SYS_STRANGER) CHECK_EQ_I64(test, result.first_utc, 0);
}

static void need_sys_check_moment(ctest_t *test) {
    posting_view_facts view;
    needs_you_facts facts;
    need_sys_parsed *parsed = &need_sys.parsed;
    need_sys_collect_alerts(test, parsed);
    need_sys_load_view(&view, &facts);
    need_sys_check_role(test, &facts, NEED_SYS_OWNER, parsed->owner_total);
    need_sys_check_role(test, &facts, NEED_SYS_APPROVER, parsed->approver_total);
    need_sys_check_role(test, &facts, NEED_SYS_EDITOR, parsed->editor_total);
    need_sys_check_role(test, &facts, NEED_SYS_VIEWER, 0u);
    need_sys_check_role(test, &facts, NEED_SYS_STRANGER, 0u);
}

static void need_sys_do_draft(ctest_t *test, uint32_t slot, posting_bench_call *call) {
    need_sys.rev[slot] += 1u;
    call->rev = need_sys.rev[slot];
    CHECK_EQ_I64(test, posting_bench_draft(&need_sys.bench, call), EVSTEP_DONE);
    need_sys.state[slot] = 1u;
}

static void need_sys_step_world(ctest_t *test) {
    uint64_t roll = need_sys_rand();
    uint32_t slot = (uint32_t)(roll % NEED_SYS_SLOTS);
    uint32_t choice = (uint32_t)((roll >> 8) % 5u);
    posting_bench_call call = {.num = slot + 1u, .rev = need_sys.rev[slot], .text = "Draft text",
                               .person = NEED_SYS_EDITOR, .actor = 1u};
    if (choice == 0u && need_sys.state[slot] == 0u) {
        need_sys_do_draft(test, slot, &call);
    } else if (choice == 1u && need_sys.state[slot] == 1u) {
        call.actor = 2u;
        call.person = NEED_SYS_APPROVER;
        CHECK_EQ_I64(test, posting_bench_approve(&need_sys.bench, &call), EVSTEP_DONE);
        need_sys.state[slot] = 2u;
    } else if (choice == 2u && need_sys.state[slot] == 1u) {
        call.actor = 2u;
        CHECK_EQ_I64(test, posting_bench_reject(&need_sys.bench, &call), EVSTEP_DONE);
        need_sys.state[slot] = 0u;
    } else if (choice == 3u && need_sys.state[slot] == 2u) {
        call.actor = 2u;
        CHECK_EQ_I64(test, posting_bench_withdraw(&need_sys.bench, &call), EVSTEP_DONE);
        need_sys.state[slot] = 0u;
    } else {
        uint32_t step_s = (uint32_t)((roll >> 16) % 600u) + 1u;
        need_sys.now_s += step_s;
        CHECK_EQ_I64(test, posting_bench_tick(&need_sys.bench, step_s), EVSTEP_DONE);
    }
}

static void need_sys_run_slice(ctest_t *test, uint64_t seed) {
    uint8_t is_error = 0u;
    need_sys_open(test, seed);
    CHECK(test, need_sys_call_alerts(test, NEED_SYS_STRANGER, 0u, &is_error));
    CHECK_EQ_U64(test, is_error, 1u);
    CHECK(test, need_sys_call_alerts(test, NEED_SYS_VIEWER, 0u, &is_error));
    CHECK_EQ_U64(test, is_error, 0u);
    for (uint32_t moment = 0u; moment < NEED_SYS_MOMENTS; moment++) {
        need_sys_step_world(test);
        need_sys_check_moment(test);
    }
}

static void t_played_moments_slice_one(ctest_t *test) {
    need_sys_run_slice(test, 0x1111222233334444ull);
}

static void t_played_moments_slice_two(ctest_t *test) {
    need_sys_run_slice(test, 0x2222333344445555ull);
}

static void t_played_moments_slice_three(ctest_t *test) {
    need_sys_run_slice(test, 0x3333444455556666ull);
}

static void t_played_moments_slice_four(ctest_t *test) {
    need_sys_run_slice(test, 0x4444555566667777ull);
}

CTEST_SUITE("posting_needs_you_system",
            {"played_moments_slice_one", t_played_moments_slice_one},
            {"played_moments_slice_two", t_played_moments_slice_two},
            {"played_moments_slice_three", t_played_moments_slice_three},
            {"played_moments_slice_four", t_played_moments_slice_four})

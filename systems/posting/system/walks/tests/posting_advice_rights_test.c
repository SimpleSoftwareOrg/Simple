#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/system/walks/tests/posting_advice_kit.h"

enum {
    RIGHTS_STRANGER = 30,
    RIGHTS_READER = 21,
    RIGHTS_EDITOR = 22,
    RIGHTS_APPROVER = 23,
    RIGHTS_OWNER = APPROVAL_KIT_PERSON
};

static const char RIGHTS_LINE_APPROVER[] = "You cannot approve or resolve: ask one of the approvers.\n";
static const char RIGHTS_LINE_OWNER[] = "You cannot change the channel's settings: ask one of the owners.\n";

static uint32_t advice_rights_denied;
static char advice_rights_reply[WALK_REPLY];
static char advice_rights_args[256];

static void advice_rights_decode_reply(const posting_bench_record *record) {
    uint32_t tail_len = record->head.len - (uint32_t)sizeof(call_reply);
    core_buf_t out_buf;
    if (tail_len == 0u) return;
    (void)core_buf_init(&out_buf, advice_rights_reply, sizeof advice_rights_reply - 1u);
    if (rows_render(record->payload + sizeof(call_reply), tail_len, &out_buf) == ROWS_RENDERED) {
        advice_rights_reply[out_buf.len] = '\0';
    }
}

static bool advice_rights_call_as(ctest_t *test, uint32_t person, uint16_t tool, const char *args) {
    static _Alignas(8) unsigned char room[CALL_REQUEST_BYTES + 256u];
    const posting_bench_record *record;
    call_reply reply;
    size_t alen = strlen(args);
    call_request req = {
        .ticket = {.conn = 9100u, .person = person, .tool = tool, .caller = 1u},
        .starts = 1u,
        .address = {.system = 1u, .slot = EDITORIAL_SCOPE},
        .args_bytes = (uint32_t)alen
    };
    advice_rights_reply[0] = '\0';
    memcpy(room, &req, sizeof req);
    memcpy(room + sizeof req, args, alen);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALL_REQUEST_7,
                                            room, (uint32_t)(sizeof req + alen)), EVSTEP_DONE);
    record = posting_bench_first_kind(approval_kit_bench(), EDITORIAL_CALL_REPLY);
    if (record == NULL || record->head.len < sizeof reply) return false;
    memcpy(&reply, record->payload, sizeof reply);
    advice_rights_decode_reply(record);
    return reply.is_error == 0u;
}

static bool advice_rights_call(ctest_t *test, uint16_t tool, const char *args) {
    return advice_rights_call_as(test, ADVICE_EDITOR_PERSON, tool, args);
}

static void advice_rights_seed_owner(ctest_t *test) {
    static const char words[] = "Ownerowner@example.test";
    static _Alignas(8) unsigned char room[sizeof(people_owners_seeded) + sizeof(people_added) + sizeof words];
    const people_added person = {.person = RIGHTS_OWNER, .name_bytes = 5u, .email_bytes = sizeof words - 6u};
    const people_owners_seeded owners = {.count = 1u, .email_1_bytes = sizeof words - 6u};
    memcpy(room, &person, sizeof person);
    memcpy(room + sizeof person, words, sizeof words - 1u);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_PEOPLE_ADDED, room,
                                            (uint32_t)(sizeof person + sizeof words - 1u)), EVSTEP_DONE);
    memcpy(room, &owners, sizeof owners);
    memcpy(room + sizeof owners, words + 5, sizeof words - 6u);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, room,
                                            (uint32_t)(sizeof owners + sizeof words - 6u)), EVSTEP_DONE);
}

static void advice_rights_seed_people(ctest_t *test) {
    editorial_posting_editor_set reader = {.person = RIGHTS_READER, .role = POSTING_ROLE_READER};
    editorial_posting_editor_set editor = {.person = RIGHTS_EDITOR, .role = POSTING_ROLE_EDITOR};
    editorial_posting_editor_set approver_role = {.person = RIGHTS_APPROVER, .role = POSTING_ROLE_READER};
    editorial_posting_approver_set approver = {.person = RIGHTS_APPROVER, .enabled = 1u};
    advice_rights_seed_owner(test);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_POSTING_EDITOR_SET,
                                          &reader, sizeof reader), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_POSTING_EDITOR_SET,
                                          &editor, sizeof editor), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_POSTING_EDITOR_SET,
                                          &approver_role, sizeof approver_role), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_POSTING_APPROVER_SET,
                                          &approver, sizeof approver), EVSTEP_DONE);
}

static void advice_rights_probe(ctest_t *test, const char *history, uint16_t source_tool) {
    static const char *const GATED[] = {"call approve", "approve it", "call resolve", "route_ids_set"};
    static const uint16_t TOOLS[] = {POSTING_TOOL_APPROVE, POSTING_TOOL_APPROVE, POSTING_TOOL_RESOLVE, 13u};
    editorial_posting_editor_set editor = {.person = ADVICE_EDITOR_PERSON, .role = 2u};
    static char reply_copy[WALK_REPLY];
    if (!walk_play(test, history)) return;
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_POSTING_EDITOR_SET,
                                          &editor, sizeof editor), EVSTEP_DONE);
    if (source_tool == POSTING_TOOL_SHOW) (void)walk_post_tool(test, POSTING_TOOL_SHOW, "");
    else (void)approval_kit_tool(test, source_tool, "{}");
    (void)snprintf(reply_copy, sizeof reply_copy, "%s", approval_kit_reply());
    for (size_t index = 0u; index < sizeof GATED / sizeof GATED[0]; index++) {
        if (strstr(reply_copy, GATED[index]) == NULL) continue;
        if (!advice_rights_call(test, TOOLS[index], "{}")) {
            advice_rights_denied += 1u;
            (void)fprintf(stderr, "EDITOR_DENIED hist='%s' tool=%u advises='%s'\n",
                          history, (unsigned)source_tool, GATED[index]);
        }
    }
}

static bool advice_rights_has_any_approver_word(const char *text) {
    return strstr(text, "action=approve") != NULL || strstr(text, "action=resolve") != NULL ||
           strstr(text, "action=clear") != NULL || strstr(text, "call approve") != NULL ||
           strstr(text, "approve it") != NULL || strstr(text, "approve this") != NULL ||
           strstr(text, "then approve") != NULL || strstr(text, "call resolve") != NULL;
}

static bool advice_rights_has_any_owner_word(const char *text) {
    return strstr(text, "route_ids_set") != NULL || strstr(text, "switch_set") != NULL ||
           strstr(text, "channel_set") != NULL || strstr(text, "rule_set") != NULL;
}

typedef struct advice_rights_expect {
    const char *owner_reply;
    const char *role_reply;
    const char *tag;
    uint32_t person;
    uint16_t tool;
    uint8_t reserved[2];
} advice_rights_expect;

static void advice_rights_check_order(ctest_t *test, const char *role_reply,
                                      bool has_appr, bool has_owner) {
    if (has_appr && has_owner) {
        CHECK(test, strstr(role_reply, RIGHTS_LINE_APPROVER) < strstr(role_reply, RIGHTS_LINE_OWNER));
    }
}

static void advice_rights_check_lines(ctest_t *test, const advice_rights_expect *item) {
    bool has_appr_line = strstr(item->role_reply, RIGHTS_LINE_APPROVER) != NULL;
    bool has_owner_line = strstr(item->role_reply, RIGHTS_LINE_OWNER) != NULL;
    bool want_appr = item->person != RIGHTS_APPROVER && advice_rights_has_any_approver_word(item->owner_reply);
    bool want_owner = advice_rights_has_any_owner_word(item->owner_reply);
    if (item->person == RIGHTS_APPROVER) CHECK(test, !has_appr_line);
    if (want_appr != has_appr_line) {
        (void)fprintf(stderr, "APPR_LINE_MISMATCH %s want=%d got=%d owner=%.240s\n",
                      item->tag, want_appr, has_appr_line, item->owner_reply);
        CHECK(test, false);
    }
    if (want_owner != has_owner_line) {
        (void)fprintf(stderr, "OWNER_LINE_MISMATCH %s want=%d got=%d\n", item->tag, want_owner, has_owner_line);
        CHECK(test, false);
    }
    advice_rights_check_order(test, item->role_reply, has_appr_line, has_owner_line);
}

static void advice_rights_check_footer(ctest_t *test, const advice_rights_expect *item) {
    bool has_appr_line = strstr(item->role_reply, RIGHTS_LINE_APPROVER) != NULL;
    bool has_owner_line = strstr(item->role_reply, RIGHTS_LINE_OWNER) != NULL;
    if (item->person == RIGHTS_STRANGER || item->person == RIGHTS_OWNER ||
        (item->person == RIGHTS_READER && item->tool == POSTING_TOOL_SCHEDULE)) {
        CHECK(test, !has_appr_line);
        CHECK(test, !has_owner_line);
        return;
    }
    advice_rights_check_lines(test, item);
}

static void advice_rights_args_for(uint16_t tool, const char *post_hex) {
    if (tool == POSTING_TOOL_SHOW) {
        (void)snprintf(advice_rights_args, sizeof advice_rights_args, "{\"post_id\":\"%s\"}", post_hex);
    } else if (tool == POSTING_TOOL_SCHEDULE) {
        (void)snprintf(advice_rights_args, sizeof advice_rights_args,
                       "{\"post_id\":\"%s\",\"at\":\"now\"}", post_hex);
    } else {
        (void)snprintf(advice_rights_args, sizeof advice_rights_args, "{}");
    }
}

static void advice_rights_check_cell(ctest_t *test, const char *history, uint16_t tool, const char *post_hex) {
    static const uint32_t ROLES[] = {
        RIGHTS_STRANGER, RIGHTS_READER, RIGHTS_EDITOR, RIGHTS_APPROVER
    };
    static char owner_snap[WALK_REPLY];
    char tag[64];
    advice_rights_args_for(tool, post_hex);
    (void)advice_rights_call_as(test, RIGHTS_OWNER, tool, advice_rights_args);
    (void)snprintf(owner_snap, sizeof owner_snap, "%s", advice_rights_reply);
    CHECK(test, strstr(owner_snap, RIGHTS_LINE_APPROVER) == NULL);
    CHECK(test, strstr(owner_snap, RIGHTS_LINE_OWNER) == NULL);
    for (size_t role_idx = 0u; role_idx < 4u; role_idx++) {
        uint32_t person = ROLES[role_idx];
        bool allowed = advice_rights_call_as(test, person, tool, advice_rights_args);
        advice_rights_expect item = {
            .owner_reply = owner_snap, .role_reply = advice_rights_reply,
            .tag = tag, .person = person, .tool = tool
        };
        (void)snprintf(tag, sizeof tag, "hist=%s tool=%u person=%u", history, (unsigned)tool, (unsigned)person);
        if (person == RIGHTS_STRANGER) {
            CHECK(test, !allowed);
            if (post_hex[0] != '\0') CHECK(test, strstr(advice_rights_reply, post_hex) == NULL);
        }
        advice_rights_check_footer(test, &item);
    }
}

static void advice_rights_check_history(ctest_t *test, const char *history, bool empty_sys) {
    static const uint16_t TOOLS[] = {
        POSTING_TOOL_SHOW, POSTING_TOOL_WAITING, POSTING_TOOL_WAITING_ALL,
        POSTING_TOOL_ALERTS, POSTING_TOOL_SCHEDULE
    };
    char post_hex[WALK_HEX];
    post_hex[0] = '\0';
    if (empty_sys) {
        approval_kit_open(test, 1u, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    } else {
        CHECK(test, walk_play(test, history));
        walk_name_post(post_hex);
    }
    advice_rights_seed_people(test);
    for (size_t index = 0u; index < sizeof TOOLS / sizeof TOOLS[0]; index++) {
        advice_rights_check_cell(test, empty_sys ? "empty" : history, TOOLS[index], post_hex);
    }
}

static void t_advice_editor_advised_calls(ctest_t *test) {
    static const char *const HISTORIES[] = {"", "h", "Z", "n", "l", "lwx", "lwf", "nd", "lV", "hl", "lea", "m"};
    advice_rights_denied = 0u;
    for (size_t index = 0u; index < sizeof HISTORIES / sizeof HISTORIES[0]; index++) {
        advice_rights_probe(test, HISTORIES[index], POSTING_TOOL_SHOW);
        advice_rights_probe(test, HISTORIES[index], POSTING_TOOL_ALERTS);
        advice_rights_probe(test, HISTORIES[index], POSTING_TOOL_WAITING);
    }
    CHECK_EQ_U64(test, advice_rights_denied, 4u);
}

static void t_advice_editor_refused_approve_directly(ctest_t *test) {
    editorial_posting_editor_set editor = {.person = ADVICE_EDITOR_PERSON, .role = 2u};
    CHECK(test, walk_play(test, "h"));
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_POSTING_EDITOR_SET,
                                          &editor, sizeof editor), EVSTEP_DONE);
    CHECK(test, !advice_rights_call(test, POSTING_TOOL_APPROVE, "{}"));
    CHECK(test, !advice_rights_call(test, POSTING_TOOL_RESOLVE, "{}"));
    CHECK(test, !advice_rights_call(test, 13u, "{}"));
}

static void t_advice_rights_matrix_basic(ctest_t *test) {
    advice_rights_check_history(test, "h", false);
    advice_rights_check_history(test, "m", false);
    advice_rights_check_history(test, "nd", false);
    advice_rights_check_history(test, "", true);
}

static void t_advice_rights_matrix_more(ctest_t *test) {
    advice_rights_check_history(test, "lwf", false);
    advice_rights_check_history(test, "lwx", false);
    advice_rights_check_history(test, "hs", false);
    advice_rights_check_history(test, "hd", false);
}

CTEST_SUITE("posting_advice_rights",
            {"editor_advised_calls", t_advice_editor_advised_calls},
            {"editor_refused_approve_directly", t_advice_editor_refused_approve_directly},
            {"rights_matrix_basic", t_advice_rights_matrix_basic},
            {"rights_matrix_more", t_advice_rights_matrix_more})

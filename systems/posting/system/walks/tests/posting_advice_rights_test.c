#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/posting/system/walks/tests/posting_advice_kit.h"

static uint32_t advice_rights_denied;

static bool advice_rights_call(ctest_t *test, uint16_t tool, const char *args) {
    static _Alignas(8) unsigned char room[CALL_REQUEST_BYTES + 128u];
    const posting_bench_record *record;
    call_reply reply;
    size_t alen = strlen(args);
    call_request req = {
        .ticket = {.conn = 9100u, .person = ADVICE_EDITOR_PERSON, .tool = tool, .caller = 1u},
        .starts = approval_kit_count(EV_KIND_STARTED),
        .address = {.system = 1u, .slot = EDITORIAL_SCOPE},
        .args_bytes = (uint32_t)alen
    };
    if (req.starts == 0u) req.starts = 1u;
    memcpy(room, &req, sizeof req);
    memcpy(room + sizeof req, args, alen);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALL_REQUEST_7,
                                            room, (uint32_t)(sizeof req + alen)), EVSTEP_DONE);
    record = posting_bench_first_kind(approval_kit_bench(), EDITORIAL_CALL_REPLY);
    if (record == NULL || record->head.len < sizeof reply) return false;
    memcpy(&reply, record->payload, sizeof reply);
    return reply.is_error == 0u;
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

static void t_advice_editor_advised_calls(ctest_t *test) {
    static const char *const HISTORIES[] = {"", "h", "Z", "n", "l", "lwx", "lwf", "nd", "lV", "hl", "lea", "m"};
    advice_rights_denied = 0u;
    for (size_t index = 0u; index < sizeof HISTORIES / sizeof HISTORIES[0]; index++) {
        advice_rights_probe(test, HISTORIES[index], POSTING_TOOL_SHOW);
        advice_rights_probe(test, HISTORIES[index], POSTING_TOOL_ALERTS);
        advice_rights_probe(test, HISTORIES[index], POSTING_TOOL_WAITING);
    }
    CHECK(test, advice_rights_denied > 0u);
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

CTEST_SUITE("posting_advice_rights",
            {"editor_advised_calls", t_advice_editor_advised_calls},
            {"editor_refused_approve_directly", t_advice_editor_refused_approve_directly})

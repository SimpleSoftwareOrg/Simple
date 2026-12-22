#include <string.h>

#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_compose/src/posting_compose_internal.h"

static const char COMPOSE_HEX_DIGITS[16] = "0123456789abcdef";

static void put_post(rows *builder, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    char shown[POSTING_COMPOSE_HEX_BYTES];
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        shown[index * 2u] = COMPOSE_HEX_DIGITS[(post_id[index] >> 4) & 0x0Fu];
        shown[index * 2u + 1u] = COMPOSE_HEX_DIGITS[post_id[index] & 0x0Fu];
    }
    rows_literal(builder, "post: ");
    rows_text(builder, 0, (core_str_t){.ptr = shown, .len = sizeof shown});
    rows_literal(builder, "\n");
}

static void put_limit(rows *builder, const posting_compose_answer *answer) {
    rows_literal(builder, "Refused: the text has ");
    rows_unsigned(builder, 0, answer->units);
    rows_literal(builder, " characters; the channel allows ");
    rows_unsigned(builder, 0, answer->limit);
    rows_literal(builder, ".\n");
}

static void fill_answer(rows *builder, const void *subject) {
    const posting_compose_answer *answer = subject;
    rows_begin(builder, 0);
    if (answer->limit > 0) put_limit(builder, answer);
    if (answer->words.len > 0) rows_text(builder, 0, answer->words);
    if (answer->post_id != NULL) put_post(builder, answer->post_id);
    if (answer->reason == POSTING_REASON_OK) {
        rows_literal(builder, "revision: 1\nnext: show the post, then approve it with the content hash shown\n");
    }
}

static void send_audit(const posting_compose_run *run, const posting_compose_answer *answer) {
    editorial_posting_audited audited;
    memset(&audited, 0, sizeof audited);
    if (answer->post_id != NULL) memcpy(audited.post_id, answer->post_id, EDITORIAL_ID_BYTES);
    audited.call_conn = run->call->ticket.conn;
    audited.person = run->call->ticket.person;
    audited.action = POSTING_TOOL_EDIT;
    audited.caller = run->call->ticket.caller;
    audited.outcome = answer->audit_outcome;
    audited.reason = answer->reason;
    (void)posting_compose_emit_audited(run->out, &audited);
}

void posting_compose_answer_call(const posting_compose_run *run, const posting_compose_answer *answer) {
    rows_reply reply = {.fill = fill_answer, .subject = answer, .is_error = answer->reason == POSTING_REASON_OK ? 0u : 1u};
    call_reply fixed;
    uint32_t tail_bytes = rows_prepare(&reply, run->call->ticket.conn, &fixed);
    unsigned char *tail;
    send_audit(run, answer);
    tail = posting_compose_emit_call_reply(run->out, &fixed, tail_bytes);
    if (tail == NULL) return;
    rows_fill(&reply, tail, tail_bytes);
    ev_commit(run->out);
}

void posting_compose_refuse(const posting_compose_run *run, uint8_t audit_outcome, uint8_t reason, const char *words) {
    posting_compose_answer answer = {.words = core_str_from_cstr(words), .audit_outcome = audit_outcome,
                                     .reason = reason};
    posting_compose_answer_call(run, &answer);
}

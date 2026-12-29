#include <string.h>

#include "lib/view/rows/rows.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"
#include "systems/posting/editorial/posting_compose/src/posting_compose_internal.h"

static const char COMPOSE_HEX_DIGITS[16] = "0123456789abcdef";

static void put_post_id(rows *builder, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    char shown[POSTING_COMPOSE_HEX_BYTES];
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        shown[index * 2u] = COMPOSE_HEX_DIGITS[(post_id[index] >> 4) & 0x0Fu];
        shown[index * 2u + 1u] = COMPOSE_HEX_DIGITS[post_id[index] & 0x0Fu];
    }
    rows_literal(builder, "post: ");
    rows_text(builder, 0, (core_str_t){.ptr = shown, .len = sizeof shown});
}

static void put_post(rows *builder, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    put_post_id(builder, post_id);
    rows_literal(builder, "\n");
}

static void put_picture_limits(rows *builder, const posting_compose_answer *answer) {
    rows_literal(builder, " characters, ");
    rows_unsigned(builder, 0, answer->units - answer->limit);
    rows_literal(builder, " over the ");
    rows_unsigned(builder, 0, answer->limit);
    rows_literal(builder, " this channel allows with a picture (");
    if (answer->bare_limit > 0) {
        rows_unsigned(builder, 0, answer->bare_limit);
        rows_literal(builder, " without), so shorten the text or leave out the picture.\n");
    } else {
        rows_literal(builder, "no limit without), so shorten the text or leave out the picture.\n");
    }
}

static void put_limit(rows *builder, const posting_compose_answer *answer) {
    rows_literal(builder, "Refused: the text has ");
    rows_unsigned(builder, 0, answer->units);
    if (answer->pictured) {
        put_picture_limits(builder, answer);
        return;
    }
    rows_literal(builder, " characters; the channel allows ");
    rows_unsigned(builder, 0, answer->limit);
    rows_literal(builder, ".\n");
}

static void put_picture(rows *builder, core_str_t address) {
    rows_literal(builder, "picture: ");
    rows_text(builder, 0, address);
    rows_literal(builder, "\n");
}

static void put_line(rows *builder, const posting_compose_line *line) {
    put_post_id(builder, line->post_id);
    rows_literal(builder, " channel=");
    if (line->channel_name.len > 0) rows_text(builder, 0, line->channel_name);
    else rows_unsigned(builder, 0, line->channel);
    rows_literal(builder, " lang=");
    rows_text(builder, 0, (core_str_t){.ptr = line->lang, .len = sizeof line->lang});
    rows_literal(builder, ": ");
    rows_text(builder, 0, core_str_from_cstr(line->clause));
    rows_literal(builder, "\n");
}

static void put_shared(rows *builder, const posting_compose_shared *shared) {
    rows_literal(builder, "The picture is replaced. It is used by ");
    rows_unsigned(builder, 0, shared->count);
    rows_literal(builder, " posts:\n");
    for (uint32_t index = 0; index < shared->count && index < POSTING_COMPOSE_LISTED; index++) {
        put_line(builder, &shared->lines[index]);
    }
    if (shared->count <= POSTING_COMPOSE_LISTED) return;
    rows_literal(builder, "and ");
    rows_unsigned(builder, 0, shared->count - POSTING_COMPOSE_LISTED);
    rows_literal(builder, " more posts with this key\n");
}

static void put_stored(rows *builder, core_str_t text) {
    rows_literal(builder, "The text as stored:\n");
    rows_text(builder, 0, text);
}

static void put_two_digits(rows *builder, uint32_t value) {
    if (value < 10u) rows_literal(builder, "0");
    rows_unsigned(builder, 0, value);
}

static void put_day(rows *builder, int32_t local_day) {
    int32_t year = 0;
    uint8_t month = 0;
    uint8_t day = 0;
    posting_zone_civil_from_day(local_day, &year, &month, &day);
    rows_unsigned(builder, 0, (uint32_t)year);
    rows_literal(builder, "-");
    put_two_digits(builder, month);
    rows_literal(builder, "-");
    put_two_digits(builder, day);
}

static void put_watched(rows *builder, const posting_compose_answer *answer) {
    const int32_t first = rules_local_day(answer->zone, answer->watch_start_utc);
    rows_literal(builder, "followed: a change to an event of ");
    put_day(builder, first);
    rows_literal(builder, " to ");
    put_day(builder, first + POSTING_COMPOSE_WATCHED_DAYS - 1);
    if (answer->named > 0) rows_literal(builder, answer->named == 1u ? " or to the event named in `events`" : " or to one of the events named in `events`");
    rows_literal(builder, answer->watch_full ? " holds this post until it is approved again (alerts cannot name the event: 32 other posts are listed)\n"
                                              : " holds this post until it is approved again, and is listed in alerts\n");
}

static void put_extra(rows *builder, const posting_compose_answer *answer) {
    if (answer->next.len > 0) rows_text(builder, 0, answer->next);
    if (answer->zone != NULL) put_watched(builder, answer);
    if (answer->asks.len > 0) rows_text(builder, 0, answer->asks);
    if (answer->stored.len > 0) put_stored(builder, answer->stored);
    if (answer->week_text.len > 0) rows_text(builder, 0, answer->week_text);
}

static void fill_answer(rows *builder, const void *subject) {
    const posting_compose_answer *answer = subject;
    rows_begin(builder, 0);
    if (answer->limit > 0) put_limit(builder, answer);
    if (answer->words.len > 0) rows_text(builder, 0, answer->words);
    if (answer->shared != NULL) put_shared(builder, answer->shared);
    if (answer->post_id != NULL) put_post(builder, answer->post_id);
    if (answer->created) rows_literal(builder, "revision: 1\n");
    if (answer->picture.len > 0) put_picture(builder, answer->picture);
    put_extra(builder, answer);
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

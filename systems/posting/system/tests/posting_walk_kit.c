#include "systems/posting/system/tests/posting_walk_kit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/channels/catalog/channels_catalog.h"

enum { WALK_BODY = 256 };

static walk_world walk_state;

walk_world *walk_now(void) {
    return &walk_state;
}

void walk_note(uint32_t rule, const char *words, const char *more) {
    walk_finding *finding;
    if (walk_state.finding_count >= WALK_FINDINGS) return;
    finding = &walk_state.findings[walk_state.finding_count++];
    finding->rule = rule;
    (void)snprintf(finding->words, sizeof finding->words, "%s%.250s", words, more);
}

static walk_message *walk_message_of(uint32_t number) {
    for (uint32_t index = 0; index < walk_state.message_count; index++) {
        if (walk_state.messages[index].number == number) return &walk_state.messages[index];
    }
    return NULL;
}

uint32_t walk_online(void) {
    uint32_t online = 0;
    for (uint32_t index = 0; index < walk_state.message_count; index++) online += walk_state.messages[index].is_online;
    return online;
}

int64_t walk_clock(void) {
    return POSTING_BENCH_START_UTC + (int64_t)approval_kit_bench()->tick_at_s;
}

bool walk_event_is_over(void) {
    return walk_state.kind != WALK_NO_EVENT && walk_clock() >= walk_state.start_utc + WALK_LENGTH_S;
}

walk_call *walk_open_loss(const char *pub_id) {
    for (uint32_t index = 0; index < walk_state.lost_count; index++) {
        walk_call *lost = &walk_state.lost[index];
        if (lost->is_open != 0 && (pub_id == NULL || strcmp(lost->pub_id, pub_id) == 0)) return lost;
    }
    return NULL;
}

static void walk_settle_losses(uint32_t number, bool with_deletions) {
    for (uint32_t index = 0; index < walk_state.lost_count; index++) {
        walk_call *lost = &walk_state.lost[index];
        if (lost->number == number && (with_deletions || lost->method == WALK_EDIT)) lost->is_open = 0;
    }
}

void walk_all_may_go(void) {
    walk_state.call.may_go = 1;
    for (uint32_t index = 0; index < walk_state.message_count; index++) walk_state.messages[index].may_go = 1;
}

void walk_delete_by_hand(uint32_t number) {
    for (uint32_t index = 0; index < walk_state.message_count; index++) {
        walk_message *message = &walk_state.messages[index];
        if (number != 0 && message->number != number) continue;
        message->is_online = 0;
        walk_settle_losses(message->number, true);
    }
}

void walk_correct_by_hand(void) {
    for (uint32_t index = 0; index < walk_state.message_count; index++) {
        walk_state.messages[index].text = walk_state.draft_text;
        walk_state.messages[index].version = walk_state.version;
    }
}

static const char *walk_find(const rawfile_record *record, const char *needle) {
    const size_t length = strlen(needle);
    const char *bytes = (const char *)record->payload;
    for (size_t place = 0; place + length <= record->head.len; place++) {
        if (memcmp(bytes + place, needle, length) == 0) return bytes + place + length;
    }
    return NULL;
}

static uint8_t walk_method_of(const rawfile_record *record) {
    if (walk_find(record, "/deleteMessage") != NULL) return WALK_DELETE;
    if (walk_find(record, "/editMessage") != NULL) return WALK_EDIT;
    return walk_find(record, "/send") != NULL ? WALK_SEND : WALK_NO_CALL;
}

static uint32_t walk_digits_after(const rawfile_record *record, const char *label) {
    static char digits[16];
    const char *found = walk_find(record, label);
    size_t room = found == NULL ? 0 : record->head.len - (size_t)(found - (const char *)record->payload);
    if (room == 0) return 0;
    if (room >= sizeof digits) room = sizeof digits - 1u;
    memcpy(digits, found, room);
    digits[room] = '\0';
    return (uint32_t)strtoul(digits, NULL, 10);
}

static void walk_judge_send(void) {
    for (uint32_t index = 0; index < walk_state.message_count; index++) {
        const walk_message *message = &walk_state.messages[index];
        if (message->is_online == 0 || message->is_refused != 0) continue;
        walk_note(WALK_RULE_SECOND_SEND, "a second post is sent while one is online", "");
        return;
    }
}

static void walk_judge_deletion(walk_message *message) {
    if (message->may_go == 0) walk_note(WALK_RULE_DELETED_UNASKED, "a live post is deleted without a wish", "");
    if (message->is_asked_to_go != 0) walk_note(WALK_RULE_ONE_DELETION, "the same deletion is asked twice", "");
    message->is_asked_to_go = 1;
    walk_state.deletions += 1u;
}

static void walk_read_request(const rawfile_record *record) {
    walk_call call = {.is_open = 1, .version = walk_state.approved_version};
    walk_message *message;
    call.method = walk_method_of(record);
    if (call.method == WALK_NO_CALL) return;
    call.number = walk_digits_after(record, "\"message_id\":");
    call.text = walk_digits_after(record, "Text number ");
    memcpy(call.pub_id, walk_state.started, sizeof call.pub_id);
    message = walk_message_of(call.number);
    if (call.method == WALK_SEND) walk_judge_send();
    if (call.method == WALK_DELETE && message != NULL) walk_judge_deletion(message);
    walk_state.call = call;
}

static void walk_read_started(const rawfile_record *record) {
    channels_started started;
    if (record->head.len != sizeof started) return;
    memcpy(&started, record->payload, sizeof started);
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        (void)snprintf(walk_state.started + 2u * index, 3, "%02x", started.pub_id[index]);
    }
}

void walk_read_log(void) {
    const evstep_area *area = &approval_kit_bench()->area;
    rawfile_record record;
    while (walk_state.read_to < area->used &&
           rawfile_parse(area->bytes + walk_state.read_to, area->used - walk_state.read_to, walk_state.read_to, &record)) {
        if (record.head.kind == CHANNELS_STARTED) walk_read_started(&record);
        if (record.head.kind == CHANNELS_OUTCALL_REQUEST) walk_read_request(&record);
        walk_state.read_to += record.size;
    }
}

void walk_pass(uint32_t seconds) {
    (void)e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, seconds);
    walk_read_log();
    (void)e2e_tick_channels(approval_kit_bench(), 1);
    walk_read_log();
}

void walk_run(void) {
    static const uint32_t SECONDS[] = {5, 5, 5, 5, 5, 5, 5, 5, 1000};
    for (size_t round = 0; round < sizeof SECONDS / sizeof SECONDS[0] && walk_state.call.is_open == 0; round++) walk_pass(SECONDS[round]);
}

static void walk_done_there(const walk_call *call) {
    walk_message *message = walk_message_of(call->number);
    if (call->method == WALK_SEND && walk_state.message_count < WALK_MESSAGES) {
        message = &walk_state.messages[walk_state.message_count];
        *message = (walk_message){.number = WALK_FIRST_NUMBER + walk_state.message_count, .is_online = 1, .may_go = call->may_go};
        walk_state.message_count += 1u;
    }
    if (message == NULL) return;
    if (call->method == WALK_DELETE) message->is_online = 0;
    if (call->method == WALK_DELETE) return;
    message->text = call->text;
    message->version = call->version;
}

static bool walk_is_gone(const walk_call *call) {
    const walk_message *message = walk_message_of(call->number);
    return call->method != WALK_SEND && (message == NULL || message->is_online == 0);
}

static void walk_body(char body[WALK_BODY], const walk_call *call, bool is_refused) {
    const uint32_t number = call->method == WALK_SEND ? WALK_FIRST_NUMBER + walk_state.message_count : call->number;
    const char *why = "refused";
    if (walk_is_gone(call)) why = call->method == WALK_DELETE ? "message to delete not found" : "message to edit not found";
    if (is_refused || walk_is_gone(call)) {
        (void)snprintf(body, WALK_BODY, "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: %s\"}", why);
    } else if (call->method == WALK_DELETE) {
        (void)snprintf(body, WALK_BODY, "{\"ok\":true,\"result\":true}");
    } else {
        (void)snprintf(body, WALK_BODY, "{\"ok\":true,\"result\":{\"message_id\":%u,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}",
                       (unsigned)number);
    }
}

void walk_lose_the_call(uint8_t was_done) {
    walk_message *message = walk_message_of(walk_state.call.number);
    if (was_done != 0) walk_done_there(&walk_state.call);
    if (message != NULL) message->is_asked_to_go = 0;
    walk_state.call.is_open = 0;
    if (walk_state.lost_count >= WALK_LOST) return;
    walk_state.lost[walk_state.lost_count] = walk_state.call;
    walk_state.lost[walk_state.lost_count].is_open = 1;
    walk_state.lost[walk_state.lost_count].was_done = was_done;
    walk_state.lost_count += 1u;
}

static void walk_take_the_answer(walk_answer answer) {
    walk_message *message = walk_message_of(walk_state.call.number);
    const bool is_gone = walk_is_gone(&walk_state.call);
    walk_state.call.is_open = 0;
    if (answer == WALK_OK && !is_gone) walk_done_there(&walk_state.call);
    if (message == NULL) return;
    if (answer == WALK_OK) walk_settle_losses(message->number, walk_state.call.method == WALK_DELETE);
    if (answer == WALK_REFUSED && walk_state.call.method == WALK_DELETE) message->is_refused = 1;
    if (answer == WALK_REFUSED) message->is_asked_to_go = 0;
}

bool walk_answer_call(ctest_t *test, walk_answer answer) {
    static char body[WALK_BODY];
    const bool is_lost = answer == WALK_LOST_UNDONE || answer == WALK_LOST_BUT_DONE;
    const e2e_answer_spec lost = {.status = 502, .exchanged = 1, .body = "{\"bad\":true}"};
    e2e_answer_spec spec = {.status = 200, .exchanged = 1, .body = body};
    if (walk_state.call.is_open == 0) return false;
    walk_body(body, &walk_state.call, answer == WALK_REFUSED);
    if (is_lost) walk_lose_the_call(answer == WALK_LOST_BUT_DONE ? 1 : 0);
    else walk_take_the_answer(answer);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), is_lost ? &lost : &spec), EVSTEP_DONE);
    walk_read_log();
    e2e_drain_editorial(approval_kit_bench(), 3);
    walk_read_log();
    return true;
}

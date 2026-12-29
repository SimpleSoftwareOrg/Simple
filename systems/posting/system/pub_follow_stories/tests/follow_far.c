#include "systems/posting/system/pub_follow_stories/tests/follow_world.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/posting/system/tests/posting_kit_checks.h"

enum { FAR_BODY = 256, FAR_DIGITS = 16, FAR_TAKEN = 200, FAR_TOO_MANY = 429, FAR_LOST = 502 };

static const char *find(const char *bytes, uint32_t length, const char *words) {
    const size_t size = strlen(words);
    for (size_t place = 0; place + size <= length; place++) {
        if (memcmp(bytes + place, words, size) == 0) return bytes + place + size;
    }
    return NULL;
}

static uint32_t number_after(const char *bytes, uint32_t length, const char *words) {
    char digits[FAR_DIGITS] = "";
    const char *found = find(bytes, length, words);
    size_t room;
    if (found == NULL) return 0;
    room = length - (size_t)(found - bytes);
    memcpy(digits, found, room < sizeof digits ? room : sizeof digits - 1u);
    return posting_kit_u32(strtoul(digits, NULL, 10));
}

follow_text follow_read_text(const char *bytes, uint32_t length) {
    follow_text text = {.own = number_after(bytes, length, "Own ")};
    if (text.own == 0) text.night = number_after(bytes, length, "Night ");
    return text;
}

void follow_read_request(follow_call *call, const char *bytes, uint32_t length) {
    outcall_request head;
    if (length < sizeof head) return;
    memcpy(&head, bytes, sizeof head);
    call->go_seq = head.go_seq;
    call->until_us = head.deadline_us;
    call->number = number_after(bytes, length, "\"message_id\":");
    call->carries = follow_read_text(bytes, length);
    call->carries.place = find(bytes, length, "-1005556667778") != NULL ? 1 : 0;
}

static void make(follow_call *call) {
    follow_world *world = follow_now();
    if (world->message_count >= FOLLOW_MESSAGES) return;
    call->number = FOLLOW_FIRST_NUMBER + world->message_count;
    world->messages[world->message_count] = (follow_message){.shows = call->carries, .number = call->number, .is_online = 1,
                                                             .is_wished_gone = call->is_wished_gone};
    world->message_count++;
}

static void work(follow_call *call) {
    follow_message *message = follow_message_of(call->number);
    call->was_done = 1;
    if (call->operation == CHANNELS_OP_SEND) make(call);
    if (message == NULL) return;
    if (call->operation == CHANNELS_OP_DELETE) message->is_online = 0;
    if (call->operation == CHANNELS_OP_EDIT) message->shows = call->carries;
}

static void say_done(char body[FAR_BODY], const follow_call *call) {
    const char *chat = call->carries.place != 0 ? "-1005556667778" : "-1009998887776";
    if (call->operation == CHANNELS_OP_DELETE) (void)snprintf(body, FAR_BODY, "{\"ok\":true,\"result\":true}");
    else (void)snprintf(body, FAR_BODY, "{\"ok\":true,\"result\":{\"message_id\":%u,\"chat\":{\"id\":%s,\"type\":\"channel\"}}}", call->number, chat);
}

static void say_refused(char body[FAR_BODY], const follow_call *call, bool is_gone) {
    const char *why = is_gone ? "message to edit not found" : "refused";
    if (is_gone && call->operation == CHANNELS_OP_DELETE) why = "message to delete not found";
    (void)snprintf(body, FAR_BODY, "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: %s\"}", why);
}

static void send_answer(uint64_t go_seq, uint16_t status, const char *body) {
    static _Alignas(8) unsigned char room[sizeof(outcall_answered) + FAR_BODY];
    const uint32_t length = posting_kit_u32(strlen(body));
    const outcall_answered answer = {.go_seq = go_seq, .status = status, .exchanged = 1, .body_bytes = length};
    memcpy(room, &answer, sizeof answer);
    memcpy(room + sizeof answer, body, length);
    posting_kit_i64(follow_now()->test, posting_bench_step(approval_kit_bench(), CHANNELS_OUTCALL_ANSWERED, room, posting_kit_u32(sizeof answer + length)),
                    EVSTEP_DONE, __LINE__);
}

static void forgive_delete(const follow_call *call) {
    follow_message *message = follow_message_of(call->number);
    if (message != NULL) message->last_delete = 0;
}

static bool finds_nothing(const follow_call *call) {
    const follow_message *message = follow_message_of(call->number);
    return call->operation != CHANNELS_OP_SEND && (message == NULL || message->is_online == 0);
}

static void note_end(follow_call *call, follow_end end, bool was_done, bool is_gone) {
    call->is_out = 0;
    call->end = end;
    if (was_done && !is_gone) work(call);
    if (is_gone && end == FOLLOW_END_DONE && call->operation == CHANNELS_OP_EDIT) call->end = FOLLOW_END_REFUSED;
    if (end == FOLLOW_END_NOT_TAKEN) forgive_delete(call);
    if (end == FOLLOW_END_DONE && call->operation == CHANNELS_OP_SEND) follow_message_of(call->number)->is_number_known = 1;
}

static uint16_t say(char body[FAR_BODY], const follow_call *call, follow_end end, bool is_gone) {
    if (end == FOLLOW_END_LOST) {
        (void)snprintf(body, FAR_BODY, "{\"bad\":true}");
        return FAR_LOST;
    }
    if (end == FOLLOW_END_NOT_TAKEN) {
        (void)snprintf(body, FAR_BODY, "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":50}}");
        return FAR_TOO_MANY;
    }
    if (end == FOLLOW_END_REFUSED || is_gone) say_refused(body, call, is_gone);
    else say_done(body, call);
    return FAR_TAKEN;
}

void follow_answer(follow_call *call, follow_end end, bool was_done) {
    static char body[FAR_BODY];
    const bool is_gone = finds_nothing(call);
    uint16_t status;
    note_end(call, end, was_done, is_gone);
    status = say(body, call, end, is_gone);
    follow_tell("answered: operation, end", call->operation, end);
    send_answer(call->go_seq, status, body);
    follow_hear();
}

void follow_lose(follow_call *call, bool was_done) {
    note_end(call, FOLLOW_END_LOST, was_done, finds_nothing(call));
}

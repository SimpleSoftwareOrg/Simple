#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/fmt/httpdef/httpdef.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/posting/channels/notice_send/notice_send.h"

static notice_send_verdict verdict_of(uint8_t result, uint8_t why) {
    return (notice_send_verdict){.result = result, .why = why};
}

static notice_send_verdict judge_driver(const outcall_answered *event) {
    if (event->outcome == OUTCALL_DRIVER_NO_SECRET) return verdict_of(CHANNELS_NOTICE_NOT_SENT, CHANNELS_NOTICE_WHY_NO_KEY);
    if (event->outcome == OUTCALL_DRIVER_KEY_LOCKED || event->outcome == OUTCALL_DRIVER_KEY_AWAY) {
        return verdict_of(CHANNELS_NOTICE_NOT_SENT, CHANNELS_NOTICE_WHY_KEY_WAITS);
    }
    if (event->exchanged == 0u && event->outcome < OUTCALL_DRIVER_AGAIN) {
        return verdict_of(CHANNELS_NOTICE_NOT_SENT, CHANNELS_NOTICE_WHY_NOT_REACHED);
    }
    return verdict_of(CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_NO_ANSWER);
}

static uint8_t why_refused(uint16_t status) {
    if (status == HTTP_STATUS_UNAUTHORIZED || status == HTTP_STATUS_NOT_FOUND) return CHANNELS_NOTICE_WHY_KEY;
    if (status == HTTP_STATUS_BAD_REQUEST || status == HTTP_STATUS_FORBIDDEN) return CHANNELS_NOTICE_WHY_CHAT;
    return status == HTTP_STATUS_TOO_MANY_REQUESTS ? CHANNELS_NOTICE_WHY_TOO_MANY : CHANNELS_NOTICE_WHY_REFUSED;
}

static bool is_private_group(const json_value_t *chat) {
    core_str_t type = {0};
    if (json_obj_get(chat, core_str_from_cstr("username")) != NULL) return false;
    if (!json_get_str(json_obj_get(chat, core_str_from_cstr("type")), &type)) return false;
    return core_str_eq(type, core_str_from_cstr("group")) || core_str_eq(type, core_str_from_cstr("supergroup"));
}

static notice_send_verdict judge_refused(const json_value_t *root, uint16_t status) {
    const json_value_t *more = json_obj_get(root, core_str_from_cstr("parameters"));
    notice_send_verdict verdict = verdict_of(CHANNELS_NOTICE_NOT_SENT, why_refused(status));
    int64_t moved = 0;
    if (!json_get_i64(json_obj_get(more, core_str_from_cstr("migrate_to_chat_id")), &moved)) return verdict;
    verdict.why = CHANNELS_NOTICE_WHY_MOVED;
    verdict.new_chat_id = notice_send_chat_valid(moved) ? moved : 0;
    return verdict;
}

static notice_send_verdict judge_sent(const json_value_t *root, int64_t chat_id) {
    const json_value_t *message = json_obj_get(root, core_str_from_cstr("result"));
    const json_value_t *chat = json_obj_get(message, core_str_from_cstr("chat"));
    int64_t number = 0;
    int64_t place = 0;
    if (!json_get_i64(json_obj_get(message, core_str_from_cstr("message_id")), &number) || number <= 0) {
        return verdict_of(CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_UNREADABLE);
    }
    if (!json_get_i64(json_obj_get(chat, core_str_from_cstr("id")), &place) || place != chat_id) {
        return verdict_of(CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_OTHER_CHAT);
    }
    if (!is_private_group(chat)) return verdict_of(CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_NOT_A_GROUP);
    return verdict_of(CHANNELS_NOTICE_ARRIVED, CHANNELS_NOTICE_WHY_NONE);
}

notice_send_verdict notice_send_judge(const notice_send_answer *answer, void *arena, uint32_t arena_bytes) {
    uint16_t status = answer->event->status;
    const json_value_t *root = NULL;
    core_arena_t room;
    bool said_ok = false;
    if (answer->event->outcome != 0u) return judge_driver(answer->event);
    if (status >= HTTP_STATUS_SERVER_ERROR_FIRST) return verdict_of(CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_NO_ANSWER);
    if (!core_arena_init(&room, arena, arena_bytes)) return verdict_of(CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_UNREADABLE);
    if (json_parse(&room, answer->body, NULL, (json_output_t){&root, NULL}) == JSON_OK &&
        json_get_bool(json_obj_get(root, core_str_from_cstr("ok")), &said_ok)) {
        if (said_ok && status == HTTP_STATUS_OK) return judge_sent(root, answer->chat_id);
        if (!said_ok && status >= HTTP_STATUS_BAD_REQUEST) return judge_refused(root, status);
    }
    return verdict_of(CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_UNREADABLE);
}

channels_notice_ended notice_send_ended_of(const outcall_done *done) {
    channels_notice_ended ended = {.number = done->call, .http_status = done->http_status, .result = CHANNELS_NOTICE_UNSURE,
                                   .why = CHANNELS_NOTICE_WHY_NO_ANSWER};
    notice_send_verdict verdict;
    memcpy(&verdict, done->done_arg, sizeof verdict);
    if (done->outcome == OUTCALL_OUTCOME_LIMITED && done->attempts == 0u) {
        verdict = verdict_of(CHANNELS_NOTICE_NOT_SENT, CHANNELS_NOTICE_WHY_BUSY);
    }
    if (done->outcome >= OUTCALL_OUTCOME_UNKNOWN || verdict.result == 0u || verdict.result > CHANNELS_NOTICE_UNSURE ||
        verdict.why > CHANNELS_NOTICE_WHY_MAX) return ended;
    ended.result = verdict.result;
    ended.why = verdict.why;
    ended.new_chat_id = verdict.new_chat_id;
    return ended;
}

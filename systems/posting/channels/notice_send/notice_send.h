#ifndef SYSTEMS_POSTING_CHANNELS_NOTICE_SEND_NOTICE_SEND_H
#define SYSTEMS_POSTING_CHANNELS_NOTICE_SEND_NOTICE_SEND_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

enum {
    NOTICE_SEND_BUDGET_MS = 15000,
    NOTICE_SEND_LATE_S = 300,
    NOTICE_SEND_ANSWER_MAX = 16384,
    NOTICE_SEND_ARENA_BYTES = 65536,
    NOTICE_SEND_BODY_MAX = 8192,
    NOTICE_SEND_PATH_MAX = 128
};

enum { OUTCALL_DRIVER_NO_SECRET = 6, OUTCALL_DRIVER_AGAIN = 9, OUTCALL_DRIVER_KEY_LOCKED = 12, OUTCALL_DRIVER_KEY_AWAY = 13 };

typedef struct notice_send_state {
    int64_t chat_id;
    int64_t wanted_us;
    int64_t go_chat_id;
    uint64_t go_seq;
    uint32_t number;
    uint32_t wake_s;
    uint16_t text_bytes;
    uint8_t enabled;
    uint8_t is_waiting;
    uint8_t is_out;
    uint8_t is_first;
    uint8_t reserved[2];
    char text[EDITORIAL_NOTICE_TEXT_MAX];
} notice_send_state;

typedef struct notice_send_arg {
    int64_t chat_id;
    uint32_t number;
    uint8_t reserved[OUTCALL_ARG_BYTES - 12];
} notice_send_arg;

typedef struct notice_send_verdict {
    uint8_t result;
    uint8_t why;
    uint8_t reserved[6];
    int64_t new_chat_id;
    uint8_t rest[OUTCALL_DONE_ARG_BYTES - 16];
} notice_send_verdict;

typedef struct notice_send_letter {
    int64_t chat_id;
    core_str_t text;
} notice_send_letter;

typedef struct notice_send_page {
    char clean[EDITORIAL_NOTICE_TEXT_MAX];
    char body[NOTICE_SEND_BODY_MAX];
    char wire[NOTICE_SEND_BODY_MAX];
    char path[NOTICE_SEND_PATH_MAX];
    uint32_t wire_bytes;
    uint16_t path_bytes;
    uint8_t reserved[2];
} notice_send_page;

typedef struct notice_send_scratch {
    _Alignas(16) unsigned char arena[NOTICE_SEND_ARENA_BYTES];
    notice_send_page page;
} notice_send_scratch;

typedef struct notice_send_answer {
    const outcall_answered *event;
    core_str_t body;
    int64_t chat_id;
} notice_send_answer;

_Static_assert(sizeof(notice_send_arg) == OUTCALL_ARG_BYTES, "a notice call carries 56 bytes");
_Static_assert(sizeof(notice_send_verdict) == OUTCALL_DONE_ARG_BYTES, "a notice verdict carries 48 bytes");

extern const ev_module notice_send_module;

__attribute__((warn_unused_result)) bool notice_send_chat_valid(int64_t chat_id);
__attribute__((warn_unused_result)) bool notice_send_write(const notice_send_letter *letter, notice_send_page *page);
__attribute__((warn_unused_result)) notice_send_verdict notice_send_judge(const notice_send_answer *answer, void *arena, uint32_t arena_bytes);
__attribute__((warn_unused_result)) channels_notice_ended notice_send_ended_of(const outcall_done *done);

#endif

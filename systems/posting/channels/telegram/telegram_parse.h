#ifndef SYSTEMS_POSTING_CHANNELS_TELEGRAM_TELEGRAM_PARSE_H
#define SYSTEMS_POSTING_CHANNELS_TELEGRAM_TELEGRAM_PARSE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/posting/channels/telegram/telegram_common.h"

enum {
    TELEGRAM_PARSE_JSON_SCRATCH = 512
};

typedef struct telegram_parse_input {
    const outcall_answered *event;
    const telegram_ref *call_ref;
    unsigned char *scratch;
    size_t scratch_cap;
    core_str_t body;
    core_str_t chat;
    uint16_t operation;
    uint8_t reserved[6];
} telegram_parse_input;

__attribute__((warn_unused_result)) bool telegram_parse_answer(const telegram_parse_input *input, telegram_parsed *parsed);

void telegram_gos_on_go(void *state, const ev_head *head, const outcall_go *event);
void telegram_gos_on_answered(void *state, const ev_head *head, const outcall_answered *event);
void telegram_gos_on_result(void *state, const ev_head *head, const outcall_result *event);
void telegram_gos_on_done(void *state, const ev_head *head, const outcall_done *event);
void telegram_gos_on_started(void *state, const ev_head *head, const ev_started *event);

#endif

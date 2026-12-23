#ifndef SYSTEMS_POSTING_SYSTEM_POSTING_SYSTEM_H
#define SYSTEMS_POSTING_SYSTEM_POSTING_SYSTEM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/keybook/keybook.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"
#include "systems/posting/shared/keys_look/keys_look.h"

enum {
    POSTING_SYSTEM_NUMBER = 7,
    POSTING_EDITORIAL_SLOT = 1,
    POSTING_CHANNELS_SLOT = 2,
    POSTING_ASSIST_SLOT = 4,
    POSTING_EDITORIAL_INSTANCES = 18,
    POSTING_CHANNELS_INSTANCES = 15,
    POSTING_ASSIST_INSTANCES = 7,
    POSTING_SHARED_INSTANCES = 1,
    POSTING_EDITORIAL_TOOLS = 24,
    POSTING_CHANNELS_TOOLS = 5,
    POSTING_ASSIST_TOOLS = 13,
    POSTING_STEP_BYTES = 4194304,
    POSTING_INBOX_BYTES = 65536,
    POSTING_INBOX_INPUTS = 8
};

extern const ev_system posting_system;
extern const declare_table posting_editorial_tools_table;
extern const declare_table posting_channels_tools_table;
extern const declare_table posting_assist_tools_table;

uint32_t posting_key_owner(const void *context, core_str_t email);
uint32_t posting_key_change(const void *context, uint32_t number);
core_str_t posting_key_page(const void *context);
const keybook_rule *posting_key_rules(size_t *count);
bool posting_key_screen(const void *context, const keys_look_ask *ask, core_buf_t *text);

#endif

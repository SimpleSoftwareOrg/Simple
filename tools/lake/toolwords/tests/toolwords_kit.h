#ifndef TOOLS_LAKE_TOOLWORDS_TESTS_TOOLWORDS_KIT_H
#define TOOLS_LAKE_TOOLWORDS_TESTS_TOOLWORDS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/lake/toolwords/toolwords.h"

enum {
    TOOLWORDS_KIT_SYSTEM = 3,
    TOOLWORDS_KIT_CALLED = 1009,
    TOOLWORDS_KIT_ANSWERED = 1010,
    TOOLWORDS_KIT_TEXT_BYTES = 4096
};

typedef struct toolwords_kit_said {
    toolwords_rc result;
    toolwords_counts counts;
    size_t length;
    char text[TOOLWORDS_KIT_TEXT_BYTES];
} toolwords_kit_said;

typedef struct toolwords_kit_call {
    uint64_t seq;
    uint64_t workspace;
    int64_t time_us;
    uint32_t behind;
    core_str_t text;
} toolwords_kit_call;

typedef struct toolwords_kit_options {
    uint16_t called_kind;
    uint16_t answered_kind;
    toolwords_write_fn write;
    void *context;
} toolwords_kit_options;

bool toolwords_kit_open(void);
bool toolwords_kit_event(const rawfile_event *event, const void *payload);
bool toolwords_kit_called(const toolwords_kit_call *call);
bool toolwords_kit_answered(uint64_t seq, const worktree_answered *answered);
bool toolwords_kit_tear(void);
bool toolwords_kit_snapshot(void);
bool toolwords_kit_same(void);
void toolwords_kit_run(toolwords_kit_said *said);
void toolwords_kit_run_with(const toolwords_kit_options *options, toolwords_kit_said *said);

#endif

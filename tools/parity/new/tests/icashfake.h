#ifndef TOOLS_PARITY_NEW_TESTS_ICASHFAKE_H
#define TOOLS_PARITY_NEW_TESTS_ICASHFAKE_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/parity/new/parity_new.h"

typedef enum { ICASHFAKE_ITEM_ADD = 0, ICASHFAKE_ITEM_UPDATE, ICASHFAKE_GROUP_ADD, ICASHFAKE_GROUP_UPDATE } icashfake_change;

typedef enum { ICASHFAKE_ANSWERED = 0, ICASHFAKE_LANDED_UNANSWERED, ICASHFAKE_LOST_UNANSWERED, ICASHFAKE_LOST_TWICE } icashfake_first;

typedef struct icashfake_story {
    icashfake_change change;
    icashfake_first first;
    const char *watched;
    uint32_t listed_after_s;
    bool sync_now;
    bool behind;
} icashfake_story;

parity_new_rc icashfake_run(const icashfake_story *story, uint64_t crash_at);
parity_new_rc icashfake_start_again(void);
uint32_t icashfake_sent(void);
bool icashfake_change_answered(void);
bool icashfake_reads_answered(void);
bool icashfake_listed_between_sends(void);
bool icashfake_shown_once(void);
bool icashfake_said(const char *text);
bool icashfake_stopped(void);
bool icashfake_behind_shown(void);
int64_t icashfake_sends_apart_s(void);
bool icashfake_nothing_waits(void);

#endif

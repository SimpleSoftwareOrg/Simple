#ifndef TOOLS_PARITY_NEW_TESTS_SITEFAKE_H
#define TOOLS_PARITY_NEW_TESTS_SITEFAKE_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/parity/new/parity_new.h"

typedef enum { SITEFAKE_BOOK = 0, SITEFAKE_UPDATE, SITEFAKE_CANCEL } sitefake_change;

typedef enum { SITEFAKE_ANSWERED = 0, SITEFAKE_LANDED_UNANSWERED, SITEFAKE_LOST_UNANSWERED } sitefake_first;

typedef struct sitefake_story {
    sitefake_change change;
    sitefake_first first;
    const char *watched;
} sitefake_story;

parity_new_rc sitefake_run(const sitefake_story *story, uint64_t crash_at);
parity_new_rc sitefake_read(const char *calls);
parity_new_rc sitefake_start_again(void);
uint32_t sitefake_sent(void);
uint32_t sitefake_landed(void);
bool sitefake_holds_change(void);
bool sitefake_unchanged(void);
bool sitefake_change_answered(void);
bool sitefake_reads_answered(void);
bool sitefake_shown(void);
bool sitefake_nothing_waits(void);

#endif

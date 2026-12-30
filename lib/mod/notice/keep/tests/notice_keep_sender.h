#ifndef LIB_MOD_NOTICE_KEEP_TESTS_NOTICE_KEEP_SENDER_H
#define LIB_MOD_NOTICE_KEEP_TESTS_NOTICE_KEEP_SENDER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/notice/catalog/notice_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum { NOTICE_KEEP_SENDER_MOST = 64, NOTICE_KEEP_SENDER_SHARE = 96, NOTICE_KEEP_SENT_MOST = 2 * NOTICE_KEEP_SENDER_SHARE };

typedef struct notice_keep_many {
    uint32_t count;
    uint32_t reserved;
} notice_keep_many;

typedef struct notice_keep_say {
    notice_raise raise;
    notice_over over;
    const char *title;
    const char *words;
    const char *choices;
    bool ends;
} notice_keep_say;

extern const ev_entry notice_keep_many_entry;
extern const ev_module notice_keep_first_sender;
extern const ev_module notice_keep_second_sender;
extern notice_keep_say notice_keep_sent[NOTICE_KEEP_SENT_MOST];
extern bool notice_keep_breaks;

__attribute__((warn_unused_result)) uint32_t notice_keep_say_write(const notice_keep_say *say, unsigned char *bytes);

#endif

#ifndef APPS_FACTORY_PANELS_PANEL_PANEL_FACTS_H
#define APPS_FACTORY_PANELS_PANEL_PANEL_FACTS_H

#include <stddef.h>
#include <stdint.h>

#include "apps/factory/panels/panel/panel.h"

enum { PANEL_LIST_MOST = 12, PANEL_GUARDED_MOST = 4, PANEL_DIGEST_BYTES = 32, PANEL_CODE_MOST = 8000, PANEL_LOG_MOST = 8192 };

enum {
    PANEL_ENTRY_NOT_SAID = 0,
    PANEL_ENTRY_READY,
    PANEL_ENTRY_FAILED,
    PANEL_ENTRY_STARTED,
    PANEL_ENTRY_FINISHED,
    PANEL_ENTRY_PUBLISHED,
    PANEL_ENTRY_LANDED,
    PANEL_ENTRY_DISK,
    PANEL_ENTRY_UNFINISHED
};

enum { PANEL_HAS_POINTS = 1, PANEL_HAS_CHECKS = 2, PANEL_HAS_CHANGE = 4, PANEL_HAS_MARKS = 8, PANEL_HAS_GUARDED = 16, PANEL_HAS_PULL = 32 };

enum { PANEL_CAN_PUBLISH = 1, PANEL_CAN_DISCARD = 2, PANEL_CAN_RETRY = 4, PANEL_CAN_SEND_BACK = 8 };

enum { PANEL_ASKS_NOTHING = 0, PANEL_ASKS_PUBLISH = 1, PANEL_ASKS_DISCARD = 2 };

typedef struct panel_entry {
    uint64_t key;
    uint64_t since_s;
    panel_project project;
    panel_words title;
    panel_says says;
    panel_words note;
    uint32_t times;
    uint32_t waits;
    uint8_t kind;
    uint8_t state;
    uint8_t reserved[6];
} panel_entry;

typedef struct panel_agent {
    uint64_t key;
    uint64_t since_s;
    uint64_t still_since_s;
    panel_project project;
    panel_words title;
    panel_words doing;
    uint32_t step;
    uint32_t steps;
    uint8_t state;
    uint8_t reserved[7];
} panel_agent;

typedef struct panel_change {
    uint8_t digest[PANEL_DIGEST_BYTES];
    uint32_t bytes;
    uint32_t files;
    uint32_t added;
    uint32_t removed;
    uint32_t marks;
    uint16_t parts;
    uint16_t opened;
} panel_change;

typedef struct foryou_facts {
    panel_head head;
    panel_entry rows[PANEL_LIST_MOST];
    uint32_t count;
    uint8_t reserved[4];
} foryou_facts;

typedef struct news_facts {
    panel_head head;
    panel_entry rows[PANEL_LIST_MOST];
    uint32_t count;
    uint8_t reserved[4];
} news_facts;

typedef struct agents_facts {
    panel_head head;
    panel_agent rows[PANEL_LIST_MOST];
    uint32_t count;
    uint32_t still;
} agents_facts;

typedef struct decision_facts {
    panel_head head;
    uint64_t run;
    panel_words title;
    panel_words ending;
    panel_words refused;
    panel_words guarded[PANEL_GUARDED_MOST];
    panel_change change;
    uint32_t guarded_total;
    uint32_t issue;
    uint32_t pull;
    uint32_t tries;
    uint32_t asked;
    uint16_t met;
    uint16_t not_met;
    uint16_t not_checked;
    uint16_t passed;
    uint16_t failed;
    uint16_t pending;
    uint8_t kind;
    uint8_t state;
    uint8_t has;
    uint8_t can;
    uint8_t asks;
    uint8_t reserved[7];
} decision_facts;

typedef struct code_facts {
    panel_head head;
    uint64_t run;
    panel_words title;
    panel_change change;
    uint32_t part;
    uint32_t text_bytes;
    uint8_t has;
    uint8_t reserved[3];
    char text[PANEL_CODE_MOST];
} code_facts;

typedef struct log_facts {
    panel_head head;
    uint64_t run;
    panel_words title;
    uint32_t lines;
    uint32_t older;
    uint32_t text_bytes;
    uint8_t state;
    uint8_t reserved[3];
    char text[PANEL_LOG_MOST];
} log_facts;

typedef struct release_facts {
    panel_head head;
} release_facts;

typedef struct report_facts {
    panel_head head;
} report_facts;

typedef struct work_facts {
    panel_head head;
} work_facts;

typedef struct request_facts {
    panel_head head;
} request_facts;

_Static_assert(offsetof(foryou_facts, head) == 0, "the facts of foryou begin with the head");
_Static_assert(offsetof(news_facts, head) == 0, "the facts of news begin with the head");
_Static_assert(offsetof(agents_facts, head) == 0, "the facts of agents begin with the head");
_Static_assert(offsetof(decision_facts, head) == 0, "the facts of decision begin with the head");
_Static_assert(offsetof(code_facts, head) == 0, "the facts of code begin with the head");
_Static_assert(offsetof(log_facts, head) == 0, "the facts of log begin with the head");
_Static_assert(offsetof(release_facts, head) == 0, "the facts of release begin with the head");
_Static_assert(offsetof(report_facts, head) == 0, "the facts of report begin with the head");
_Static_assert(offsetof(work_facts, head) == 0, "the facts of work begin with the head");
_Static_assert(offsetof(request_facts, head) == 0, "the facts of request begin with the head");

#endif

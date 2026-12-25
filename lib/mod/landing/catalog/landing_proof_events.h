#ifndef LIB_MOD_LANDING_CATALOG_LANDING_PROOF_EVENTS_H
#define LIB_MOD_LANDING_CATALOG_LANDING_PROOF_EVENTS_H

#include <stdint.h>

#include "lib/mod/landing/catalog/landing_codes.h"

typedef struct landing_check_named {
    uint64_t key;
    uint32_t check;
    uint32_t project;
    uint16_t name_bytes;
    uint16_t folder_bytes;
    uint32_t later_1;
} landing_check_named;

typedef struct landing_asked {
    uint8_t key[LANDING_DIGEST_BYTES];
    uint8_t question[LANDING_DIGEST_BYTES];
    uint8_t tree[LANDING_DIGEST_BYTES];
    uint8_t ahead[LANDING_DIGEST_BYTES];
    uint32_t build;
    uint32_t seat;
    uint32_t change;
    uint32_t version;
    uint32_t landing;
    uint32_t check;
    uint32_t about;
    uint32_t not_machines;
    uint32_t limit_ms;
    uint32_t project;
    uint16_t question_bytes;
    uint8_t form;
    uint8_t use;
    uint8_t why;
    uint8_t depth;
    uint8_t place;
    uint8_t alone;
    uint8_t fresh;
    uint8_t try;
    uint8_t id_bytes;
    uint8_t tree_kind;
    uint32_t later_1;
} landing_asked;

typedef struct landing_answer_came {
    uint8_t key[LANDING_DIGEST_BYTES];
    uint8_t answer[LANDING_DIGEST_BYTES];
    uint8_t log[LANDING_DIGEST_BYTES];
    uint8_t ahead_log[LANDING_DIGEST_BYTES];
    uint32_t build;
    uint32_t answer_bytes;
    uint32_t log_bytes;
    uint32_t ahead_log_bytes;
    uint8_t what;
    uint8_t later_1;
    uint16_t later_2;
    uint32_t later_3;
} landing_answer_came;

typedef struct landing_listed {
    uint8_t tree[LANDING_DIGEST_BYTES];
    uint8_t targets[LANDING_DIGEST_BYTES];
    uint8_t ahead_targets[LANDING_DIGEST_BYTES];
    uint8_t rules[LANDING_DIGEST_BYTES];
    uint8_t image[LANDING_DIGEST_BYTES];
    uint8_t program[LANDING_DIGEST_BYTES];
    uint8_t judge[LANDING_DIGEST_BYTES];
    uint32_t build;
    uint32_t count;
    uint32_t checks;
    uint32_t checks_ahead;
    uint8_t id_bytes;
    uint8_t tree_kind;
    uint16_t later_1;
    uint32_t later_2;
} landing_listed;

typedef struct landing_red {
    uint64_t key;
    uint32_t check;
    uint32_t machine;
} landing_red;

typedef struct landing_told {
    uint8_t answer[LANDING_DIGEST_BYTES];
    uint8_t log[LANDING_DIGEST_BYTES];
    uint64_t key;
    uint32_t build;
    uint32_t required;
    uint32_t seen;
    uint32_t reds;
    uint32_t machine;
    uint32_t took_ms;
    uint32_t answer_bytes;
    uint32_t log_bytes;
    uint32_t project;
    uint8_t named;
    uint8_t verdict;
    uint8_t level;
    uint8_t reason;
    uint8_t differs;
    uint8_t machines;
    uint8_t late;
    uint8_t later_1;
    uint32_t later_2;
} landing_told;

typedef struct landing_dropped {
    uint32_t build;
    uint32_t project;
    uint8_t why;
    uint8_t later_1;
    uint16_t later_2;
    uint32_t later_3;
} landing_dropped;

typedef struct landing_cleared {
    uint32_t build;
    uint32_t check;
    uint32_t green_build;
    uint32_t landing;
    uint32_t change;
    uint32_t version;
    uint8_t why;
    uint8_t later_1;
    uint16_t later_2;
    uint32_t later_3;
} landing_cleared;

typedef struct landing_withdrawn {
    uint8_t question[LANDING_DIGEST_BYTES];
    uint32_t build;
    uint32_t landing;
    uint8_t line;
    uint8_t why;
    uint16_t later_1;
    uint32_t later_2;
} landing_withdrawn;

typedef struct landing_machine_doubted {
    uint32_t machine;
    uint32_t check;
    uint32_t build;
    uint32_t project;
    uint32_t times;
    uint8_t state;
    uint8_t later_1;
    uint16_t later_2;
    uint32_t later_3;
    uint32_t later_4;
} landing_machine_doubted;

#endif

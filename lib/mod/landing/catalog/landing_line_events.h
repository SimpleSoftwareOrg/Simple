#ifndef LIB_MOD_LANDING_CATALOG_LANDING_LINE_EVENTS_H
#define LIB_MOD_LANDING_CATALOG_LANDING_LINE_EVENTS_H

#include <stdint.h>

#include "lib/mod/landing/catalog/landing_codes.h"

typedef struct landing_opened_row {
    landing_key item;
    uint8_t commit[LANDING_DIGEST_BYTES];
    uint32_t change;
    uint32_t version;
    uint32_t takes_back;
    uint32_t later_1;
} landing_opened_row;

typedef struct landing_opened {
    uint8_t from_commit[LANDING_DIGEST_BYTES];
    uint8_t to_commit[LANDING_DIGEST_BYTES];
    uint8_t from_tree[LANDING_DIGEST_BYTES];
    uint8_t to_tree[LANDING_DIGEST_BYTES];
    uint8_t question[LANDING_DIGEST_BYTES];
    uint8_t answer[LANDING_DIGEST_BYTES];
    uint32_t landing;
    uint32_t before;
    uint32_t build;
    uint32_t attempt;
    uint32_t project;
    uint8_t changes;
    uint8_t line;
    uint8_t id_bytes;
    uint8_t tree_kind;
    uint32_t later_1;
    uint32_t later_2;
} landing_opened;

typedef struct landing_said {
    uint64_t order;
    uint8_t commit[LANDING_DIGEST_BYTES];
    uint8_t tree[LANDING_DIGEST_BYTES];
    uint8_t output[LANDING_DIGEST_BYTES];
    uint32_t output_bytes;
    uint32_t change;
    uint32_t try;
    uint32_t attempt;
    uint8_t program;
    uint8_t result;
    uint8_t refusal;
    uint8_t exit_code;
    uint8_t id_bytes;
    uint8_t later_1;
    uint16_t later_2;
    uint32_t newest_landing;
    uint32_t project;
} landing_said;

typedef struct landing_landed {
    uint64_t opened;
    uint8_t commit[LANDING_DIGEST_BYTES];
    uint8_t tree[LANDING_DIGEST_BYTES];
    uint32_t landing;
    uint32_t attempt;
    uint32_t project;
    uint8_t changes;
    uint8_t taken_back;
    uint8_t id_bytes;
    uint8_t tree_kind;
    uint32_t later_1;
    uint32_t later_2;
} landing_landed;

typedef struct landing_moved_outside {
    uint8_t commit[LANDING_DIGEST_BYTES];
    uint8_t tree[LANDING_DIGEST_BYTES];
    uint32_t before;
    uint32_t landing;
    uint32_t project;
    uint8_t line;
    uint8_t id_bytes;
    uint8_t tree_kind;
    uint8_t later_1;
    uint32_t later_2;
    uint32_t later_3;
} landing_moved_outside;

typedef struct landing_marked {
    uint32_t check;
    uint32_t landing;
    uint32_t build;
    uint32_t project;
    uint8_t line;
    uint8_t state;
    uint8_t fault;
    uint8_t later_1;
    uint32_t later_2;
} landing_marked;

typedef struct landing_owed {
    landing_key item;
    uint32_t check;
    uint32_t landing;
    uint32_t change;
    uint32_t version;
    uint32_t red_landing;
    uint32_t project;
    uint16_t folder_bytes;
    uint8_t state;
    uint8_t later_1;
    uint32_t later_2;
} landing_owed;

typedef struct landing_good {
    uint8_t commit[LANDING_DIGEST_BYTES];
    uint8_t tree[LANDING_DIGEST_BYTES];
    uint8_t question[LANDING_DIGEST_BYTES];
    uint32_t landing;
    uint32_t before;
    uint32_t build;
    uint32_t project;
    uint8_t state;
    uint8_t id_bytes;
    uint8_t tree_kind;
    uint8_t later_1;
    uint32_t later_2;
    uint32_t later_3;
    uint32_t later_4;
} landing_good;

typedef struct landing_door {
    uint64_t wish;
    uint8_t question[LANDING_DIGEST_BYTES];
    uint32_t project;
    uint32_t person;
    uint8_t reason;
    uint8_t state;
    uint8_t way;
    uint8_t later_1;
    uint32_t later_2;
} landing_door;

typedef struct landing_copy_wanted {
    uint8_t commit[LANDING_DIGEST_BYTES];
    uint8_t from_commit[LANDING_DIGEST_BYTES];
    uint32_t landing;
    uint32_t try;
    uint16_t place_bytes;
    uint16_t name_bytes;
    uint8_t sort;
    uint8_t line;
    uint8_t id_bytes;
    uint8_t later_1;
    uint32_t later_2;
    uint32_t later_3;
} landing_copy_wanted;

typedef struct landing_copied {
    uint64_t wanted;
    int64_t again_us;
    uint8_t commit[LANDING_DIGEST_BYTES];
    uint32_t landing;
    uint32_t try;
    uint16_t place_bytes;
    uint8_t sort;
    uint8_t line;
    uint8_t result;
    uint8_t id_bytes;
    uint16_t later_1;
} landing_copied;

typedef struct landing_task_wanted {
    landing_key item;
    uint8_t proof[LANDING_DIGEST_BYTES];
    uint32_t check;
    uint32_t landing;
    uint32_t change;
    uint32_t version;
    uint32_t proof_bytes;
    uint32_t reasons;
    uint32_t project;
    uint16_t name_bytes;
    uint16_t folder_bytes;
    uint8_t why;
    uint8_t later_1;
    uint16_t later_2;
    uint32_t later_3;
} landing_task_wanted;

#endif

#ifndef LIB_MOD_LANDING_CATALOG_LANDING_CHANGE_EVENTS_H
#define LIB_MOD_LANDING_CATALOG_LANDING_CHANGE_EVENTS_H

#include <stdint.h>

#include "lib/mod/landing/catalog/landing_codes.h"

typedef struct landing_brought {
    landing_key item;
    landing_key run;
    uint64_t answer_to;
    uint64_t word;
    uint8_t commit[LANDING_DIGEST_BYTES];
    uint8_t tree[LANDING_DIGEST_BYTES];
    uint32_t project;
    uint32_t person;
    uint32_t takes_back;
    uint16_t folders_bytes;
    uint8_t word_kind;
    uint8_t folders;
    uint8_t class;
    uint8_t source;
    uint8_t id_bytes;
    uint8_t tree_kind;
    uint32_t later_1;
} landing_brought;

typedef struct landing_offered {
    landing_key item;
    landing_key run;
    uint64_t brought;
    uint64_t word;
    uint8_t commit[LANDING_DIGEST_BYTES];
    uint8_t tree[LANDING_DIGEST_BYTES];
    uint32_t project;
    uint32_t change;
    uint32_t version;
    uint32_t person;
    uint32_t takes_back;
    uint16_t folders_bytes;
    uint8_t word_kind;
    uint8_t folders;
    uint8_t class;
    uint8_t source;
    uint8_t id_bytes;
    uint8_t tree_kind;
    uint32_t later_1;
} landing_offered;

typedef struct landing_agreed {
    landing_key run;
    landing_key settled;
    uint64_t answer_to;
    uint8_t commit[LANDING_DIGEST_BYTES];
    uint32_t change;
    uint32_t version;
    uint32_t person;
    uint32_t takes_back;
    uint16_t folders_bytes;
    uint8_t folders;
    uint8_t kind;
    uint8_t role;
    uint8_t id_bytes;
    uint8_t class;
    uint8_t later_1;
    uint32_t later_2;
    uint32_t later_3;
} landing_agreed;

typedef struct landing_not_agreed {
    landing_key run;
    landing_key settled;
    uint64_t answer_to;
    uint8_t commit[LANDING_DIGEST_BYTES];
    uint32_t change;
    uint32_t version;
    uint32_t person;
    uint8_t why;
    uint8_t id_bytes;
    uint16_t later_1;
    uint32_t later_2;
    uint32_t later_3;
} landing_not_agreed;

typedef struct landing_wished {
    landing_key act;
    uint64_t answer_to;
    uint32_t person;
    uint32_t change;
    uint32_t version;
    uint8_t what;
    uint8_t reason;
    uint16_t later_1;
    uint32_t later_2;
    uint32_t later_3;
} landing_wished;

typedef struct landing_answered {
    uint64_t about;
    uint64_t answer_to;
    uint32_t change;
    uint32_t version;
    uint8_t result;
    uint8_t why;
    uint16_t later_1;
    uint32_t later_2;
} landing_answered;

typedef struct landing_joined {
    uint32_t seat;
    uint32_t change;
    uint32_t version;
    uint32_t project;
    uint8_t class;
    uint8_t alone;
    uint16_t later_1;
    uint32_t later_2;
    uint32_t later_3;
    uint32_t later_4;
} landing_joined;

typedef struct landing_put_first {
    uint64_t wish;
    uint32_t seat;
    uint32_t change;
    uint32_t version;
    uint32_t project;
    uint32_t later_1;
    uint32_t later_2;
} landing_put_first;

typedef struct landing_held {
    uint32_t seat;
    uint32_t change;
    uint32_t version;
    uint32_t behind;
    uint32_t project;
    uint8_t why;
    uint8_t later_1;
    uint16_t later_2;
    uint32_t later_3;
    uint32_t later_4;
} landing_held;

typedef struct landing_left {
    landing_key item;
    uint8_t tree[LANDING_DIGEST_BYTES];
    uint8_t proof[LANDING_DIGEST_BYTES];
    uint32_t change;
    uint32_t version;
    uint32_t seat;
    uint32_t project;
    uint32_t other_change;
    uint32_t other_version;
    uint32_t landing;
    uint32_t person;
    uint32_t check;
    uint32_t proof_bytes;
    uint32_t took_ms;
    uint32_t usual_ms;
    uint32_t reds;
    uint32_t greens;
    uint32_t reds_ahead;
    uint32_t greens_ahead;
    uint16_t name_bytes;
    uint16_t folder_bytes;
    uint16_t paths_bytes;
    uint16_t more_paths;
    uint8_t why;
    uint8_t costs;
    uint8_t refusal;
    uint8_t id_bytes;
    uint32_t later_1;
} landing_left;

typedef struct landing_fit_row {
    uint8_t commit[LANDING_DIGEST_BYTES];
    uint32_t change;
    uint32_t version;
} landing_fit_row;

typedef struct landing_fit_wanted {
    uint8_t on_commit[LANDING_DIGEST_BYTES];
    uint8_t question[LANDING_DIGEST_BYTES];
    uint32_t landing;
    uint32_t takes_back;
    uint32_t on_landing;
    uint8_t changes;
    uint8_t what;
    uint8_t id_bytes;
    uint8_t later_1;
    uint32_t later_2;
    uint32_t later_3;
} landing_fit_wanted;

typedef struct landing_run_over {
    uint64_t order;
    uint8_t order_digest[LANDING_DIGEST_BYTES];
    uint8_t output[LANDING_DIGEST_BYTES];
    uint32_t output_bytes;
    uint32_t ran_ms;
    uint32_t try;
    uint8_t exit_code;
    uint8_t how;
    uint8_t cut;
    uint8_t later_1;
    uint32_t later_2;
    uint32_t later_3;
} landing_run_over;

typedef struct landing_fitted {
    uint64_t wanted;
    uint8_t tree[LANDING_DIGEST_BYTES];
    uint8_t commit[LANDING_DIGEST_BYTES];
    uint32_t change;
    uint32_t version;
    uint32_t other_change;
    uint32_t other_version;
    uint32_t takes_back;
    uint32_t on_landing;
    uint32_t built_on_landing;
    uint16_t paths_bytes;
    uint16_t more_paths;
    uint16_t folders_bytes;
    uint8_t step;
    uint8_t steps;
    uint8_t result;
    uint8_t built_on;
    uint8_t layout;
    uint8_t protected;
    uint8_t id_bytes;
    uint8_t tree_kind;
    uint16_t later_1;
    uint32_t later_2;
} landing_fitted;

#endif

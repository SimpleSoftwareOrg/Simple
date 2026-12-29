#ifndef SYSTEMS_POSTING_EDITORIAL_YES_ROWS_YES_ROWS_H
#define SYSTEMS_POSTING_EDITORIAL_YES_ROWS_YES_ROWS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef enum yes_rows_yes {
    YES_ROWS_NONE = 0,
    YES_ROWS_COUNTS = 1,
    YES_ROWS_ENDED = 2
} yes_rows_yes;

typedef struct yes_rows_facts {
    int64_t yes_us;
    uint32_t yes_person;
    uint8_t state;
    uint8_t reason;
    uint8_t approval_why;
    uint8_t approve_again;
    uint8_t online_approved;
    uint8_t earlier_out;
    uint8_t reserved[6];
} yes_rows_facts;

typedef struct yes_rows_decision {
    const char *why;
    uint8_t yes;
    uint8_t reserved[7];
} yes_rows_decision;

typedef struct yes_rows_ask {
    const posts_state *posts;
    const posting_content_state *content;
    const uint8_t *post_id;
    core_str_t person_name;
    int64_t now_utc;
    int32_t base_offset_s;
    bool hides_person;
    uint8_t reserved[3];
} yes_rows_ask;

__attribute__((warn_unused_result)) yes_rows_decision yes_rows_decide(const yes_rows_facts *facts);
__attribute__((warn_unused_result)) uint32_t yes_rows_person_of(const posts_state *posts, const uint8_t *post_id);
void yes_rows_put(rows *builder, const yes_rows_ask *ask);

#endif

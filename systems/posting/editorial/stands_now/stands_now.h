#ifndef SYSTEMS_POSTING_EDITORIAL_STANDS_NOW_STANDS_NOW_H
#define SYSTEMS_POSTING_EDITORIAL_STANDS_NOW_STANDS_NOW_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_when/posting_when.h"

typedef enum stands_now_outcome {
    STANDS_NOW_NONE = 0,
    STANDS_NOW_WRITTEN = 1,
    STANDS_NOW_NO_ROOM = 2
} stands_now_outcome;

typedef enum stands_now_place {
    STANDS_NOW_SHOW = 0,
    STANDS_NOW_WHERE = 1,
    STANDS_NOW_APPROVED = 2
} stands_now_place;

typedef struct stands_now_format {
    const char *prefix;
    const char *end;
    bool for_schedule;
    bool is_change;
    bool is_new_yes;
    uint8_t reserved[5];
} stands_now_format;

typedef struct stands_now_ask {
    const goes_out_facts *facts;
    const goes_out_plan *plan;
    bool for_schedule;
    bool allow_own_pub;
    bool is_change;
    bool is_new_yes;
    uint8_t reserved[4];
} stands_now_ask;

typedef struct stands_now_answer {
    goes_out_say promise;
    goes_out_why why;
    int64_t moment_utc;
    posting_when_moment moment;
    core_str_t words;
    bool overflow;
    uint8_t reserved[7];
} stands_now_answer;

__attribute__((warn_unused_result)) const char *stands_now_key_unknown_words(void);
__attribute__((warn_unused_result)) posting_when_promise stands_now_to_promise(const stands_now_answer *answer);
void stands_now_read(posting_view_buf *buf, const stands_now_ask *ask, stands_now_answer *out);
__attribute__((warn_unused_result)) stands_now_outcome stands_now_answer_of(posting_view_buf *buf, const stands_now_ask *ask,
                                                                            stands_now_answer *out);
__attribute__((warn_unused_result)) bool stands_now_promise_of(posting_view_buf *buf, const stands_now_ask *ask,
                                                               posting_when_promise *out);
__attribute__((warn_unused_result)) stands_now_outcome stands_now_write_with(posting_view_buf *buf, const goes_out_facts *facts,
                                                                             const goes_out_plan *plan, const stands_now_format *format);
__attribute__((warn_unused_result)) stands_now_outcome stands_now_write(posting_view_buf *buf, const goes_out_facts *facts,
                                                                        const goes_out_plan *plan, bool for_schedule);
__attribute__((warn_unused_result)) stands_now_outcome stands_now_put(posting_view_buf *buf, const goes_out_facts *facts,
                                                                      const goes_out_plan *plan, bool is_where);
__attribute__((warn_unused_result)) stands_now_outcome stands_now_put_change(posting_view_buf *buf, const goes_out_facts *facts,
                                                                             const goes_out_plan *plan, stands_now_place place);
__attribute__((warn_unused_result)) bool stands_now_put_older_pack(posting_view_buf *buf, const posting_content_state *content,
                                                                   const uint8_t post_id[EDITORIAL_ID_BYTES]);

#endif

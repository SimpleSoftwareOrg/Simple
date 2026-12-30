#ifndef LIB_VIEW_ANSWERBAR_SRC_ANSWERBAR_INTERNAL_H
#define LIB_VIEW_ANSWERBAR_SRC_ANSWERBAR_INTERNAL_H

#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/view/answerbar/answerbar.h"

typedef struct answerbar_part {
    const char *name;
    const char *type;
    const char *key;
    const char *json;
} answerbar_part;

__attribute__((warn_unused_result)) bool answerbar_offer_hash(const answerbar_decision *decision, uint8_t offer[SCREENASKS_HASH_BYTES]);
__attribute__((warn_unused_result)) bool answerbar_same_number(const screenasks_number *left, const screenasks_number *right);
__attribute__((warn_unused_result)) bool answerbar_same_hash(const uint8_t left[SCREENASKS_HASH_BYTES], const uint8_t right[SCREENASKS_HASH_BYTES]);

__attribute__((warn_unused_result)) bool answerbar_alive(const answerbar_bar *bar, uint64_t now);
__attribute__((warn_unused_result)) answerbar_told answerbar_again(answerbar_bar *bar, const answerbar_moment *moment, answerbar_notice notice);
__attribute__((warn_unused_result)) bool answerbar_offers(const answerbar_bar *bar, uint32_t slot);
__attribute__((warn_unused_result)) uint32_t answerbar_choice(const answerbar_bar *bar);

__attribute__((warn_unused_result)) const answerbar_part *answerbar_part_at(size_t index);
__attribute__((warn_unused_result)) core_str_t answerbar_notice_words(answerbar_notice notice);
void answerbar_put_words(const answerbar_bar *bar, const answerbar_decision *decision, uint32_t slot, core_buf_t *line);
void answerbar_put_follows(const answerbar_answer *answer, core_buf_t *line);
void answerbar_put_main(const answerbar_bar *bar, const answerbar_decision *decision, core_buf_t *line);
void answerbar_put_main_follows(const answerbar_bar *bar, const answerbar_decision *decision, core_buf_t *line);
void answerbar_put_silence(const answerbar_bar *bar, const answerbar_decision *decision, core_buf_t *line);

#endif

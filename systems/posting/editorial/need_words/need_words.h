#ifndef SYSTEMS_POSTING_EDITORIAL_NEED_WORDS_NEED_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_NEED_WORDS_NEED_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    NEED_WORDS_NOTHING = 0,
    NEED_WORDS_PICTURE = 1,
    NEED_WORDS_APPROVAL = 2,
    NEED_WORDS_NEW_LOOK = 3,
    NEED_WORDS_GONE = 4,
    NEED_WORDS_REJECTED = 5,
    NEED_WORDS_PICTURE_BY_EDIT = 6,
    NEED_WORDS_PICTURE_REFUSED = 7,
    NEED_WORDS_TEXT = 8,
    NEED_WORDS_GONE_BEGUN = 9,
    NEED_WORDS_REJECTED_BEGUN = 10,
    NEED_WORDS_TOO_LONG = 11,
    NEED_WORDS_MAX = 11
};

enum { NEED_WORDS_MESSAGE_FINE = 0, NEED_WORDS_MESSAGE_GONE = 1, NEED_WORDS_MESSAGE_REJECTED = 2 };

typedef struct need_words_post {
    uint8_t state;
    uint8_t pictures;
    uint8_t pictures_least;
    uint8_t message;
    uint8_t no_event;
    uint8_t no_text;
    uint8_t has_begun;
    uint8_t too_long;
    const char *picture_refused;
    const char *picture_format;
} need_words_post;

typedef struct need_words_drafts {
    uint32_t count;
    uint32_t no_picture;
    uint32_t can_approve;
    uint32_t refused;
    uint8_t channel;
    uint8_t reserved[3];
} need_words_drafts;

__attribute__((warn_unused_result)) uint8_t need_words_of(const need_words_post *post);
__attribute__((warn_unused_result)) uint8_t need_words_after_live(bool is_gone, bool has_begun);
__attribute__((warn_unused_result)) bool need_words_is_after_live(uint8_t need);
__attribute__((warn_unused_result)) const char *need_words_action(uint8_t need);
void need_words_put_why(posting_view_buf *buf, const need_words_post *post);
__attribute__((warn_unused_result)) const char *need_words_do(uint8_t need);
__attribute__((warn_unused_result)) uint8_t need_words_sends(uint8_t need);
__attribute__((warn_unused_result)) const char *need_words_gone_core(bool has_begun);
__attribute__((warn_unused_result)) bool need_words_lacks_picture(uint8_t need);
__attribute__((warn_unused_result)) bool need_words_lacks_part(uint8_t need);
__attribute__((warn_unused_result)) const char *need_words_pack(bool event_ahead);
__attribute__((warn_unused_result)) const char *need_words_older_pack(void);
__attribute__((warn_unused_result)) const char *need_words_held_pack(void);
void need_words_put_drafts(posting_view_buf *buf, const need_words_drafts *drafts);
void need_words_refuse_pictures(posting_view_buf *buf, const need_words_post *post, const posting_when_place *place);
__attribute__((warn_unused_result)) bool need_words_pictures_missing(const posting_content_state *content, const posts_entry *entry, uint8_t *out_least);
__attribute__((warn_unused_result)) bool need_words_refuse_entry(posting_view_buf *buf, const posting_content_state *content,
                                                                 const posts_entry *entry, const posting_when_place *place);

#endif

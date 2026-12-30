#ifndef SYSTEMS_POSTING_EDITORIAL_DRAFT_FORM_SRC_DRAFT_FORM_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_DRAFT_FORM_SRC_DRAFT_FORM_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/post/post.h"
#include "systems/posting/editorial/draft_form/draft_form.h"

enum {
    DRAFT_FORM_WEEKDAYS = 7,
    DRAFT_FORM_MONTHS = 12
};

enum {
    DRAFT_FORM_CYRILLIC_LEAD = 0xD0,
    DRAFT_FORM_CYRILLIC_NEXT_LEAD = 0xD1,
    DRAFT_FORM_CYRILLIC_BYTES = 2,
    DRAFT_FORM_CYRILLIC_FIRST = 0x400,
    DRAFT_FORM_CYRILLIC_NEXT_FIRST = 0x440,
    DRAFT_FORM_CYRILLIC_IO_TAIL = 0x81,
    DRAFT_FORM_CYRILLIC_CAPITAL_TAIL_FIRST = 0x90,
    DRAFT_FORM_CYRILLIC_CAPITAL_TAIL_LAST = 0xAF,
    DRAFT_FORM_CYRILLIC_CASE_GAP = 0x20
};

typedef enum draft_form_clean {
    DRAFT_FORM_CLEAN_LINE = 0,
    DRAFT_FORM_CLEAN_TEXT = 1,
    DRAFT_FORM_CLEAN_SENTENCES = 2
} draft_form_clean;

typedef struct draft_form_writer {
    char *data;
    size_t room;
    size_t used;
    uint32_t units;
    bool letters;
    bool full;
} draft_form_writer;

typedef struct draft_form_words {
    const char *weekdays[DRAFT_FORM_WEEKDAYS];
    const char *months[DRAFT_FORM_MONTHS];
    const char *lineup;
    const char *dress;
    const char *no_dress;
    const char *tickets;
    const char *free;
    const char *per_person;
    const char *per_couple;
    const char *link;
} draft_form_words;

typedef struct draft_form_page {
    const draft_form_request *request;
    post_local_date date;
    uint32_t parts;
    bool bulgarian;
} draft_form_page;

void draft_form_put(draft_form_writer *writer, core_str_t text);
void draft_form_put_word(draft_form_writer *writer, const char *word);
void draft_form_put_number(draft_form_writer *writer, uint64_t value, uint32_t digits);
void draft_form_put_clean(draft_form_writer *writer, core_str_t text, draft_form_clean how);
__attribute__((warn_unused_result)) uint32_t draft_form_units(core_str_t text, bool letters);
__attribute__((warn_unused_result)) bool draft_form_cyrillic_capital(unsigned char tail);

__attribute__((warn_unused_result)) const draft_form_words *draft_form_words_of(bool bulgarian);
__attribute__((warn_unused_result)) bool draft_form_no_dress(core_str_t dress);
void draft_form_put_date(draft_form_writer *writer, const draft_form_page *page);

__attribute__((warn_unused_result)) bool draft_form_removed(const draft_form_request *request);
__attribute__((warn_unused_result)) bool draft_form_two_languages(const draft_form_request *request);
__attribute__((warn_unused_result)) bool draft_form_counts_letters(const draft_form_request *request);
__attribute__((warn_unused_result)) uint8_t draft_form_image_max(const draft_form_request *request);
__attribute__((warn_unused_result)) core_str_t draft_form_field(const draft_form_page *page, uint32_t part);
__attribute__((warn_unused_result)) bool draft_form_has_part(const draft_form_page *page, uint32_t part);
void draft_form_put_page(draft_form_writer *writer, draft_form_page *page);

__attribute__((warn_unused_result)) uint8_t draft_form_pick(const draft_form_request *request, draft_form_room *room, char out[EDITORIAL_IMAGES_BYTES]);
__attribute__((warn_unused_result)) bool draft_form_hash_language(const draft_form_request *request, bool bulgarian, uint8_t out[EDITORIAL_HASH_BYTES]);
__attribute__((warn_unused_result)) uint16_t draft_form_text_of_today(const draft_form_request *request, draft_form_room *room);
__attribute__((warn_unused_result)) draft_form_status draft_form_check(const draft_form_request *request);
__attribute__((warn_unused_result)) uint16_t draft_form_used_today(const draft_text_input *event, bool bulgarian);
__attribute__((warn_unused_result)) uint16_t draft_form_used(const draft_form_page *page, uint8_t image_count);

#endif

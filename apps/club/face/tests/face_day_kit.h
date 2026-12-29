#ifndef APPS_CLUB_FACE_TESTS_FACE_DAY_KIT_H
#define APPS_CLUB_FACE_TESTS_FACE_DAY_KIT_H

#include "apps/club/face/pages.h"
#include "apps/club/face/tests/face_day_stage.h"
#include "lib/view/pageblocks/pageblocks.h"

enum { DAY_KIT_STEPS = 200, DAY_KIT_BLOCKS = 4, DAY_KIT_WIDTHS = 4, DAY_KIT_WORDS_BYTES = 128, DAY_KIT_NUMBER_BYTES = 16 };

typedef struct face_day_kit {
    face_day_stage *stage;
    pageblocks_ask ask;
    pageblocks_asks asks;
    pageblocks_rules rules;
    may_asking asking;
    may_person person;
    pageblocks_bound bounds[DAY_KIT_BLOCKS];
    pageblocks_block blocks[DAY_KIT_BLOCKS];
    uint32_t block_count;
    blockpage_link links[PAGEBLOCKS_LINKS];
    uint32_t link_count;
    uint32_t nights;
    core_str_t night;
    const char *thing;
    const char *closed_page;
    const char *rows;
    const char *later;
    bool tonight_drawn;
    bool has_posts;
    bool may_press;
    bool has_money;
    char days[DAY_KIT_NUMBER_BYTES];
    char calm[DAY_KIT_WORDS_BYTES];
    char title[DAY_KIT_WORDS_BYTES];
    char clock[DAY_KIT_NUMBER_BYTES];
    pageblocks_words words;
} face_day_kit;

extern const uint32_t face_day_kit_widths[DAY_KIT_WIDTHS];

__attribute__((warn_unused_result)) face_day_kit *face_day_kit_begin(const char *block);
void face_day_kit_block(face_day_kit *kit, const char *block);
__attribute__((warn_unused_result)) bool face_day_kit_bound(const face_day_kit *kit);
void face_day_kit_all_links(face_day_kit *kit);
__attribute__((warn_unused_result)) bool face_day_kit_run(face_day_kit *kit);
__attribute__((warn_unused_result)) const char *face_day_kit_lines(void);
__attribute__((warn_unused_result)) bool face_day_kit_sound(const face_day_kit *kit);
__attribute__((warn_unused_result)) bool face_day_kit_says(const char *words);
__attribute__((warn_unused_result)) uint32_t face_day_kit_count(const char *words);
__attribute__((warn_unused_result)) const screenblock_drawn *face_day_kit_drawn(const char *block);
__attribute__((warn_unused_result)) const screenblock_row *face_day_kit_row(const char *block);

#endif

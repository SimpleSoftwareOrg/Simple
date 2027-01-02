#ifndef LIB_VIEW_BLOCKPAGE_SRC_BLOCKPAGE_INTERNAL_H
#define LIB_VIEW_BLOCKPAGE_SRC_BLOCKPAGE_INTERNAL_H

#include "lib/view/blockpage/blockpage.h"
#include "lib/view/blockpage/rename/blockpage_put.h"
#include "lib/view/blockpage/rename/blockpage_rename.h"
#include "lib/view/screenchart/screenchart.h"
#include "lib/view/screenframe/screenframe_put.h"

typedef enum {
    BLOCKPAGE_COMPONENTS = 0,
    BLOCKPAGE_KEPT,
    BLOCKPAGE_SENT,
    BLOCKPAGE_VALUES,
    BLOCKPAGE_BYTES,
    BLOCKPAGE_MESSAGE,
    BLOCKPAGE_TEXT,
    BLOCKPAGE_DRAWN,
    BLOCKPAGE_COMPUTED,
    BLOCKPAGE_SPOKEN
} blockpage_measure;

typedef struct blockpage_work {
    blockpage_piece piece;
    blockpage *build;
    core_arena_t *arena;
    const blockpage_block *block;
    const json_value_t *read;
    screenframe_page view;
    screendoc_feed feed;
    core_str_t key;
    core_buf_t parts;
    core_buf_t data;
    core_buf_t words;
    core_buf_t text;
    blockpage_rename rename;
    screenchart chart;
    screenchart_out charts;
    char *parts_bytes;
    size_t mark;
    size_t rows_text[SCREENDOC_SOURCES_MAX];
    screenchart_out rows_charts[SCREENDOC_SOURCES_MAX];
    screenframe_member members[SCREENFRAME_MEMBERS_MAX];
    core_str_t top;
    core_str_t route;
    core_str_t facts;
    uint64_t extra;
    uint32_t index;
    uint32_t pictures;
    uint32_t rows_most;
    uint32_t member_count;
    uint32_t entries_lost;
    uint32_t notes_lost;
    uint32_t buttons_lost;
    bool filled;
    bool denied;
    bool broken;
    bool full;
} blockpage_work;

__attribute__((warn_unused_result)) blockpage_work *blockpage_work_new(blockpage *build, uint32_t index, core_arena_t *arena);
void blockpage_work_again(blockpage_work *work);
__attribute__((warn_unused_result)) bool blockpage_good(const blockpage_work *work);
void blockpage_keep(blockpage_work *work, blockpage_piece *piece);

void blockpage_document(blockpage_work *work);
__attribute__((warn_unused_result)) bool blockpage_part_plain(const blockpage_work *work, uint32_t index);
__attribute__((warn_unused_result)) bool blockpage_link_gone(const blockpage_work *work, const screendoc_part *part);
__attribute__((warn_unused_result)) bool blockpage_one_row(const screendoc_source *source);
__attribute__((warn_unused_result)) bool blockpage_name_gone(const blockpage_work *work, core_str_t name);
__attribute__((warn_unused_result)) bool blockpage_link_put(blockpage_work *work, const json_value_t *action);

__attribute__((warn_unused_result)) bool blockpage_block_sound(const blockpage_work *work);
__attribute__((warn_unused_result)) bool blockpage_block_name(blockpage_work *work);
__attribute__((warn_unused_result)) bool blockpage_block_denied(const blockpage_work *work);
__attribute__((warn_unused_result)) bool blockpage_block_whole(blockpage_work *work);
__attribute__((warn_unused_result)) bool blockpage_line(blockpage_work *work, const char *why);
__attribute__((warn_unused_result)) bool blockpage_rule_waits(const blockpage_work *work);
__attribute__((warn_unused_result)) bool blockpage_ruled(const blockpage_work *work);
__attribute__((warn_unused_result)) bool blockpage_pair_asked(const blockpage *build);
__attribute__((warn_unused_result)) bool blockpage_lead_active(const blockpage_block *block);
void blockpage_lead_data(blockpage_work *work);
void blockpage_block_data(blockpage_work *work);
void blockpage_line_data(blockpage_work *work, core_str_t line, bool open);

__attribute__((warn_unused_result)) bool blockpage_weigh_parts(blockpage_work *work);
__attribute__((warn_unused_result)) bool blockpage_weigh_data(blockpage_work *work, uint64_t path);
void blockpage_weigh_name(blockpage_work *work);
__attribute__((warn_unused_result)) bool blockpage_weigh_block(blockpage_work *work);
void blockpage_sum(const blockpage *build, blockpage_cost *sum);
__attribute__((warn_unused_result)) bool blockpage_within(const blockpage_cost *sum);
__attribute__((warn_unused_result)) blockpage_end blockpage_shorten(blockpage *build);

void blockpage_ways_keep(blockpage *build);
__attribute__((warn_unused_result)) bool blockpage_has_ways(const blockpage *build);
void blockpage_ways_parts(blockpage_work *work);
void blockpage_head_parts(blockpage_work *work);
void blockpage_head_words(blockpage_work *work);
__attribute__((warn_unused_result)) bool blockpage_has_menu(const blockpage *build);
__attribute__((warn_unused_result)) core_str_t blockpage_menu_lit(const blockpage *build);
void blockpage_menu_parts(blockpage_work *work);
void blockpage_menu_words(blockpage_work *work);
__attribute__((warn_unused_result)) bool blockpage_lists_pages(const blockpage *build);
__attribute__((warn_unused_result)) bool blockpage_names_who(const blockpage *build);
__attribute__((warn_unused_result)) bool blockpage_has_side(const blockpage *build);
void blockpage_pages_parts(blockpage_work *work);
void blockpage_notes_parts(blockpage_work *work);
void blockpage_notes_words(blockpage_work *work);
__attribute__((warn_unused_result)) bool blockpage_own(blockpage_work *work);
__attribute__((warn_unused_result)) bool blockpage_send(blockpage_work *work, const blockpage_cost *sum, core_buf_t *lines);

#endif

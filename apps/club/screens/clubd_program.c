#include "apps/club/screens/clubd_program.h"

#include <string.h>

#include "apps/club/face/approval/approval.h"
#include "apps/club/face/face_bar_words.h"
#include "apps/club/face/face_day_words.h"
#include "apps/club/face/face_knowhow_words.h"
#include "apps/club/face/face_money_words.h"
#include "apps/club/face/face_posts_words.h"
#include "apps/club/face/joins/face_joins.h"
#include "apps/club/face/looks.h"
#include "apps/club/face/pages.h"
#include "systems/front/system/front_needs.h"

typedef struct program_words {
    const char *block;
    const pageblocks_words *words;
    uint32_t count;
    uint8_t reserved[4];
} program_words;

static const face_look *const program_looks[] = {
    &club_look_calendar_upcoming, &club_look_calendar_night, &club_look_calendar_line_up_due, &club_look_shifts_mine,
    &club_look_pos_list_categories, &club_look_pos_list_products, &club_look_pos_product, &club_look_pos_check_changes,
    &club_look_pos_waiting_groups, &club_look_recipes_get, &club_look_knowhow_list, &club_look_knowhow_get,
    &club_look_posting_not_sent_posts, &club_look_posting_waiting_posts, &club_look_posting_waiting_count, &club_look_posting_key_store,
    &club_look_posting_planned_posts, &club_look_posting_one_post, &club_look_posting_one_yes, &club_look_money_night,
    &club_look_money_night_bar, &club_look_money_night_door, &club_look_money_night_costs, &club_look_money_night_tips,
    &club_look_money_month,
};

enum { PROGRAM_LOOKS = sizeof program_looks / sizeof program_looks[0] };

static const screenfile_join program_joins[] = {
    {.read = "club.night", .table = &night_table, .fill = face_join_tonight},
    {.read = "club.night_plan", .table = &night_plan_table, .fill = face_join_night_plan},
    {.read = "club.month", .table = &month_table, .fill = face_join_month},
    {.read = "club.shifts", .table = &mine_table, .fill = face_join_my_shifts},
    {.read = "club.next_shift", .table = &mine_next_table, .fill = face_join_next_shift},
    {.read = "club.reading", .table = &reading_table, .fill = face_join_reading},
    {.read = "club.waits", .table = &waits_table, .fill = face_join_waits},
    {.read = "club.approval", .table = &face_approval_table, .fill = face_approval_fill},
};

static const program_words program_words_rows[] = {
    {.block = "tonight", .words = face_words_night, .count = 1},
    {.block = "night_plan", .words = face_words_night, .count = 1},
    {.block = "month", .words = face_words_night, .count = 1},
    {.block = "my_shifts", .words = face_words_my_shifts, .count = 1},
    {.block = "next_shift", .words = face_words_my_shifts, .count = 1},
    {.block = "coming", .words = face_words_coming, .count = 1},
    {.block = "next_nights", .words = face_words_coming_later, .count = 1},
    {.block = "earlier_nights", .words = face_words_earlier, .count = 1},
    {.block = "articles", .words = face_words_articles, .count = 1},
    {.block = "must_read", .words = face_words_must_read, .count = 1},
    {.block = "waits", .words = face_words_waits, .count = 1},
    {.block = "article", .words = face_words_article, .count = 1},
    {.block = "categories", .words = face_words_categories, .count = 1},
    {.block = "products", .words = face_words_products, .count = 2},
    {.block = "product", .words = face_words_product, .count = 2},
    {.block = "till_changes", .words = face_words_till_changes, .count = 2},
};

static screenblock_read_need program_needs[PROGRAM_LOOKS];

static const pageblocks_words *program_words_of(const char *block, uint32_t source) {
    for (size_t index = 0; index < sizeof program_words_rows / sizeof program_words_rows[0]; index++) {
        const program_words *row = &program_words_rows[index];
        if (strcmp(row->block, block) == 0) return source < row->count ? &row->words[source] : NULL;
    }
    if (source > 0) return NULL;
    const pageblocks_words *money = face_money_words_of(block);
    return money != NULL ? money : face_posts_words_of(block, false);
}

static const screenblock_rights program_rights = {.reads = program_needs, .classes = club_class_needs, .read_count = PROGRAM_LOOKS,
                                                  .class_count = SCREENBLOCK_CLASSES};

static screenblock_need program_need_of(const char *read) {
    const may_need *need = may_need_of(&front_needs, core_str_from_cstr(read));
    screenblock_need told = {0};
    if (need == NULL) return told;
    told.kind = need->kind;
    told.rule = need->kind == MAY_AREA ? need->rule : (uint8_t)SCREENBLOCK_ALL;
    for (uint32_t index = 0; need->kind == MAY_AREA && index < MAY_TERMS && need->term[index].area != 0; index++) {
        told.terms[index] = (screenblock_term){.area = need->term[index].area, .level = need->term[index].level};
        told.term_count++;
    }
    return told;
}

const screenfile_program *clubd_program(void) {
    static screenfile_program program = {.looks = program_looks, .joins = program_joins, .documents = &club_documents, .rights = &program_rights,
                                         .words = program_words_of, .look_count = PROGRAM_LOOKS,
                                         .join_count = sizeof program_joins / sizeof program_joins[0]};
    if (program.areas != NULL) return &program;
    for (size_t index = 0; index < PROGRAM_LOOKS; index++) {
        program_needs[index] = (screenblock_read_need){.read = program_looks[index]->read, .need = program_need_of(program_looks[index]->read)};
    }
    program.areas = front_needs.areas;
    return &program;
}

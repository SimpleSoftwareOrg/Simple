#include "apps/club/screens/clubd_program.h"

#include <string.h>

#include "apps/club/face/joins/face_joins.h"
#include "apps/club/face/looks.h"
#include "apps/club/face/pages.h"
#include "systems/front/system/front_needs.h"

static const face_look *const program_looks[] = {
    &club_look_calendar_upcoming, &club_look_calendar_night, &club_look_calendar_line_up_due, &club_look_shifts_mine,
    &club_look_pos_list_categories, &club_look_pos_list_products, &club_look_pos_product, &club_look_pos_check_changes,
    &club_look_pos_waiting_groups, &club_look_recipes_get, &club_look_knowhow_list, &club_look_knowhow_get,
    &club_look_posting_not_sent_posts, &club_look_posting_waiting_posts, &club_look_posting_waiting_count, &club_look_posting_key_store,
    &club_look_posting_planned_posts, &club_look_posting_one_post, &club_look_posting_one_yes, &club_look_money_night,
    &club_look_money_night_bar, &club_look_money_night_door, &club_look_money_night_costs, &club_look_money_night_tips,
    &club_look_money_month, &club_look_money_month_gaps, &club_look_money_month_till, &club_look_money_month_table, &club_look_money_month_table_head,
    &club_look_money_month_table_bills, &club_look_money_month_table_sugs, &club_look_bank_card_check, &club_look_system_now, &club_look_system_requests,
    &club_look_system_outside, &club_look_system_room,
    &club_look_system_slowest, &club_look_system_tables,
};

_Static_assert(sizeof program_looks / sizeof program_looks[0] == CLUBD_PROGRAM_LOOKS, "every read that is drawn has a place for its need");

static const screenfile_join program_joins[] = {
    {.read = "club.night", .table = &night_table, .fill = face_join_tonight},
    {.read = "club.night_plan", .table = &night_table, .fill = face_join_night_plan},
    {.read = "club.month", .table = &month_table, .fill = face_join_month},
    {.read = "club.waits", .table = &waits_table, .fill = face_join_waits},
};

static screenblock_need program_need_of(const char *read) {
    const may_need *need = may_need_of(&front_needs, core_str_from_cstr(read));
    screenblock_need told = {0};
    if (need == NULL) return told;
    told.kind = need->kind;
    told.rule = SCREENBLOCK_ALL;
    if (need->kind == MAY_AREA) told.rule = need->rule;
    for (uint32_t index = 0; need->kind == MAY_AREA && index < MAY_TERMS && need->term[index].area != 0; index++) {
        told.terms[index] = (screenblock_term){.area = need->term[index].area, .level = need->term[index].level};
        told.term_count++;
    }
    return told;
}

void clubd_program_open(clubd_program_room *room) {
    for (size_t index = 0; index < CLUBD_PROGRAM_LOOKS; index++) {
        room->needs[index] = (screenblock_read_need){.read = program_looks[index]->read, .need = program_need_of(program_looks[index]->read)};
    }
    room->rights = (screenblock_rights){.reads = room->needs, .classes = club_class_needs, .read_count = CLUBD_PROGRAM_LOOKS,
                                        .class_count = SCREENBLOCK_CLASSES};
    room->program = (screenfile_program){.looks = program_looks, .joins = program_joins, .areas = front_needs.areas,
                                         .documents = &club_documents, .rights = &room->rights, .look_count = CLUBD_PROGRAM_LOOKS,
                                         .join_count = sizeof program_joins / sizeof program_joins[0]};
}

#include "apps/club/face/reach/face_states.h"

#include <stddef.h>

#include "apps/club/face/looks.h"

typedef struct states_row {
    const face_look *look;
    const char *names[FACE_STATES];
} states_row;

static const states_row states_rows[] = {
    {&club_look_calendar_upcoming, {"venue.calendar"}},
    {&club_look_calendar_night, {"venue.calendar", "venue.calendar_content"}},
    {&club_look_calendar_line_up_due, {"venue.calendar", "venue.calendar_content"}},
    {&club_look_shifts_mine, {"staff.roster", "venue.calendar", "venue.people"}},
    {&club_look_pos_list_categories, {"pos.menu"}},
    {&club_look_pos_list_products, {"pos.menu"}},
    {&club_look_pos_product, {"pos.menu"}},
    {&club_look_pos_check_changes, {"pos.menu"}},
    {&club_look_pos_waiting_groups, {"pos.menu"}},
    {&club_look_recipes_get, {"pos.menu", "recipes.book"}},
    {&club_look_money_night, {"money.sales_shared", "money.bank", "mix.book", "money.costs", "money.venue"}},
    {&club_look_money_night_costs, {"money.costs", "money.venue", "money.sales_shared"}},
    {&club_look_money_night_tips, {"money.sales_shared", "money.bank"}},
    {&club_look_money_month,
     {"money.costs", "money.venue", "money.sales_shared", "supply.book", "supply.nights", "recipes.book", "recipes.sold", "mix.book",
      "mix.entries"}},
    {&club_look_money_month_gaps,
     {"money.costs", "money.venue", "money.sales_shared", "supply.book", "supply.nights", "recipes.book", "recipes.sold", "mix.book",
      "mix.entries"}},
    {&club_look_money_month_till, {"money.costs", "money.venue", "money.sales_shared"}},
    {&club_look_money_month_table,
     {"money.costs", "money.venue", "money.sales_shared", "supply.book", "supply.nights", "recipes.book", "recipes.sold", "mix.book",
      "mix.entries"}},
    {&club_look_money_month_table_head,
     {"money.costs", "money.venue", "money.sales_shared", "supply.book", "supply.nights", "recipes.book", "recipes.sold", "mix.book",
      "mix.entries"}},
    {&club_look_money_month_table_bills,
     {"money.costs", "money.venue", "money.sales_shared", "supply.book", "supply.nights", "recipes.book", "recipes.sold", "mix.book",
      "mix.entries"}},
    {&club_look_money_month_table_sugs,
     {"money.costs", "money.venue", "money.sales_shared", "supply.book", "supply.nights", "recipes.book", "recipes.sold", "mix.book",
      "mix.entries"}},
    {&club_look_money_night_bar, {"money.sales_shared", "mix.book"}},
    {&club_look_money_night_door, {"money.sales_shared", "mix.book", "mix.entries", "mix.schemes", "mix.free"}},
    {&club_look_bank_card_check, {"money.bank", "money.sales_shared"}},
    {&club_look_knowhow_list, {"house.roles", "knowhow.book", "knowhow.text", "knowhow.receipts"}},
    {&club_look_knowhow_get, {"house.roles", "knowhow.book", "knowhow.text", "knowhow.receipts"}},
    {&club_look_posting_not_sent_posts,
     {"editorial.posts", "editorial.publications", "editorial.drafting", "editorial.posting_alerts",
      "editorial.pub_marks", "posting.content", "editorial.pub_follow", "editorial.rules",
      "editorial.week_batch", "editorial.schedule", "editorial.posting_view_messages", "editorial.setup_owners", "editorial.posting_access"}},
    {&club_look_posting_waiting_posts,
     {"editorial.posts", "editorial.publications", "editorial.drafting", "editorial.posting_alerts",
      "editorial.pub_marks", "posting.content", "editorial.pub_follow", "editorial.rules",
      "editorial.week_batch", "editorial.schedule", "editorial.posting_view_messages", "editorial.setup_owners", "editorial.posting_access"}},
    {&club_look_posting_waiting_count,
     {"editorial.posts", "editorial.publications", "editorial.drafting", "editorial.posting_alerts",
      "editorial.pub_marks", "posting.content", "editorial.pub_follow", "editorial.rules",
      "editorial.week_batch", "editorial.schedule", "editorial.posting_view_messages", "editorial.setup_owners", "editorial.posting_access"}},
    {&club_look_posting_key_store, {"channels.keys", "channels.sync", "posting.content", "editorial.notices"}},
    {&club_look_posting_planned_posts,
     {"editorial.posts", "editorial.publications", "editorial.drafting", "editorial.posting_alerts",
      "editorial.pub_marks", "posting.content", "editorial.pub_follow", "editorial.rules",
      "editorial.week_batch", "editorial.schedule", "editorial.posting_view_messages", "editorial.setup_owners", "editorial.posting_access"}},
    {&club_look_posting_one_post,
     {"editorial.posts", "editorial.publications", "editorial.drafting", "editorial.posting_alerts",
      "editorial.pub_marks", "posting.content", "editorial.pub_follow", "editorial.rules",
      "editorial.week_batch", "editorial.schedule", "editorial.posting_view_messages", "editorial.setup_owners", "editorial.posting_access"}},
    {&club_look_posting_one_yes,
     {"editorial.posts", "editorial.publications", "editorial.drafting", "editorial.posting_alerts",
      "editorial.pub_marks", "posting.content", "editorial.pub_follow", "editorial.rules",
      "editorial.week_batch", "editorial.schedule", "editorial.posting_view_messages", "editorial.setup_owners", "editorial.posting_access",
      "venue.people"}},
    {&club_look_system_now, {"notify.watch"}},
    {&club_look_system_requests, {NULL}},
    {&club_look_system_outside, {"outside.status"}},
    {&club_look_system_room, {NULL}},
    {&club_look_system_slowest, {NULL}},
    {&club_look_system_tables, {NULL}},
};

static uint32_t states_count_of(const states_row *entry) {
    uint32_t count = 0;
    while (count < FACE_STATES && entry->names[count] != NULL) count++;
    return count;
}

uint32_t face_states_of(const face_look *look, const char *const **names) {
    for (size_t index = 0; index < sizeof states_rows / sizeof states_rows[0]; index++) {
        if (states_rows[index].look != look) continue;
        *names = states_rows[index].names;
        return states_count_of(&states_rows[index]);
    }
    *names = NULL;
    return 0;
}

bool face_states_at(uint32_t index, face_states_row *row) {
    if (row == NULL || index >= sizeof states_rows / sizeof states_rows[0]) return false;
    *row = (face_states_row){.look = states_rows[index].look, .names = states_rows[index].names, .count = states_count_of(&states_rows[index])};
    return true;
}

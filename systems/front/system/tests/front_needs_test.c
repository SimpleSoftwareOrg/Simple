#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/system/front_needs.h"
#include "systems/front/system/front_table.h"
#include "systems/front/system/tests/needs_pinned.h"
#include "systems/front/system/tests/needs_rules.h"

enum { NEED_TEXT_BYTES = 96, PINNED_ROWS = sizeof needs_pinned / sizeof needs_pinned[0] };

static needs_rules_tables club_needs(void) {
    return (needs_rules_tables){.needs = &front_needs, .whys = &front_need_whys, .actions = front_actions, .page_reads = front_page_reads,
                                .action_count = FRONT_ACTIONS, .page_read_count = FRONT_PAGE_READS};
}

static const char *broken_rule(const needs_rules_tables *tables) {
    const char *action = "";
    const char *fault = needs_rules_broken(tables, &action);
    return fault == NULL ? "" : fault;
}

static void t_every_action_of_the_club_has_one_need_and_one_reason(ctest_t *test) {
    needs_rules_tables tables = club_needs();
    const char *action = "";
    const char *fault = needs_rules_broken(&tables, &action);
    CHECK_EQ_STR(test, fault == NULL ? "" : fault, "");
    CHECK_EQ_STR(test, fault == NULL ? "" : action, "");
}

static void t_the_needs_are_sound(ctest_t *test) {
    const char *problem = "";
    CHECK(test, may_needs_sound(&front_needs, &problem));
    CHECK_EQ_STR(test, problem, "");
}

static void add_words(char *text, const char *words) {
    size_t used = strlen(text);
    (void)snprintf(text + used, NEED_TEXT_BYTES - used, "%s", words);
}

static void add_terms(char *text, const may_need *need) {
    for (size_t index = 0; index < MAY_TERMS && need->term[index].area != 0; index++) {
        const may_area *area = may_area_of(front_needs.areas, need->term[index].area);
        if (index > 0) add_words(text, need->rule == MAY_ANY ? " or " : " and ");
        add_words(text, area == NULL ? "nowhere" : area->name);
        add_words(text, need->term[index].level == MAY_CHANGE ? " 2" : " 1");
    }
}

static void need_in_words(char *text, const char *action) {
    const may_need *need = may_need_of(&front_needs, core_str_from_cstr(action));
    (void)snprintf(text, NEED_TEXT_BYTES, "%s ", action);
    if (need == NULL) return;
    add_words(text, need->writes == 0 ? "looks: " : "changes: ");
    if (need->kind == MAY_BASIC) add_words(text, "basic");
    if (need->kind == MAY_OWN) add_words(text, "own");
    if (need->kind == MAY_OWNER) add_words(text, need->term[0].area == 0 ? "owner" : "owner with ");
    add_terms(text, need);
}

static bool written_in_this_test(const char *action) {
    bool found = false;
    for (size_t index = 0; index < PINNED_ROWS; index++) found = found || strcmp(needs_pinned[index].action, action) == 0;
    for (size_t index = 0; index < FRONT_PAGE_READS; index++) found = found || strcmp(front_page_reads[index], action) == 0;
    return found;
}

static const char *need_not_written(void) {
    for (size_t part = 0; part < front_needs.part_count; part++) {
        for (size_t row = 0; row < front_needs.part_counts[part]; row++) {
            const char *action = front_needs.parts[part][row].action;
            if (!written_in_this_test(action)) return action;
        }
    }
    return "";
}

static void t_the_needs_are_the_ones_written_here(ctest_t *test) {
    CHECK_EQ_STR(test, need_not_written(), "");
    for (size_t index = 0; index < PINNED_ROWS; index++) {
        char text[NEED_TEXT_BYTES];
        char wanted[NEED_TEXT_BYTES];
        need_in_words(text, needs_pinned[index].action);
        (void)snprintf(wanted, sizeof wanted, "%s %s", needs_pinned[index].action, needs_pinned[index].need);
        CHECK_EQ_STR(test, text, wanted);
    }
}

static uint32_t looks_of_the_viewer(ctest_t *test, const may_needs *needs, uint8_t door) {
    may_asking asking = {.now_s = 1800000000, .caller = MAY_CALLER_VIEWER, .door = door};
    uint32_t allowed = 0;
    for (size_t index = 0; index < PINNED_ROWS; index++) {
        core_str_t action = core_str_from_cstr(needs_pinned[index].action);
        const may_need *need = may_need_of(needs, action);
        bool passes = may_decide(needs, &asking, action).allowed;
        CHECK(test, need != NULL);
        CHECK_EQ_STR(test, passes && need->writes != 0 ? need->action : "", "");
        allowed += passes ? 1u : 0u;
    }
    return allowed;
}

static const char *const viewer_opens[] = {
    "calendar.upcoming", "calendar.night", "shifts.mine",  "pos.list_categories",    "pos.list_products",     "pos.product",           "pos.check_changes",
    "pos.waiting_groups", "recipes.get",   "knowhow.list", "knowhow.get",            "posting.not_sent_posts", "posting.waiting_posts", "posting.planned_posts",
    "posting.one_post",   "posting.one_yes", "money.night"};
enum { VIEWER_OPENS = sizeof viewer_opens / sizeof viewer_opens[0], VIEWER_ACTIONS = 9 };

static void t_the_viewer_opens_the_reads_written_here_and_nothing_else(ctest_t *test) {
    may_asking asking = {.now_s = 1800000000, .caller = MAY_CALLER_VIEWER, .door = MAY_DOOR_PAGE};
    CHECK_EQ_U64(test, front_needs.viewer_count, VIEWER_OPENS);
    for (size_t index = 0; index < VIEWER_OPENS; index++) {
        CHECK_EQ_STR(test, index < front_needs.viewer_count ? front_needs.viewer[index] : "", viewer_opens[index]);
        CHECK(test, may_decide(&front_needs, &asking, core_str_from_cstr(viewer_opens[index])).allowed);
    }
    CHECK_EQ_U64(test, looks_of_the_viewer(test, &front_needs, MAY_DOOR_PAGE), VIEWER_ACTIONS);
    CHECK_EQ_U64(test, looks_of_the_viewer(test, &front_needs, MAY_DOOR_CLAUDE), 0);
}

static void t_guests_cases_and_the_inbox_stay_closed_for_the_viewer(ctest_t *test) {
    static const char *const closed[] = {"cases.", "inbox.", "reservations.", "people.", "feedback.", "cash.", "bank.", "labour."};
    for (size_t index = 0; index < front_needs.viewer_count; index++) {
        for (size_t family = 0; family < sizeof closed / sizeof closed[0]; family++) {
            CHECK(test, !core_str_starts_with(core_str_from_cstr(front_needs.viewer[index]), core_str_from_cstr(closed[family])));
        }
    }
}

static void t_no_changing_action_opens_for_the_viewer_even_when_named(ctest_t *test) {
    static const char *names[PINNED_ROWS];
    may_needs all = front_needs;
    uint32_t looks = 0;
    for (size_t index = 0; index < PINNED_ROWS; index++) {
        const may_need *need = may_need_of(&front_needs, core_str_from_cstr(needs_pinned[index].action));
        names[index] = needs_pinned[index].action;
        looks += need != NULL && need->writes == 0 ? 1u : 0u;
    }
    all.viewer = names;
    all.viewer_count = PINNED_ROWS;
    CHECK_EQ_U64(test, looks_of_the_viewer(test, &all, MAY_DOOR_PAGE), looks);
    CHECK_EQ_U64(test, looks_of_the_viewer(test, &all, MAY_DOOR_CLAUDE), 0);
    CHECK_EQ_U64(test, looks, 100);
}

static void t_the_reads_of_a_page_alone_need_what_their_family_needs(ctest_t *test) {
    static const char *const pinned[] = {
        "calendar.night looks: basic", "calendar.line_up_due looks: owner", "pos.product looks: basic", "pos.waiting_groups looks: owner",
        "posting.not_sent_posts looks: owner", "posting.waiting_posts looks: owner", "posting.waiting_count looks: owner", "posting.key_store looks: owner",
        "posting.planned_posts looks: owner",
        "posting.one_post looks: owner", "posting.one_yes looks: owner", "money.night looks: owner",
        "money.night_bar looks: owner", "money.night_door looks: owner",
        "money.night_costs looks: owner", "money.night_tips looks: owner",
        "money.month looks: owner", "money.month_gaps looks: owner", "money.month_till looks: owner", "money.month_table looks: owner",
        "money.month_table_head looks: owner", "money.month_table_bills looks: owner",
        "money.month_table_sugs looks: owner", "bank.card_check looks: owner", "system.now looks: owner",
        "system.requests looks: owner", "system.outside looks: owner",
        "system.room looks: owner", "system.slowest looks: owner", "system.tables looks: owner"};
    CHECK_EQ_U64(test, FRONT_PAGE_READS, sizeof pinned / sizeof pinned[0]);
    for (size_t index = 0; index < FRONT_PAGE_READS; index++) {
        char text[NEED_TEXT_BYTES];
        need_in_words(text, front_page_reads[index]);
        CHECK_EQ_STR(test, text, pinned[index]);
    }
}

static void t_no_need_is_tied_to_a_door_yet(ctest_t *test) {
    for (size_t part = 0; part < front_needs.part_count; part++) {
        for (size_t row = 0; row < front_needs.part_counts[part]; row++) {
            CHECK_EQ_U64(test, front_needs.parts[part][row].door, 0);
        }
    }
}

static void t_seven_arguments_need_more_than_their_action(ctest_t *test) {
    static const char *const pinned[7] = {"shifts.assign pay_cents pay",           "shifts.add pay_cents pay",
                                          "reservations.update notes contacts",    "reservations.book phone contacts",
                                          "reservations.book email contacts",      "reservations.book notes contacts",
                                          "cash.add replaces_entry_id night"};
    CHECK_EQ_U64(test, front_needs.argument_count, 42);
    for (size_t index = 0; index < front_needs.argument_count && index < 7; index++) {
        char text[NEED_TEXT_BYTES];
        const may_argument_row *row = &front_needs.arguments[index];
        const may_area *area = may_area_of(front_needs.areas, row->term.area);
        (void)snprintf(text, sizeof text, "%s %s %s", row->action, row->argument, area == NULL ? "nowhere" : area->name);
        CHECK_EQ_STR(test, text, pinned[index]);
        CHECK_EQ_U64(test, row->term.level, 2);
    }
}

static bool argument_open(const may_person *person, const char *action, const char *argument) {
    const may_asking asking = {.person = person, .now_s = 1, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    return may_argument(&front_needs, &asking, core_str_from_cstr(action), core_str_from_cstr(argument));
}

static void t_nineteen_arguments_need_no_more_than_their_action(ctest_t *test) {
    static const char *const pinned[19][2] = {
        {"calendar.upcoming", "limit"},   {"calendar.upcoming", "later"},    {"calendar.upcoming", "past"},
        {"calendar.night", "night"},      {"shifts.mine", "night"},            {"shifts.mine", "days"},            {"shifts.mine", "next"},
        {"pos.list_categories", "group"}, {"pos.list_products", "category"}, {"pos.product", "product"},  {"recipes.get", "product"},
        {"knowhow.list", "to_read"},      {"knowhow.get", "article"},          {"posting.one_post", "post"},
        {"posting.not_sent_posts", "limit"}, {"posting.waiting_posts", "limit"}, {"posting.key_store", "show"}, {"posting.planned_posts", "limit"},
        {"money.night", "night"}};
    static const may_person person = {.person = 1, .flags = MAY_IS_ACTIVE};
    static const may_person owner = {.person = 1, .flags = MAY_IS_ACTIVE | MAY_IS_OWNER};
    static const may_person nobody = {.person = 1};
    for (size_t index = 0; index < 19; index++) {
        const may_argument_row *row = &front_needs.arguments[7 + index];
        CHECK_EQ_STR(test, row->action, pinned[index][0]);
        CHECK_EQ_STR(test, row->argument, pinned[index][1]);
        CHECK_EQ_U64(test, row->term.area, 0);
        CHECK_EQ_U64(test, row->term.level, 0);
        CHECK(test, argument_open(&owner, row->action, row->argument));
        CHECK(test, argument_open(&person, row->action, row->argument) == (index < 13));
        CHECK(test, !argument_open(&nobody, row->action, row->argument));
    }
}

static void t_an_argument_without_a_row_stays_refused(ctest_t *test) {
    static const char *const strange[][2] = {{"calendar.upcoming", "brand"}, {"calendar.upcoming", "date"}, {"calendar.night", "date"},
                                             {"calendar.night", "limit"},    {"shifts.mine", "person"},     {"shifts.mine", "offset"},
                                             {"shifts.list", "night"},       {"calendar.find", "date"},     {"shifts.mine", ""},
                                             {"pos.list_products", "group"}, {"pos.product", "category"},   {"recipes.set", "product"}};
    static const may_person person = {.person = 1, .flags = MAY_IS_ACTIVE};
    for (size_t index = 0; index < sizeof strange / sizeof strange[0]; index++) {
        CHECK(test, !argument_open(&person, strange[index][0], strange[index][1]));
    }
}

static const declare_action two_actions[2] = {{.family = "tea", .name = "pour"}, {.family = "tea", .name = "taste"}};
static const may_need two_needs[2] = {{.action = "tea.pour", .kind = MAY_BASIC, .writes = 1}, {.action = "tea.taste", .kind = MAY_BASIC}};
static const front_why two_whys[2] = {{"tea.pour", "Somebody has to."}, {"tea.taste", "It is good."}};

typedef struct small_club {
    const may_need *need_part;
    const front_why *why_part;
    size_t need_count;
    size_t why_count;
    uint16_t action_count;
} small_club;

static const char *rule_broken_beside(const small_club *club, const char *const *page_reads, uint16_t page_read_count) {
    may_needs needs = {.parts = &club->need_part, .part_counts = &club->need_count, .part_count = 1};
    front_whys whys = {.parts = &club->why_part, .part_counts = &club->why_count, .part_count = 1};
    needs_rules_tables tables = {.needs = &needs, .whys = &whys, .actions = two_actions, .page_reads = page_reads,
                                 .action_count = club->action_count, .page_read_count = page_read_count};
    return broken_rule(&tables);
}

static const char *rule_broken_by(const small_club *club) {
    return rule_broken_beside(club, NULL, 0);
}

static void t_a_missing_or_double_need_breaks_the_rules(ctest_t *test) {
    const may_need twice[3] = {two_needs[0], two_needs[1], two_needs[0]};
    CHECK_EQ_STR(test, rule_broken_by(&(small_club){two_needs, two_whys, 2, 2, 2}), "");
    CHECK_EQ_STR(test, rule_broken_by(&(small_club){two_needs, two_whys, 1, 2, 2}), "an action has no need");
    CHECK_EQ_STR(test, rule_broken_by(&(small_club){twice, two_whys, 3, 2, 2}), "an action has two needs");
    CHECK_EQ_STR(test, rule_broken_by(&(small_club){two_needs, two_whys, 2, 1, 1}), "a need belongs to no action");
}

static void t_a_missing_or_double_reason_breaks_the_rules(ctest_t *test) {
    const front_why twice[3] = {two_whys[0], two_whys[1], two_whys[1]};
    CHECK_EQ_STR(test, rule_broken_by(&(small_club){two_needs, two_whys, 2, 1, 2}), "an action has no reason");
    CHECK_EQ_STR(test, rule_broken_by(&(small_club){two_needs, twice, 2, 3, 2}), "an action has two reasons");
    CHECK_EQ_STR(test, rule_broken_by(&(small_club){two_needs, two_whys, 1, 2, 1}), "a reason belongs to no action");
}

static void t_a_read_of_pages_only_has_a_need_and_is_no_action(ctest_t *test) {
    static const char *const taste[1] = {"tea.taste"};
    static const char *const smell[1] = {"tea.smell"};
    CHECK_EQ_STR(test, rule_broken_beside(&(small_club){two_needs, two_whys, 2, 2, 1}, taste, 1), "");
    CHECK_EQ_STR(test, rule_broken_beside(&(small_club){two_needs, two_whys, 2, 2, 2}, taste, 1), "a read of pages only is an action too");
    CHECK_EQ_STR(test, rule_broken_beside(&(small_club){two_needs, two_whys, 2, 2, 2}, smell, 1), "an action has no need");
    CHECK_EQ_STR(test, rule_broken_beside(&(small_club){two_needs, two_whys, 2, 2, 1}, smell, 0), "a need belongs to no action");
}

static const char *rule_broken_by_the_reason(const char *why) {
    const front_why whys[2] = {two_whys[0], {"tea.taste", why}};
    return rule_broken_by(&(small_club){two_needs, whys, 2, 2, 2});
}

static void t_a_reason_is_one_sentence_of_at_most_eighty_bytes(ctest_t *test) {
    char why[82];
    memset(why, 'a', sizeof why);
    why[79] = '.';
    why[80] = '\0';
    CHECK_EQ_STR(test, rule_broken_by_the_reason(why), "");
    why[79] = 'a';
    why[80] = '.';
    why[81] = '\0';
    CHECK_EQ_STR(test, rule_broken_by_the_reason(why), "a reason is not one short sentence");
    CHECK_EQ_STR(test, rule_broken_by_the_reason(NULL), "a reason is not one short sentence");
    CHECK_EQ_STR(test, rule_broken_by_the_reason(""), "a reason is not one short sentence");
    CHECK_EQ_STR(test, rule_broken_by_the_reason("No full stop"), "a reason is not one short sentence");
}

CTEST_SUITE("front_needs", {"every_action_of_the_club_has_one_need_and_one_reason", t_every_action_of_the_club_has_one_need_and_one_reason},
            {"the_needs_are_sound", t_the_needs_are_sound},
            {"the_needs_are_the_ones_written_here", t_the_needs_are_the_ones_written_here},
            {"the_viewer_opens_the_reads_written_here_and_nothing_else", t_the_viewer_opens_the_reads_written_here_and_nothing_else},
            {"guests_cases_and_the_inbox_stay_closed_for_the_viewer", t_guests_cases_and_the_inbox_stay_closed_for_the_viewer},
            {"no_changing_action_opens_for_the_viewer_even_when_named", t_no_changing_action_opens_for_the_viewer_even_when_named},
            {"the_reads_of_a_page_alone_need_what_their_family_needs", t_the_reads_of_a_page_alone_need_what_their_family_needs},
            {"no_need_is_tied_to_a_door_yet", t_no_need_is_tied_to_a_door_yet},
            {"seven_arguments_need_more_than_their_action", t_seven_arguments_need_more_than_their_action},
            {"nineteen_arguments_need_no_more_than_their_action", t_nineteen_arguments_need_no_more_than_their_action},
            {"an_argument_without_a_row_stays_refused", t_an_argument_without_a_row_stays_refused},
            {"a_read_of_pages_only_has_a_need_and_is_no_action", t_a_read_of_pages_only_has_a_need_and_is_no_action},
            {"a_missing_or_double_need_breaks_the_rules", t_a_missing_or_double_need_breaks_the_rules},
            {"a_missing_or_double_reason_breaks_the_rules", t_a_missing_or_double_reason_breaks_the_rules},
            {"a_reason_is_one_sentence_of_at_most_eighty_bytes", t_a_reason_is_one_sentence_of_at_most_eighty_bytes})

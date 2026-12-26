#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/front/system/front_needs.h"
#include "systems/front/system/front_table.h"
#include "systems/venue/people/catalog/people_areas.h"

enum { BAR_ROWS = 41, BAR_AREAS = 8, BAR_TEXT_BYTES = 112, BAR_NAME_BYTES = 64 };

static const may_need front_needs_bar_expected[BAR_ROWS] = {
    {.action = "pos.list_products", .kind = 1, .rule = 0, .writes = 0},
    {.action = "pos.list_categories", .kind = 1, .rule = 0, .writes = 0},
    {.action = "pos.check_changes", .kind = 1, .rule = 0, .writes = 0},
    {.action = "recipes.get", .kind = 1, .rule = 0, .writes = 0},
    {.action = "recipes.list", .kind = 1, .rule = 0, .writes = 0},
    {.action = "recipes.missing", .kind = 4, .rule = 1, .writes = 0, .term = {{.area = 7, .level = 1}}},
    {.action = "recipes.drain", .kind = 4, .rule = 1, .writes = 0, .term = {{.area = 7, .level = 1}}},
    {.action = "supply.suppliers", .kind = 4, .rule = 1, .writes = 0, .term = {{.area = 7, .level = 1}}},
    {.action = "supply.articles", .kind = 4, .rule = 1, .writes = 0, .term = {{.area = 7, .level = 1}}},
    {.action = "supply.prices", .kind = 4, .rule = 1, .writes = 0, .term = {{.area = 7, .level = 1}}},
    {.action = "supply.restock", .kind = 4, .rule = 1, .writes = 0, .term = {{.area = 7, .level = 1}}},
    {.action = "supply.order", .kind = 4, .rule = 1, .writes = 0, .term = {{.area = 7, .level = 1}}},
    {.action = "supply.invoice_lines", .kind = 4, .rule = 1, .writes = 0, .term = {{.area = 7, .level = 1}, {.area = 6, .level = 1}}},
    {.action = "supply.contribution", .kind = 4, .rule = 1, .writes = 0,
     .term = {{.area = 5, .level = 1}, {.area = 4, .level = 1}, {.area = 7, .level = 1}}},
    {.action = "pos.add_product", .kind = 4, .rule = 1, .writes = 1, .term = {{.area = 7, .level = 2}}},
    {.action = "pos.update_product", .kind = 4, .rule = 1, .writes = 1, .term = {{.area = 7, .level = 2}}},
    {.action = "pos.remove_product", .kind = 4, .rule = 1, .writes = 1, .term = {{.area = 7, .level = 2}}},
    {.action = "pos.restore_product", .kind = 4, .rule = 1, .writes = 1, .term = {{.area = 7, .level = 2}}},
    {.action = "pos.add_category", .kind = 4, .rule = 1, .writes = 1, .term = {{.area = 7, .level = 2}}},
    {.action = "pos.update_category", .kind = 4, .rule = 1, .writes = 1, .term = {{.area = 7, .level = 2}}},
    {.action = "pos.remove_category", .kind = 4, .rule = 1, .writes = 1, .term = {{.area = 7, .level = 2}}},
    {.action = "recipes.set", .kind = 4, .rule = 1, .writes = 1, .term = {{.area = 7, .level = 2}}},
    {.action = "recipes.remove", .kind = 4, .rule = 1, .writes = 1, .term = {{.area = 7, .level = 2}}},
    {.action = "recipes.set_size", .kind = 4, .rule = 1, .writes = 1, .term = {{.area = 7, .level = 2}}},
    {.action = "supply.set_supplier", .kind = 4, .rule = 1, .writes = 1, .term = {{.area = 7, .level = 2}}},
    {.action = "supply.set_article", .kind = 4, .rule = 1, .writes = 1, .term = {{.area = 7, .level = 2}}},
    {.action = "supply.submit_prices", .kind = 4, .rule = 1, .writes = 1, .term = {{.area = 7, .level = 2}}},
    {.action = "supply.set_invoice_lines", .kind = 4, .rule = 1, .writes = 1, .term = {{.area = 7, .level = 2}, {.area = 6, .level = 1}}},
    {.action = "knowhow.status", .kind = 2, .rule = 0, .writes = 0},
    {.action = "knowhow.get", .kind = 2, .rule = 0, .writes = 0},
    {.action = "knowhow.list", .kind = 2, .rule = 0, .writes = 0},
    {.action = "knowhow.search", .kind = 2, .rule = 0, .writes = 0},
    {.action = "knowhow.history", .kind = 2, .rule = 0, .writes = 0},
    {.action = "knowhow.create", .kind = 2, .rule = 0, .writes = 1},
    {.action = "knowhow.update", .kind = 2, .rule = 0, .writes = 1},
    {.action = "knowhow.restore", .kind = 2, .rule = 0, .writes = 1},
    {.action = "knowhow.link", .kind = 2, .rule = 0, .writes = 1},
    {.action = "knowhow.check", .kind = 2, .rule = 0, .writes = 1},
    {.action = "knowhow.archive", .kind = 2, .rule = 0, .writes = 1},
    {.action = "knowhow.require", .kind = 2, .rule = 0, .writes = 1},
    {.action = "knowhow.read", .kind = 2, .rule = 0, .writes = 1},
};

static bool front_needs_bar_in_families(const char *family) {
    return strcmp(family, "pos") == 0 || strcmp(family, "recipes") == 0 ||
           strcmp(family, "supply") == 0 || strcmp(family, "knowhow") == 0;
}

static bool front_needs_bar_format_row(char *text, size_t size, const char *action, const may_need *need) {
    if (need == NULL) {
        int written = snprintf(text, size, "%s missing", action);
        return written > 0 && (size_t)written < size;
    }
    int written = snprintf(text, size, "%s k%u r%u w%u t0=%u:%u t1=%u:%u t2=%u:%u",
                           action,
                           (unsigned int)need->kind,
                           (unsigned int)need->rule,
                           (unsigned int)need->writes,
                           (unsigned int)need->term[0].area,
                           (unsigned int)need->term[0].level,
                           (unsigned int)need->term[1].area,
                           (unsigned int)need->term[1].level,
                           (unsigned int)need->term[2].area,
                           (unsigned int)need->term[2].level);
    return written > 0 && (size_t)written < size;
}

static uint32_t front_needs_bar_table_hits(const char *action) {
    uint32_t hits = 0;
    for (size_t index = 0; index < BAR_ROWS; index++) {
        if (strcmp(front_needs_bar_expected[index].action, action) == 0) hits++;
    }
    return hits;
}

static uint32_t front_needs_bar_family_count(const char *family) {
    uint32_t count = 0;
    for (uint16_t index = 0; index < FRONT_ACTIONS; index++) {
        if (strcmp(front_actions[index].family, family) == 0) count++;
    }
    return count;
}

static const may_needs *front_needs_bar_armed_needs(void) {
    static may_area rows[BAR_AREAS];
    static may_areas areas;
    static may_needs needs;
    for (size_t index = 0; index < BAR_AREAS && index < people_areas.count; index++) {
        rows[index] = people_areas.rows[index];
        rows[index].armed = 1;
    }
    areas = (may_areas){.rows = rows, .count = BAR_AREAS};
    needs = front_needs;
    needs.areas = &areas;
    return &needs;
}

static may_person front_needs_bar_person(uint16_t area, uint8_t level) {
    may_person person = {.person = 4, .flags = MAY_IS_ACTIVE, .count = area == 0 ? 0 : 1};
    if (area != 0) person.rights[0] = (may_right){.area = area, .level = level};
    return person;
}

static bool front_needs_bar_allows(const may_needs *needs, const may_person *person, const char *action, uint8_t door) {
    may_asking asking = {.person = person, .now_s = 1000, .caller = CALL_CALLER_PERSON, .door = door};
    return may_decide(needs, &asking, core_str_from_cstr(action)).allowed;
}

static void front_needs_bar_check_allowed(ctest_t *test, const may_person *person, const char *const *actions, size_t count) {
    const may_needs *needs = front_needs_bar_armed_needs();
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_I64(test, front_needs_bar_allows(needs, person, actions[index], MAY_DOOR_PAGE), true);
        CHECK_EQ_I64(test, front_needs_bar_allows(needs, person, actions[index], MAY_DOOR_CLAUDE), true);
    }
}

static void front_needs_bar_check_refused(ctest_t *test, const may_person *person, const char *const *actions, size_t count) {
    const may_needs *needs = front_needs_bar_armed_needs();
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_I64(test, front_needs_bar_allows(needs, person, actions[index], MAY_DOOR_PAGE), false);
        CHECK_EQ_I64(test, front_needs_bar_allows(needs, person, actions[index], MAY_DOOR_CLAUDE), false);
    }
}

static void t_front_needs_bar_rows_match_table(ctest_t *test) {
    CHECK_EQ_U64(test, MAY_TERMS, 3);
    for (size_t index = 0; index < BAR_ROWS; index++) {
        const may_need *want = &front_needs_bar_expected[index];
        const may_need *got = may_need_of(&front_needs, core_str_from_cstr(want->action));
        char got_text[BAR_TEXT_BYTES];
        char want_text[BAR_TEXT_BYTES];
        CHECK(test, front_needs_bar_format_row(got_text, sizeof got_text, want->action, got));
        CHECK(test, front_needs_bar_format_row(want_text, sizeof want_text, want->action, want));
        CHECK_EQ_STR(test, got_text, want_text);
        if (got == NULL) continue;
        for (size_t slot = 0; slot < MAY_TERMS; slot++) CHECK_EQ_U64(test, got->term[slot].reserved, 0);
    }
}

static void t_front_needs_bar_every_declared_action_listed_once(ctest_t *test) {
    uint32_t seen = 0;
    char name[BAR_NAME_BYTES];
    for (uint16_t index = 0; index < FRONT_ACTIONS; index++) {
        if (!front_needs_bar_in_families(front_actions[index].family)) continue;
        int written = snprintf(name, sizeof name, "%s.%s", front_actions[index].family, front_actions[index].name);
        CHECK(test, written > 0 && (size_t)written < sizeof name);
        CHECK_EQ_U64(test, front_needs_bar_table_hits(name), 1);
        seen++;
    }
    CHECK_EQ_U64(test, seen, 41);
    for (size_t index = 0; index < BAR_ROWS; index++) {
        CHECK_EQ_U64(test, front_needs_bar_table_hits(front_needs_bar_expected[index].action), 1);
    }
}

static void t_front_needs_bar_family_counts(ctest_t *test) {
    CHECK_EQ_U64(test, front_needs_bar_family_count("pos"), 10);
    CHECK_EQ_U64(test, front_needs_bar_family_count("recipes"), 7);
    CHECK_EQ_U64(test, front_needs_bar_family_count("supply"), 11);
    CHECK_EQ_U64(test, front_needs_bar_family_count("knowhow"), 13);
}

static void t_front_needs_bar_stock_see_access(ctest_t *test) {
    static const char *const allowed[] = {"pos.list_products", "pos.list_categories", "pos.check_changes", "recipes.get", "recipes.list",
                                          "recipes.missing", "recipes.drain", "supply.suppliers", "supply.articles", "supply.prices",
                                          "supply.restock", "supply.order"};
    static const char *const refused[] = {"supply.contribution", "supply.invoice_lines", "pos.add_product", "pos.update_product",
                                          "pos.remove_product", "pos.restore_product", "pos.add_category", "pos.update_category",
                                          "pos.remove_category", "recipes.set", "recipes.remove", "recipes.set_size",
                                          "supply.set_supplier", "supply.set_article", "supply.submit_prices", "supply.set_invoice_lines"};
    may_person person = front_needs_bar_person(PEOPLE_AREA_STOCK, MAY_SEE);
    front_needs_bar_check_allowed(test, &person, allowed, sizeof allowed / sizeof allowed[0]);
    front_needs_bar_check_refused(test, &person, refused, sizeof refused / sizeof refused[0]);
}

static void t_front_needs_bar_stock_change_access(ctest_t *test) {
    static const char *const allowed[] = {"pos.add_product", "pos.update_product", "pos.remove_product", "pos.restore_product",
                                          "pos.add_category", "pos.update_category", "pos.remove_category", "recipes.set",
                                          "recipes.remove", "recipes.set_size", "supply.set_supplier", "supply.set_article",
                                          "supply.submit_prices"};
    static const char *const refused[] = {"supply.set_invoice_lines", "supply.invoice_lines", "supply.contribution"};
    may_person person = front_needs_bar_person(PEOPLE_AREA_STOCK, MAY_CHANGE);
    front_needs_bar_check_allowed(test, &person, allowed, sizeof allowed / sizeof allowed[0]);
    front_needs_bar_check_refused(test, &person, refused, sizeof refused / sizeof refused[0]);
}

static void t_front_needs_bar_no_area_only_basic(ctest_t *test) {
    static const char *const allowed[] = {"pos.list_products", "pos.list_categories", "pos.check_changes", "recipes.get", "recipes.list"};
    static const char *const refused[] = {"recipes.missing", "recipes.drain", "supply.suppliers", "supply.articles", "supply.prices",
                                          "supply.restock", "supply.order", "supply.invoice_lines", "supply.contribution",
                                          "pos.add_product", "pos.update_product", "pos.remove_product", "pos.restore_product",
                                          "pos.add_category", "pos.update_category", "pos.remove_category", "recipes.set",
                                          "recipes.remove", "recipes.set_size", "supply.set_supplier", "supply.set_article",
                                          "supply.submit_prices", "supply.set_invoice_lines"};
    may_person person = front_needs_bar_person(0, 0);
    front_needs_bar_check_allowed(test, &person, allowed, sizeof allowed / sizeof allowed[0]);
    front_needs_bar_check_refused(test, &person, refused, sizeof refused / sizeof refused[0]);
}

static void t_front_needs_bar_own_defers_knowhow(ctest_t *test) {
    static const char *const knowhow[] = {"knowhow.status", "knowhow.get", "knowhow.list", "knowhow.search", "knowhow.history",
                                          "knowhow.create", "knowhow.update", "knowhow.restore", "knowhow.link", "knowhow.check",
                                          "knowhow.archive", "knowhow.require", "knowhow.read"};
    size_t count = sizeof knowhow / sizeof knowhow[0];
    may_person person = front_needs_bar_person(0, 0);
    front_needs_bar_check_allowed(test, &person, knowhow, count);
    person = front_needs_bar_person(PEOPLE_AREA_STOCK, MAY_SEE);
    front_needs_bar_check_allowed(test, &person, knowhow, count);
    person = front_needs_bar_person(PEOPLE_AREA_STOCK, MAY_CHANGE);
    front_needs_bar_check_allowed(test, &person, knowhow, count);
}

CTEST_SUITE("front_needs_bar",
            {"rows_match_table", t_front_needs_bar_rows_match_table},
            {"every_declared_action_listed_once", t_front_needs_bar_every_declared_action_listed_once},
            {"family_counts", t_front_needs_bar_family_counts},
            {"stock_see_access", t_front_needs_bar_stock_see_access},
            {"stock_change_access", t_front_needs_bar_stock_change_access},
            {"no_area_only_basic", t_front_needs_bar_no_area_only_basic},
            {"own_defers_knowhow", t_front_needs_bar_own_defers_knowhow})

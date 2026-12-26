#include "systems/front/system/tests/needs_rules.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

enum { NEEDS_RULES_NAME_BYTES = 64 };

static uint32_t need_rows_of(const may_needs *needs, const char *action) {
    uint32_t found = 0;
    for (size_t part = 0; part < needs->part_count; part++) {
        for (size_t row = 0; row < needs->part_counts[part]; row++) {
            if (strcmp(needs->parts[part][row].action, action) == 0) found++;
        }
    }
    return found;
}

static uint32_t why_rows_of(const front_whys *whys, const char *action) {
    uint32_t found = 0;
    for (size_t part = 0; part < whys->part_count; part++) {
        for (size_t row = 0; row < whys->part_counts[part]; row++) {
            if (strcmp(whys->parts[part][row].action, action) == 0) found++;
        }
    }
    return found;
}

const char *needs_rules_why(const front_whys *whys, const char *action) {
    for (size_t part = 0; part < whys->part_count; part++) {
        for (size_t row = 0; row < whys->part_counts[part]; row++) {
            if (strcmp(whys->parts[part][row].action, action) == 0) return whys->parts[part][row].why;
        }
    }
    return NULL;
}

static bool why_is_a_sentence(const char *why) {
    size_t bytes = why == NULL ? 0 : strlen(why);
    return bytes > 1 && bytes <= NEEDS_RULES_WHY_BYTES && why[bytes - 1] == '.';
}

static const char *action_broken(const needs_rules_tables *tables, const char *action) {
    uint32_t needs = need_rows_of(tables->needs, action);
    uint32_t whys = why_rows_of(tables->whys, action);
    if (needs == 0) return "an action has no need";
    if (needs > 1) return "an action has two needs";
    if (whys == 0) return "an action has no reason";
    if (whys > 1) return "an action has two reasons";
    if (!why_is_a_sentence(needs_rules_why(tables->whys, action))) return "a reason is not one short sentence";
    return NULL;
}

static bool action_declared(const needs_rules_tables *tables, const char *action) {
    char name[NEEDS_RULES_NAME_BYTES];
    for (uint16_t index = 0; index < tables->action_count; index++) {
        (void)snprintf(name, sizeof name, "%s.%s", tables->actions[index].family, tables->actions[index].name);
        if (strcmp(name, action) == 0) return true;
    }
    return false;
}

static bool page_read(const needs_rules_tables *tables, const char *action) {
    for (uint16_t index = 0; index < tables->page_read_count; index++) {
        if (strcmp(tables->page_reads[index], action) == 0) return true;
    }
    return false;
}

static const char *page_read_broken(const needs_rules_tables *tables, const char **action) {
    for (uint16_t index = 0; index < tables->page_read_count; index++) {
        *action = tables->page_reads[index];
        if (action_declared(tables, *action)) return "a read of pages only is an action too";
        const char *fault = action_broken(tables, *action);
        if (fault != NULL) return fault;
    }
    return NULL;
}

static const char *undeclared_need(const needs_rules_tables *tables, const char **action) {
    for (size_t part = 0; part < tables->needs->part_count; part++) {
        for (size_t row = 0; row < tables->needs->part_counts[part]; row++) {
            *action = tables->needs->parts[part][row].action;
            if (!action_declared(tables, *action) && !page_read(tables, *action)) return "a need belongs to no action";
        }
    }
    return NULL;
}

static const char *undeclared_why(const needs_rules_tables *tables, const char **action) {
    for (size_t part = 0; part < tables->whys->part_count; part++) {
        for (size_t row = 0; row < tables->whys->part_counts[part]; row++) {
            *action = tables->whys->parts[part][row].action;
            if (!action_declared(tables, *action) && !page_read(tables, *action)) return "a reason belongs to no action";
        }
    }
    return NULL;
}

const char *needs_rules_broken(const needs_rules_tables *tables, const char **action) {
    static char name[NEEDS_RULES_NAME_BYTES];
    for (uint16_t index = 0; index < tables->action_count; index++) {
        (void)snprintf(name, sizeof name, "%s.%s", tables->actions[index].family, tables->actions[index].name);
        const char *fault = action_broken(tables, name);
        *action = name;
        if (fault != NULL) return fault;
    }
    const char *fault = page_read_broken(tables, action);
    if (fault == NULL) fault = undeclared_need(tables, action);
    return fault != NULL ? fault : undeclared_why(tables, action);
}

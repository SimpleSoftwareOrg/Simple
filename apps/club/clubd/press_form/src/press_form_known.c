#include <string.h>

#include "apps/club/app/club_file.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/press_form/src/press_form_internal.h"
#include "apps/club/face/deeds/deeds_all.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/declare/declare.h"
#include "systems/front/system/front_needs.h"

static const char KNOWN_NO_PERSON[] = "Only a person on the list of the club can do this.";
static const char KNOWN_NO_ARGUMENT[] = "Refused: one of these fields needs a right that you do not have. Nothing changed.";

const front_press_name *press_form_named(core_str_t tap) {
    for (uint32_t index = 0; index < FRONT_PRESS_RULES; index++) {
        if (core_str_eq(tap, core_str_from_cstr(front_press_names[index].deed))) return &front_press_names[index];
    }
    return NULL;
}

static const press_rule *known_rule(const front_press_name *name) {
    for (uint32_t index = 0; index < FRONT_PRESS_RULES; index++) {
        const press_rule *rule = &front_press_initial.settings.rows[index];
        if (rule->family == name->family && rule->action == name->action) return rule;
    }
    return NULL;
}

static const char *known_schema_in(const ev_subsystem *subsystem, const press_rule *rule) {
    for (uint16_t index = 0; index < subsystem->instance_count; index++) {
        const ev_instance *instance = &subsystem->instances[index];
        const declare_state *declared = instance->initial;
        if (instance->module != &declare_module || declared == NULL) continue;
        if (declared->progress.own.system != rule->address.system || declared->progress.own.slot != rule->address.slot) continue;
        return rule->tool < declared->table.tool_count ? declared->table.tools[rule->tool].schema : NULL;
    }
    return NULL;
}

static const char *known_schema(const front_press_name *name) {
    const press_rule *rule = known_rule(name);
    const ev_application *listed = club_file_host.application;
    if (rule == NULL || rule->address.system == 0 || rule->address.system > listed->system_count) return NULL;
    const ev_system *system = listed->systems[rule->address.system - 1u];
    for (uint16_t index = 0; index < system->subsystem_count; index++) {
        const char *schema = known_schema_in(&system->subsystems[index], rule);
        if (schema != NULL) return schema;
    }
    return NULL;
}

enum { KNOWN_REASON_BYTES = 200 };

static const char press_fill_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"nights\":{\"type\":\"array\",\"maxItems\":12,\"items\":{\"type\":\"object\",\"properties\":{"
    "\"id\":{\"type\":\"string\"},"
    "\"number_1\":{\"type\":\"number\",\"minimum\":0},\"number_2\":{\"type\":\"number\",\"minimum\":0},"
    "\"number_3\":{\"type\":\"number\",\"minimum\":0},\"number_4\":{\"type\":\"number\",\"minimum\":0},"
    "\"number_5\":{\"type\":\"number\",\"minimum\":0},\"number_6\":{\"type\":\"number\",\"minimum\":0}"
    "},\"required\":[\"id\"]}},"
    "\"lines\":{\"type\":\"array\",\"maxItems\":1,\"items\":{\"type\":\"object\",\"properties\":{"
    "\"id\":{\"type\":\"string\"},"
    "\"vat_1\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":100},"
    "\"vat_2\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":100},"
    "\"vat_3\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":100},"
    "\"vat_4\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":100},"
    "\"vat_5\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":100},"
    "\"vat_6\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":100}"
    "},\"required\":[\"id\"]}},"
    "\"bills\":{\"type\":\"array\",\"maxItems\":48,\"items\":{\"type\":\"object\",\"properties\":{"
    "\"id\":{\"type\":\"string\"},\"amount\":{\"type\":\"number\"},"
    "\"vat\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":100}"
    "},\"required\":[\"id\"]}},"
    "\"reason\":{\"type\":\"string\"},"
    "\"confirm\":{\"type\":\"boolean\"},\"seen\":{\"type\":\"integer\"}}}";

static const pressfields_hint press_fill_hints[] = {
    {.argument = "nights", .kind = PRESSFIELDS_ROWS},
    {.argument = "nights", .cell = "day", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "nights", .cell = "name", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "nights", .cell = "came_in_cents", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "nights", .cell = "cost_1_cents", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "nights", .cell = "cost_2_cents", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "nights", .cell = "cost_3_cents", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "nights", .cell = "cost_4_cents", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "nights", .cell = "cost_5_cents", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "nights", .cell = "cost_6_cents", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "nights", .cell = "missing_1", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "nights", .cell = "missing_2", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "nights", .cell = "missing_3", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "nights", .cell = "missing_4", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "nights", .cell = "missing_5", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "nights", .cell = "missing_6", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .kind = PRESSFIELDS_ROWS, .flags = PRESSFIELDS_HINT_KEEP_ROW},
    {.argument = "lines", .cell = "month_day", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "left_out_count", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "more_miss", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "sugs", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "name_1", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "name_2", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "name_3", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "name_4", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "name_5", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "name_6", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "unit_1", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "unit_2", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "unit_3", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "unit_4", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "unit_5", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "unit_6", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "vat_known_1", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "vat_known_2", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "vat_known_3", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "vat_known_4", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "vat_known_5", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "lines", .cell = "vat_known_6", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "bills", .kind = PRESSFIELDS_ROWS},
    {.argument = "bills", .cell = "amount", .kind = PRESSFIELDS_MONEY},
    {.argument = "bills", .cell = "name", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "bills", .cell = "known", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "bills", .cell = "cost_cents", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "bills", .cell = "missing", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "bills", .cell = "estimated", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "bills", .cell = "vat_known", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    {.argument = "reason", .byte_limit = KNOWN_REASON_BYTES},
    {.argument = "confirm", .filled = PRESSFIELDS_SERVER},
    {.argument = "seen", .filled = PRESSFIELDS_SERVER}};

bool press_form_describe(const front_press_name *name, pressfields *fields, core_arena_t *arena) {
    bool is_fill = name->family == FRONT_PRESS_MONEY && name->action == FRONT_PRESS_MONEY_FILL_COSTS;
    const pressfields_action action = {
        .schema = is_fill ? press_fill_schema : known_schema(name),
        .hints = is_fill ? press_fill_hints : name->hints,
        .hint_count = is_fill ? (uint32_t)(sizeof press_fill_hints / sizeof press_fill_hints[0]) : name->hint_count};
    return pressfields_describe(fields, &action, arena);
}

const face_deed *press_form_deed(const front_press_name *name) {
    return face_deed_named(&club_deeds, name->deed);
}

static bool known_argument_refused(const press_form_looking *looking, const may_asking *asking, core_str_t action) {
    for (size_t index = 0; index < front_needs.argument_count; index++) {
        const may_argument_row *row = &front_needs.arguments[index];
        core_str_t argument = core_str_from_cstr(row->argument);
        if (!core_str_eq(core_str_from_cstr(row->action), action) || json_obj_get(looking->args, argument) == NULL) continue;
        if (!may_argument(&front_needs, asking, action, argument)) return true;
    }
    return false;
}

const char *press_form_right(const press_form_looking *looking, const front_press_name *name) {
    may_person rights;
    core_str_t action = core_str_from_cstr(name->deed);
    if (looking->ports == NULL || !clubd_page_rights(looking->ports, looking->person, &rights)) return KNOWN_NO_PERSON;
    const may_asking asking = {.person = &rights, .now_s = looking->now_utc, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    may_verdict verdict = may_decide(&front_needs, &asking, action);
    if (!verdict.allowed) return verdict.text;
    return known_argument_refused(looking, &asking, action) ? KNOWN_NO_ARGUMENT : NULL;
}

bool press_form_look(const press_form_looking *looking, const front_press_name *name) {
    if (name->family == FRONT_PRESS_SALES) return press_form_free_look(looking);
    if (name->family == FRONT_PRESS_SCREENS) return name->action == FRONT_PRESS_SCREENS_DROP ? press_form_drop_look(looking) : press_form_keep_look(looking);
    if (name->family != FRONT_PRESS_MONEY) return true;
    if (name->action == FRONT_PRESS_MONEY_ANSWER_COST_GAP) return press_form_answer_gap_look(looking);
    if (name->action == FRONT_PRESS_MONEY_FILL_COSTS) return press_form_fill_costs_look(looking);
    return name->action == FRONT_PRESS_MONEY_SET_COST ? press_form_cost_look(looking) : press_form_income_look(looking);
}

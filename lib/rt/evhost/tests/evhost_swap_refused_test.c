#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/src/evhost_internal.h"
#include "lib/rt/evhost/tests/swap_kit.h"

enum { NARROW_FIELDS = 8, OTHER_START = 100, WIDE_GROUP_BYTES = 81920 };

typedef struct tailed {
    ev_field head[2];
    ev_field tail;
} tailed;

typedef void (*change_fn)(swap_box *box);

typedef struct refused_row {
    change_fn change;
    evhost_rc wanted;
} refused_row;

static ev_system other_back;
static ev_entry other_entry;
static ev_field narrow_fields[NARROW_FIELDS];
static evhost_rc said_inside;

static void other_mark(swap_box *box) { box->selectors[0].mark = 1; }
static void other_selector_name(swap_box *box) { box->selectors[0].name = "desk.count"; }
static void one_fold_less(swap_box *box) { box->selectors[0].fold_count--; }
static void other_module_name(swap_box *box) { box->module.name = "desk.keeper"; }
static void old_memory(swap_box *box) { box->instance.state = &swap_boxes[0].state; }
static void route_less(swap_box *box) { box->application.route_count = 1; }
static void route_with_backfill(swap_box *box) { box->routes[1].backfill = true; }
static void smaller_inbox(swap_box *box) { box->system.inbox_inputs--; }
static void outlet_less(swap_box *box) { box->system.outlet_count = 1; }
static void other_name(swap_box *box) { box->system.name = "lobby"; }
static void nothing_new(swap_box *box) { box->systems[FRONT] = &swap_boxes[0].system; }
static void other_code_beside(swap_box *box) { box->codes[BACK].digest[1] = 1; }
static void broken_form(swap_box *box) { box->codes[FRONT].form = 0; }
static void unread_rule(swap_box *box) { box->read.selector = "desk.nothing"; }

static void other_start(swap_box *box) { box->initial.tally.asks = OTHER_START; }
static void other_fold_kind(swap_box *box) { box->folds[2].kind = DESK_REPLY; box->folds[2].entry = &box->entries[1]; }
static void other_outlet(swap_box *box) { box->outlets[1] = (ev_kind_ref){.kind = DESK_ORDER, .entry = box->listed[3]}; }
static void huge_step(swap_box *box) { box->system.step_bytes = HUGE_STEP_BYTES; }
static void same_digest(swap_box *box) { box->codes[FRONT] = swap_boxes[0].codes[FRONT]; }
static void same_digest_other_form(swap_box *box) {
    same_digest(box);
    box->codes[FRONT].form = EV_VERSION_PROGRAM;
}
static void other_border(swap_box *box) { box->entries[4].border = box->entries[4].border == EV_INTERNAL ? EV_EXTERNAL : EV_INTERNAL; }
static void other_use(swap_box *box) { box->entries[4].use = box->entries[4].use == EV_RECORDED_ONLY ? EV_CONSUMED : EV_RECORDED_ONLY; }

static void narrower_range(swap_box *box) {
    ev_entry *ask = &box->entries[0];
    for (uint16_t index = 0; index < ask->field_count && index < NARROW_FIELDS; index++) {
        narrow_fields[index] = ask->fields[index];
        if (narrow_fields[index].bounded) narrow_fields[index].high--;
    }
    ask->fields = narrow_fields;
}

static void both_new(swap_box *box) {
    other_back = *box->systems[BACK];
    box->systems[BACK] = &other_back;
}

static void other_entry_name(swap_box *box) {
    other_entry = box->entries[4];
    other_entry.name = "desk.memory";
    box->listed[4] = &other_entry;
}

static void entry_less(swap_box *box) { box->catalog.entry_count--; }

static const refused_row rows[] = {
    {other_mark, EVHOST_STATES},      {other_selector_name, EVHOST_STATES}, {one_fold_less, EVHOST_STATES},
    {other_module_name, EVHOST_STATES}, {old_memory, EVHOST_STATES},        {route_with_backfill, EVHOST_LINKS},
    {smaller_inbox, EVHOST_LINKS},    {outlet_less, EVHOST_LINKS},          {other_name, EVHOST_SYSTEMS},
    {nothing_new, EVHOST_SYSTEMS},    {both_new, EVHOST_SYSTEMS},           {other_code_beside, EVHOST_ARG},
    {broken_form, EVHOST_ARG},        {other_entry_name, EVHOST_CATALOG},   {entry_less, EVHOST_CATALOG},
    {route_less, EVHOST_LINKS},       {unread_rule, EVHOST_WIRING},         {other_start, EVHOST_STATES},
    {other_fold_kind, EVHOST_STATES}, {other_outlet, EVHOST_LINKS},         {huge_step, EVHOST_ARG},
    {same_digest, EVHOST_ARG},        {other_border, EVHOST_CATALOG},       {other_use, EVHOST_CATALOG},
    {narrower_range, EVHOST_CATALOG}, {same_digest_other_form, EVHOST_ARG},
};

static void begin(ctest_t *test) {
    static evhost_config config;
    evhost_kit_reset();
    swap_kit_make(0);
    swap_kit_make(1);
    config = swap_kit_config(0);
    config.reserve_bytes = swap_kit_reserve(&pair_huge_application);
    CHECK_EQ_I64(test, evhost_kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_kit_ask(3, ACT_ORDER), EVHOST_OK);
}

static void goes_on(ctest_t *test) {
    uint32_t count;
    CHECK(test, kit_host.config.application == &swap_boxes[0].application);
    CHECK_EQ_I64(test, evhost_kit_ask(4, ACT_REPLY), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK(test, kit_states_match());
    count = kit_walk();
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, DESK_REPLY), 2);
    CHECK_EQ_U64(test, kit_count_kind(count, FRONT, EV_KIND_VERSION), 1);
}

static void t_each_misfit_is_refused_and_the_old_version_goes_on(ctest_t *test) {
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        begin(test);
        rows[index].change(&swap_boxes[1]);
        CHECK_EQ_I64(test, swap_kit_to(1), rows[index].wanted);
        goes_on(test);
    }
}

static void t_the_report_names_the_selector_that_does_not_fit(ctest_t *test) {
    evhost_swapped said;
    evhost_swap_args args;
    begin(test);
    other_mark(&swap_boxes[1]);
    args = swap_kit_args(1);
    CHECK_EQ_I64(test, evhost_swap(&kit_host, &args, &said), EVHOST_STATES);
    CHECK_EQ_U64(test, said.system, FRONT);
    CHECK_EQ_U64(test, said.misfit.instance, 0);
    CHECK_EQ_U64(test, said.misfit.selector, 0);
}

static void t_the_tables_in_use_are_refused(ctest_t *test) {
    evhost_swap_args args;
    begin(test);
    args = swap_kit_args(1);
    args.tables = kit_host.config.tables;
    CHECK_EQ_I64(test, evhost_swap(&kit_host, &args, NULL), EVHOST_ARG);
    args = swap_kit_args(1);
    args.tables.kinds = kit_host.config.tables.kinds + 1;
    CHECK_EQ_I64(test, evhost_swap(&kit_host, &args, NULL), EVHOST_ARG);
    args = swap_kit_args(1);
    args.tables.kind_cap = 1;
    CHECK_EQ_I64(test, evhost_swap(&kit_host, &args, NULL), EVHOST_MEMORY);
    args = swap_kit_args(1);
    args.codes = NULL;
    CHECK_EQ_I64(test, evhost_swap(&kit_host, &args, NULL), EVHOST_ARG);
    CHECK_EQ_I64(test, evhost_swap(&kit_host, NULL, NULL), EVHOST_ARG);
    CHECK_EQ_I64(test, evhost_swap(NULL, &args, NULL), EVHOST_ARG);
    goes_on(test);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, evhost_swap(&kit_host, &args, NULL), EVHOST_NOT_OPEN);
}

static void t_without_room_for_a_record_nothing_is_swapped(ctest_t *test) {
    begin(test);
    kit_tearing.free_claimed = kit_host.step_mark - 1u;
    CHECK_EQ_I64(test, swap_kit_to(1), EVHOST_LOW_SPACE);
    kit_tearing.free_claimed = 0;
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    goes_on(test);
}

static bool swap_inside(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    (void)outlet;
    (void)delivery;
    said_inside = swap_kit_to(1);
    return true;
}

static evhost_rc refused_with(const evplan_tables *tables) {
    evhost_swap_args args = swap_kit_args(1);
    if (tables->kinds != NULL) args.tables.kinds = tables->kinds;
    if (tables->refs != NULL) args.tables.refs = tables->refs;
    if (tables->instances != NULL) args.tables.instances = tables->instances;
    return evhost_swap(&kit_host, &args, NULL);
}

static void t_a_table_that_lies_in_any_table_in_use_is_refused(ctest_t *test) {
    const evplan_tables *used = &kit_host.config.tables;
    begin(test);
    CHECK_EQ_I64(test, refused_with(&(evplan_tables){.refs = used->refs + 1}), EVHOST_ARG);
    CHECK_EQ_I64(test, refused_with(&(evplan_tables){.instances = used->instances + 1}), EVHOST_ARG);
    CHECK_EQ_I64(test, refused_with(&(evplan_tables){.refs = (void *)used->kinds}), EVHOST_ARG);
    CHECK_EQ_I64(test, refused_with(&(evplan_tables){.instances = (void *)used->refs}), EVHOST_ARG);
    CHECK_EQ_I64(test, refused_with(&(evplan_tables){.kinds = (void *)used->instances}), EVHOST_ARG);
    goes_on(test);
}

static evhost_rc swapped_from(uint64_t old_asks, uint64_t new_asks, uint32_t without) {
    static evhost_config config;
    evhost_kit_reset();
    swap_kit_make(0);
    swap_kit_make(1);
    swap_boxes[0].initial.tally.asks = old_asks;
    swap_boxes[1].initial.tally.asks = new_asks;
    swap_boxes[without].instance.initial = NULL;
    config = swap_kit_config(0);
    if (evhost_kit_open(&config, NULL) != EVHOST_OK) return EVHOST_DAMAGED;
    return swap_kit_to(1);
}

static void t_no_first_content_counts_as_zeroes(ctest_t *test) {
    CHECK_EQ_I64(test, swapped_from(0, 0, 0), EVHOST_OK);
    CHECK_EQ_I64(test, swapped_from(0, 0, 1), EVHOST_OK);
    CHECK_EQ_I64(test, swapped_from(0, OTHER_START, 0), EVHOST_STATES);
    CHECK_EQ_I64(test, swapped_from(OTHER_START, 0, 1), EVHOST_STATES);
}

static void give_tail(swap_box *box, tailed *room, int64_t high) {
    room->head[0] = (ev_field){.name = "count", .scalar = EV_U32, .role = EV_TAIL_COUNT, .count = 1};
    room->head[1] = (ev_field){.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = 4, .count = 1};
    room->tail = (ev_field){.name = "row", .scalar = EV_U64, .count = 1, .bounded = true, .high = high};
    box->entries[4] = (ev_entry){.name = "desk.rows", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = 8, .fields = room->head, .field_count = 2,
                                 .tail = EV_TAIL_RECORDS, .tail_max_bytes = 16, .tail_record_bytes = 8, .tail_fields = &room->tail, .tail_field_count = 1};
}

static void t_another_range_in_a_tail_record_is_another_catalog(ctest_t *test) {
    static tailed rooms[SWAP_BOXES];
    swap_kit_make(0);
    swap_kit_make(1);
    give_tail(&swap_boxes[0], &rooms[0], OTHER_START);
    give_tail(&swap_boxes[1], &rooms[1], OTHER_START);
    CHECK(test, evhost_same_catalogs(&swap_boxes[0].system, &swap_boxes[1].system));
    rooms[1].tail.high++;
    CHECK(test, !evhost_same_catalogs(&swap_boxes[0].system, &swap_boxes[1].system));
}

static void t_a_swap_inside_a_delivery_is_refused(ctest_t *test) {
    static evhost_config config;
    evhost_kit_reset();
    swap_kit_make(0);
    swap_kit_make(1);
    config = swap_kit_config(0);
    config.outlet.deliver = swap_inside;
    said_inside = EVHOST_OK;
    CHECK_EQ_I64(test, evhost_kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_kit_ask(3, ACT_REPLY), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, said_inside, EVHOST_ARG);
    CHECK(test, kit_host.config.application == &swap_boxes[0].application);
    CHECK_EQ_I64(test, swap_kit_to(1), EVHOST_OK);
}

static void t_a_step_larger_than_a_group_of_the_file_is_refused(ctest_t *test) {
    static evhost_config config;
    begin(test);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    evhost_close(&kit_host);
    config = swap_kit_config(0);
    config.group_bytes = WIDE_GROUP_BYTES;
    config.reserve_bytes = swap_kit_reserve(&pair_huge_application);
    CHECK_EQ_I64(test, evhost_kit_open(&config, NULL), EVHOST_OK);
    huge_step(&swap_boxes[1]);
    CHECK_EQ_I64(test, swap_kit_to(1), EVHOST_GROUP);
    goes_on(test);
}

CTEST_SUITE("evhost_swap_refused",
            {"a_step_larger_than_a_group_of_the_file_is_refused", t_a_step_larger_than_a_group_of_the_file_is_refused},
            {"a_table_that_lies_in_any_table_in_use_is_refused", t_a_table_that_lies_in_any_table_in_use_is_refused},
            {"no_first_content_counts_as_zeroes", t_no_first_content_counts_as_zeroes},
            {"another_range_in_a_tail_record_is_another_catalog", t_another_range_in_a_tail_record_is_another_catalog},
            {"a_swap_inside_a_delivery_is_refused", t_a_swap_inside_a_delivery_is_refused},
            {"each_misfit_is_refused_and_the_old_version_goes_on", t_each_misfit_is_refused_and_the_old_version_goes_on},
            {"the_report_names_the_selector_that_does_not_fit", t_the_report_names_the_selector_that_does_not_fit},
            {"the_tables_in_use_are_refused", t_the_tables_in_use_are_refused},
            {"without_room_for_a_record_nothing_is_swapped", t_without_room_for_a_record_nothing_is_swapped})

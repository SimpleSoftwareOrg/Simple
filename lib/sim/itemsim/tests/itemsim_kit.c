#include "lib/sim/itemsim/tests/itemsim_kit.h"

#include <string.h>

itemsim_runner itemsim_kit_runner;

void itemsim_kit_reset(void) {
    itemsim_state_init(&itemsim_kit_runner.state);
    itemsim_kit_runner.log_count = 0;
    itemsim_kit_runner.specs = 0;
    itemsim_kit_runner.spec_count = 0;
    itemsim_kit_runner.fold = 0;
    memset(itemsim_kit_runner.tables, 0, sizeof itemsim_kit_runner.tables);
}

itemsim_error itemsim_kit_apply(const itemsim_fact *fact) {
    return itemsim_fold(&itemsim_kit_runner.state, fact, &itemsim_kit_runner);
}

itemsim_error itemsim_kit_do(itemsim_fact_kind kind, uint32_t minute) {
    itemsim_fact fact = {.kind = kind, .minute = minute, .item = 1};
    return itemsim_kit_apply(&fact);
}

itemsim_error itemsim_kit_move(uint32_t minute, stagetable_step stage) {
    itemsim_fact fact = {.kind = ITEMSIM_FACT_ITEM_MOVED, .minute = minute, .item = 1, .stage = stage};
    return itemsim_kit_apply(&fact);
}

itemsim_error itemsim_kit_step(uint32_t minute, uint64_t step, stagetable_step stage) {
    itemsim_fact fact = {.kind = ITEMSIM_FACT_ITEM_STEP_WANTED, .minute = minute, .item = 1,
                         .step = step, .role = 3, .place = 1, .stage = stage};
    return itemsim_kit_apply(&fact);
}

itemsim_error itemsim_kit_ask(uint32_t minute, uint64_t ask, askbook_kind kind) {
    itemsim_fact fact = {.kind = ITEMSIM_FACT_ASK_OPENED, .minute = minute, .item = 1, .ask = ask, .ask_kind = kind,
                         .flag_first = kind == ASKBOOK_CONFIRM_EXAMPLES || kind == ASKBOOK_LOOK_AT_MOCKUPS || kind == ASKBOOK_CHOOSE,
                         .person = kind == ASKBOOK_START_THIS ? ITEMSIM_PERSON_OWNER : ITEMSIM_PERSON_ASKER, .paper = ask};
    return itemsim_kit_apply(&fact);
}

itemsim_error itemsim_kit_answer(uint32_t minute, uint64_t ask, askbook_answer answer) {
    itemsim_fact fact = {.kind = ITEMSIM_FACT_ASK_ANSWERED, .minute = minute, .item = 1, .ask = ask,
                         .ask_answer = answer, .person = ITEMSIM_PERSON_ASKER};
    return itemsim_kit_apply(&fact);
}

itemsim_error itemsim_kit_to_others(uint32_t minute) {
    itemsim_fact fact = {.kind = ITEMSIM_FACT_RELEASE_ENDED, .minute = minute, .item = 1, .flag_third = true};
    return itemsim_kit_apply(&fact);
}

itemsim_error itemsim_kit_critics(uint64_t item, uint64_t step) {
    itemsim_fact start = {.kind = ITEMSIM_FACT_ITEM_STEP_WANTED, .item = item, .step = step, .role = 2, .place = 1, .stage = STAGETABLE_CRITICS};
    itemsim_fact end = {.kind = ITEMSIM_FACT_ITEM_STEP_ENDED, .item = item, .step = step, .step_costs = ITEMBOOK_COSTS_NO_TRY};
    itemsim_error err = itemsim_kit_apply(&start);
    return err != ITEMSIM_OK ? err : itemsim_kit_apply(&end);
}

itemsim_error itemsim_kit_open_item(uint64_t item, uint64_t cause, stagetable_kind table_kind, bool has_screen) {
    itemsim_fact fact = {
        .kind = ITEMSIM_FACT_ITEM_OPENED,
        .item = item,
        .cause = cause,
        .item_kind = ITEMBOOK_WISH,
        .origin = ITEMBOOK_OWNER,
        .sight = ITEMBOOK_PUBLIC,
        .table_kind = table_kind,
        .flag_first = has_screen,
    };
    return itemsim_kit_apply(&fact);
}

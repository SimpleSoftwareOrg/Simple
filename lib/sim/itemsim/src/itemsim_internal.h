#ifndef LIB_SIM_ITEMSIM_SRC_ITEMSIM_INTERNAL_H
#define LIB_SIM_ITEMSIM_SRC_ITEMSIM_INTERNAL_H

#include "lib/sim/itemsim/itemsim.h"

static inline uint32_t itemsim_rule_bit(uint32_t rule) {
    return (rule >= 1 && rule <= ITEMSIM_RULES) ? (1u << (rule - 1u)) : 0u;
}

static inline itembook_key itemsim_key(uint64_t seq) {
    return (itembook_key){.seq = seq, .cluster = 1, .epoch = 1};
}

itembook itemsim_book_of(itemsim_state *state);
const itemsim_item_meta *itemsim_meta_find(const itemsim_state *state, uint64_t item);
itemsim_item_meta *itemsim_meta_find_mut(itemsim_state *state, uint64_t item);
itemsim_item_meta *itemsim_meta_get(itemsim_state *state, uint64_t item);
core_str_t itemsim_folder_path(uint32_t slot);
bool itemsim_has_person_approval(const itemsim_state *state, uint64_t item);
bool itemsim_may_reach_others(const itemsim_state *state, const itemsim_item_meta *meta);
bool itemsim_has_open_ask(const itemsim_state *state, const itemsim_item_meta *meta);
bool itemsim_waits_for_yes(const itemsim_state *state, const itemsim_item_meta *meta);
bool itemsim_is_building(stagetable_step stage);
bool itemsim_is_shown(const itemsim_item_meta *meta);
void itemsim_not_live(itemsim_item_meta *meta);
void itemsim_forget_approval(itemsim_item_meta *meta);
itemsim_error itemsim_check_item_screen(const itemsim_item_meta *meta, uint32_t now_minute);
itemsim_error itemsim_check_examples(const itemsim_item_meta *meta);

const itemsim_case *itemsim_cases_first(size_t *count);
const itemsim_case *itemsim_cases_second(size_t *count);
itemsim_error itemsim_fold_ask_group(itemsim_state *state, const itemsim_fact *fact, itemsim_runner *scratch);
itemsim_error itemsim_fold_step_wanted(itemsim_state *state, const itemsim_fact *fact);
itemsim_error itemsim_fold_step_ended(itemsim_state *state, const itemsim_fact *fact);
void itemsim_fold_ranked(itemsim_state *state, itemsim_item_meta *meta, const itemsim_fact *fact);
void itemsim_forget_steps(itemsim_state *state, uint64_t item);
itemsim_error itemsim_fold_paper_or_release(itemsim_state *state, const itemsim_fact *fact, itemsim_runner *scratch);

#endif

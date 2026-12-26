#ifndef SYSTEMS_DESK_WORK_RUN_RULES_RUN_RULES_H
#define SYSTEMS_DESK_WORK_RUN_RULES_RUN_RULES_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/desk/work/catalog/work_catalog.h"

enum {
    RUN_RULES_MOD_SHIFT = 1,
    RUN_RULES_KEY_SPACE = 48, RUN_RULES_KEY_ENTER = 49, RUN_RULES_KEY_TAB = 50,
    RUN_RULES_KEY_BACKSPACE = 51, RUN_RULES_KEY_ESCAPE = 52,
    RUN_RULES_KEY_ARROW_UP = 54, RUN_RULES_KEY_ARROW_DOWN = 55
};

bool run_step_kind_ok(uint8_t kind);
bool run_playbook_header_ok(const work_playbook_loaded *header, uint32_t tail_bytes);
bool run_steps_array_ok(const work_step *steps, uint16_t count);
bool run_tail_steps_ok(const unsigned char *tail, uint32_t tail_bytes, uint16_t count);
bool run_page_header_ok(const work_page_plan_loaded *plan, uint32_t tail_bytes);
bool run_page_plan_ok(const work_page_plan_loaded *plan, ev_bytes tail);
bool run_step_is_gate(const work_step *steps, uint16_t step_count, uint16_t gate_step, uint16_t step_index);
uint32_t run_effective_step_cap(uint32_t step_cap);
uint32_t run_add_ticks_sat(uint32_t base, uint32_t delta);
uint8_t run_step_question(const work_step *step);
uint32_t run_clock_delta(uint8_t fresh, uint32_t missed);
uint8_t run_stop_for_qid(uint8_t qid);
bool run_answer_is_unavailable(uint8_t answer_code);
bool run_answer_is_negative(uint8_t answer_code);
bool run_mods_entries_ok(const work_step *steps, const unsigned char *mods, uint16_t count);
bool run_key_chord_allowed(uint16_t key_code, uint8_t modifiers);
bool run_ref_allowed(uint8_t step_kind, const char *text_ref);
uint16_t run_cstr_len(const char *text, uint16_t limit);
uint16_t run_u16_of(uint32_t value);
uint8_t run_field_code_for_ref(const char *text_ref);
uint8_t run_media_slot_idx(const char *text_ref);
void run_write_media_path(unsigned char *tail, const char *dir, uint32_t dir_len, uint8_t slot_idx);
bool run_media_dir_valid(const unsigned char *bytes, uint16_t len);
void run_record_step_code(uint16_t *indices, uint8_t *codes, uint16_t *count, uint16_t step_index);
bool run_job_is_bound(uint8_t bound_valid, const uint8_t *bound_job_id, const uint8_t *job_id);
const work_content_field *run_find_bound_field(const work_content_field *fields, uint16_t field_count,
                                               uint8_t field_code);
uint32_t run_pack_playbook(const work_playbook_loaded *header, const work_step *steps,
                           unsigned char *buffer, uint32_t buffer_bytes);
uint32_t run_pack_playbook_mods(const work_playbook_mods_set *header, const uint8_t *mods,
                                unsigned char *buffer, uint32_t buffer_bytes);

#endif

#ifndef TOOLS_E2E_DESK_SRC_SCENE_INTERNAL_H
#define TOOLS_E2E_DESK_SRC_SCENE_INTERNAL_H

#include "tools/e2e/desk/desk_scene.h"

uint8_t desk_scene_u8_of(uint32_t value);
uint16_t desk_scene_u16_of(uint32_t value);
uint32_t desk_scene_u32_of(size_t value);
unsigned char desk_scene_byte_of(const char *text, size_t index);
char desk_scene_char_of(unsigned char value);
bool desk_scene_has_raw(const void *hay, size_t hay_len, const void *needle, size_t needle_len);
bool desk_scene_has_text(const void *hay, size_t hay_len, const char *needle);
void desk_scene_hex_lower(const uint8_t *bytes, size_t count, char *out);
void desk_scene_set_stat(desk_scene *scene, const char *path, desk_ctl_stat_rc result);
bool desk_scene_put_file(simfs_t *sim, const char *name, core_str_t bytes, uint16_t mode);
bool desk_scene_parse_u64_span(core_str_t text, uint64_t *out_value);
bool desk_scene_extract_json_u64(core_str_t body, const char *key, uint64_t *out_value);
bool desk_scene_extract_json_bool(core_str_t body, const char *key, bool *out_value);
const void *desk_scene_selector(const desk_scene *scene, uint16_t selector, uint32_t *out_bytes);
bool desk_scene_now_us(const desk_scene *scene, int64_t *out_us);
uint8_t desk_scene_screen_from_name(core_str_t name);
bool desk_scene_local_case(uint32_t case_id);
bool desk_scene_init_local_screens(desk_scene *scene, uint32_t case_id);
bool desk_scene_place_local_crop(desk_scene *scene, uint32_t case_id);
bool desk_scene_run_refusal(desk_scene *scene, uint32_t seed);
bool desk_scene_init_screens(desk_scene *scene, uint32_t case_id);
bool desk_scene_prepare_files(desk_scene *scene, uint32_t seed, uint32_t case_id);
bool desk_scene_open_scene(desk_scene *scene, uint32_t seed, uint32_t case_id);
bool desk_scene_start_app(desk_scene *scene);
bool desk_scene_stop_app(desk_scene *scene);
bool desk_scene_restart_app(desk_scene *scene);
bool desk_scene_settle_initial(desk_scene *scene);
bool desk_scene_turn(desk_scene *scene, uint32_t step_ms);
bool desk_scene_answer_pending(desk_scene *scene);
bool desk_scene_report_acked(const desk_scene *scene);
bool desk_scene_submit_click_sent(const desk_scene *scene);
bool desk_scene_advance_ready(desk_scene *scene);
void desk_scene_note_report(desk_scene *scene, core_str_t body);
uint32_t desk_scene_request_id(core_str_t body);
bool desk_scene_build_club_reply(uint32_t request_id, core_str_t inner, bool is_error, core_buf_t *out);
uint32_t desk_scene_detect_action(core_str_t body);
uint8_t desk_scene_screen_of_hash(const desk_scene *scene, const uint8_t hash[WORK_HASH_BYTES]);
bool desk_scene_build_claim_inner(const desk_scene *scene, core_buf_t *out);
bool desk_scene_build_blob_inner(const desk_scene *scene, core_buf_t *out);
bool desk_scene_run_console_yes(desk_scene *scene, uint32_t seed);
bool desk_scene_run_console_no(desk_scene *scene, uint32_t seed);
extern const qmp_port_ops desk_scene_qmp_ops;
https_outcome desk_scene_exchange(void *context, const https_exchange *call, https_reply *reply);

#endif

#ifndef TOOLS_E2E_DESK_SRC_SCENE_INTERNAL_H
#define TOOLS_E2E_DESK_SRC_SCENE_INTERNAL_H

#include "tools/e2e/desk/desk_scene.h"
#include "tools/e2e/desk/kit/desk_scene_kit.h"

void desk_scene_set_stat(desk_scene *scene, const char *path, desk_ctl_stat_rc result);
bool desk_scene_put_file(simfs_t *sim, const char *name, core_str_t bytes, uint16_t mode);
const void *desk_scene_selector(const desk_scene *scene, uint16_t selector, uint32_t *out_bytes);
bool desk_scene_now_us(const desk_scene *scene, int64_t *out_us);
uint8_t desk_scene_screen_from_name(core_str_t name);
bool desk_scene_local_case(uint32_t case_id);
bool desk_scene_control_case(uint32_t case_id);
bool desk_scene_init_local_screens(desk_scene *scene, uint32_t case_id);
bool desk_scene_place_local_crop(desk_scene *scene, uint32_t case_id);
bool desk_scene_run_refusal(desk_scene *scene, uint32_t seed);
bool desk_scene_locate_reply_seen(desk_scene *scene, uint32_t run_id, uint16_t step_index);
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
uint8_t desk_scene_screen_of_hash(const desk_scene *scene, const uint8_t hash[WORK_HASH_BYTES]);
bool desk_scene_run_console_yes(desk_scene *scene, uint32_t seed);
bool desk_scene_run_console_no(desk_scene *scene, uint32_t seed);
extern const qmp_port_ops desk_scene_qmp_ops;

#endif

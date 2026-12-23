#include <string.h>

#include "apps/desk/guest_cfg/guest_cfg.h"
#include "lib/base/core/parse.h"

enum { GUEST_CFG_TAP = GUEST_CFG_FIELD_COUNT, GUEST_CFG_KEY_COUNT };

static const char *const guest_cfg_keys[GUEST_CFG_KEY_COUNT] = {
    [GUEST_LAUNCH_NAME] = "guest_name",
    [GUEST_LAUNCH_KERNEL] = "guest_kernel_path",
    [GUEST_LAUNCH_INITRD] = "guest_initrd_path",
    [GUEST_LAUNCH_IMAGE] = "guest_image_path",
    [GUEST_LAUNCH_PROFILE] = "guest_profile_path",
    [GUEST_LAUNCH_PROFILE_KEY] = "guest_profile_key_path",
    [GUEST_LAUNCH_FILTER_SOCKET] = "guest_filter_socket_path",
    [GUEST_LAUNCH_RUN_FOLDER] = "guest_run_folder_path",
    [GUEST_LAUNCH_SHARED_FOLDER] = "guest_shared_folder_path",
    [GUEST_LAUNCH_READER_SOCKET] = "guest_reader_socket_path",
    [GUEST_LAUNCH_MONITOR_SOCKET] = "guest_monitor_socket_path",
    [GUEST_LAUNCH_CONSOLE_SOCKET] = "guest_console_socket_path",
    [GUEST_CFG_MEMORY] = "guest_memory_mib",
    [GUEST_CFG_CPU] = "guest_cpu_count",
    [GUEST_CFG_TAP] = "guest_tap_name",
};

static const char *const guest_cfg_reasons[GUEST_LAUNCH_STATUS_COUNT] = {
    [GUEST_LAUNCH_OK] = "ok",
    [GUEST_LAUNCH_ARGUMENT] = "argument",
    [GUEST_LAUNCH_PATH_ABSOLUTE] = "path_not_absolute",
    [GUEST_LAUNCH_PATH_LENGTH] = "path_too_long",
    [GUEST_LAUNCH_PATH_CONTROL] = "path_control_byte",
    [GUEST_LAUNCH_PATH_COMMA] = "path_comma",
    [GUEST_LAUNCH_PATH_DOTDOT] = "path_dotdot",
    [GUEST_LAUNCH_MEMORY] = "memory_out_of_range",
    [GUEST_LAUNCH_CPU] = "cpu_out_of_range",
    [GUEST_LAUNCH_GUEST_NAME] = "guest_name_invalid",
    [GUEST_LAUNCH_PATH_PLAIN] = "path_not_plain",
    [GUEST_LAUNCH_ARGUMENT_COUNT] = "argument_count_exceeded",
    [GUEST_LAUNCH_ARGUMENT_BYTES] = "argument_bytes_exceeded",
    [GUEST_LAUNCH_BUFFER_TOO_SMALL] = "buffer_too_small",
    [GUEST_LAUNCH_PATH_SHOWN] = "private_path_in_a_folder_of_the_guest",
    [GUEST_LAUNCH_PATH_TWICE] = "path_used_twice",
};

static uint32_t guest_cfg_find(core_str_t key) {
    uint32_t field = 0u;
    while (field < GUEST_CFG_KEY_COUNT && !core_str_eq(key, core_str_from_cstr(guest_cfg_keys[field]))) {
        field++;
    }
    return field;
}

static const char *guest_cfg_take_number(guest_cfg *cfg, uint32_t field, core_str_t value) {
    uint64_t wide = 0u;
    uint32_t number = 0u;
    uint32_t status;
    if (!core_parse_u64(value, &wide) || wide > UINT32_MAX) return "not_a_number";
    memcpy(&number, &wide, sizeof number);
    status = field == GUEST_CFG_MEMORY ? guest_launch_memory_status(number) : guest_launch_cpu_status(number);
    if (status != GUEST_LAUNCH_OK) return guest_cfg_reasons[status];
    if (field == GUEST_CFG_MEMORY) cfg->memory_mib = number;
    else cfg->cpu_count = number;
    cfg->has[field] = 1u;
    return NULL;
}

static const char *guest_cfg_take_text(guest_cfg *cfg, uint32_t field, core_str_t value) {
    char text[GUEST_LAUNCH_PATH_BYTES_MAX + 1u] = {0};
    uint32_t status;
    if (value.len > GUEST_LAUNCH_PATH_BYTES_MAX) return guest_cfg_reasons[GUEST_LAUNCH_PATH_LENGTH];
    if (value.len > 0u) memcpy(text, value.ptr, value.len);
    if (strlen(text) != value.len) return guest_cfg_reasons[GUEST_LAUNCH_PATH_CONTROL];
    status = guest_launch_text_status(field, text);
    if (status != GUEST_LAUNCH_OK) return guest_cfg_reasons[status];
    memcpy(cfg->texts[field], text, sizeof text);
    cfg->has[field] = 1u;
    return NULL;
}

bool guest_cfg_key_known(core_str_t key) {
    return guest_cfg_find(key) < GUEST_CFG_KEY_COUNT;
}

const char *guest_cfg_take(guest_cfg *cfg, core_str_t key, core_str_t value) {
    uint32_t field = guest_cfg_find(key);
    if (cfg == NULL || field >= GUEST_CFG_KEY_COUNT) return "unknown_setting";
    if (field == GUEST_CFG_TAP) return "replaced_by_guest_filter_socket_path";
    if (cfg->has[field] != 0u) return "duplicate";
    return field >= GUEST_LAUNCH_TEXT_COUNT ? guest_cfg_take_number(cfg, field, value)
                                            : guest_cfg_take_text(cfg, field, value);
}

static bool guest_cfg_missing(uint32_t field, guest_cfg_problem *problem) {
    *problem = (guest_cfg_problem){guest_cfg_keys[field], "missing"};
    return false;
}

bool guest_cfg_resolve(const guest_cfg *cfg, const guest_cfg_defaults *defaults,
                       guest_launch_settings *out, guest_cfg_problem *problem) {
    *out = (guest_launch_settings){.memory_mib = cfg->memory_mib, .cpu_count = cfg->cpu_count};
    out->texts[GUEST_LAUNCH_MONITOR_SOCKET] = defaults->monitor_socket;
    out->texts[GUEST_LAUNCH_SHARED_FOLDER] = defaults->shared_folder;
    for (uint32_t field = 0u; field < GUEST_LAUNCH_TEXT_COUNT; field++) {
        if (cfg->has[field] != 0u) out->texts[field] = cfg->texts[field];
        if (out->texts[field] == NULL && field != GUEST_LAUNCH_INITRD) return guest_cfg_missing(field, problem);
    }
    if (cfg->has[GUEST_CFG_MEMORY] == 0u) return guest_cfg_missing(GUEST_CFG_MEMORY, problem);
    return cfg->has[GUEST_CFG_CPU] != 0u || guest_cfg_missing(GUEST_CFG_CPU, problem);
}

void guest_cfg_explain(const guest_launch_settings *settings, uint32_t status, guest_cfg_problem *problem) {
    *problem = (guest_cfg_problem){
        "guest_args", status < GUEST_LAUNCH_STATUS_COUNT ? guest_cfg_reasons[status] : "invalid"};
    for (uint32_t field = 0u; field < GUEST_LAUNCH_TEXT_COUNT; field++) {
        if (guest_launch_text_status(field, settings->texts[field]) != GUEST_LAUNCH_OK) {
            problem->key = guest_cfg_keys[field];
            return;
        }
    }
}

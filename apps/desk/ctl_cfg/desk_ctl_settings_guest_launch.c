#include <string.h>

#include "apps/desk/ctl_cfg/desk_ctl_cfg_internal.h"

enum {
    DESK_CFG_GUEST_FIELD_NONE = 0,
    DESK_CFG_GUEST_FIELD_IMAGE_PATH,
    DESK_CFG_GUEST_FIELD_MEMORY_MIB,
    DESK_CFG_GUEST_FIELD_CPU_COUNT,
    DESK_CFG_GUEST_FIELD_MONITOR_SOCKET_PATH,
    DESK_CFG_GUEST_FIELD_CONSOLE_SOCKET_PATH,
    DESK_CFG_GUEST_FIELD_TAP_NAME,
    DESK_CFG_GUEST_FIELD_SHARED_FOLDER_PATH,
    DESK_CFG_GUEST_FIELD_GUEST_NAME
};

static const guest_launch_settings desk_cfg_guest_base_settings = {
    .image_path = "/fixture/guest/disk.img",
    .memory_mib = 2048u,
    .cpu_count = 2u,
    .monitor_socket_path = "/fixture/run/monitor.sock",
    .console_socket_path = "/fixture/run/console.sock",
    .shared_folder_path = "/fixture/media",
    .guest_name = "kiosk-guest",
    .tap_name = "tap-guest-1",
};

static const char *const desk_cfg_guest_reasons[14] = {
    "ok",
    "argument",
    "path_not_absolute",
    "path_too_long",
    "path_control_byte",
    "path_comma",
    "path_dotdot",
    "memory_out_of_range",
    "cpu_out_of_range",
    "guest_name_invalid",
    "tap_name_invalid",
    "argument_count_exceeded",
    "argument_bytes_exceeded",
    "buffer_too_small",
};

static uint32_t desk_cfg_guest_check(const guest_launch_settings *settings) {
    char scratch[1];
    uint32_t count = 0u;
    uint32_t status = guest_gate_launch_arguments(settings, scratch, 0u, &count);
    return status == GUEST_LAUNCH_BUFFER_TOO_SMALL ? GUEST_LAUNCH_OK : status;
}

static uint8_t desk_cfg_guest_field(desk_ctl_span key) {
    if (desk_cfg_key_eq(key, "guest_image_path")) return DESK_CFG_GUEST_FIELD_IMAGE_PATH;
    if (desk_cfg_key_eq(key, "guest_memory_mib")) return DESK_CFG_GUEST_FIELD_MEMORY_MIB;
    if (desk_cfg_key_eq(key, "guest_cpu_count")) return DESK_CFG_GUEST_FIELD_CPU_COUNT;
    if (desk_cfg_key_eq(key, "guest_monitor_socket_path")) {
        return DESK_CFG_GUEST_FIELD_MONITOR_SOCKET_PATH;
    }
    if (desk_cfg_key_eq(key, "guest_console_socket_path")) {
        return DESK_CFG_GUEST_FIELD_CONSOLE_SOCKET_PATH;
    }
    if (desk_cfg_key_eq(key, "guest_tap_name")) return DESK_CFG_GUEST_FIELD_TAP_NAME;
    if (desk_cfg_key_eq(key, "guest_shared_folder_path")) {
        return DESK_CFG_GUEST_FIELD_SHARED_FOLDER_PATH;
    }
    if (desk_cfg_key_eq(key, "guest_name")) return DESK_CFG_GUEST_FIELD_GUEST_NAME;
    return DESK_CFG_GUEST_FIELD_NONE;
}

bool desk_cfg_guest_key(desk_ctl_span key) {
    return desk_cfg_guest_field(key) != DESK_CFG_GUEST_FIELD_NONE;
}

const char *desk_ctl_guest_reason(uint32_t status) {
    if (status < 14u) return desk_cfg_guest_reasons[status];
    return "invalid";
}

static uint8_t desk_cfg_guest_has(const desk_ctl_guest_settings *guest, uint8_t field) {
    if (field == DESK_CFG_GUEST_FIELD_IMAGE_PATH) return guest->has_image_path;
    if (field == DESK_CFG_GUEST_FIELD_MEMORY_MIB) return guest->has_memory_mib;
    if (field == DESK_CFG_GUEST_FIELD_CPU_COUNT) return guest->has_cpu_count;
    if (field == DESK_CFG_GUEST_FIELD_MONITOR_SOCKET_PATH) return guest->has_monitor_socket_path;
    if (field == DESK_CFG_GUEST_FIELD_CONSOLE_SOCKET_PATH) return guest->has_console_socket_path;
    if (field == DESK_CFG_GUEST_FIELD_TAP_NAME) return guest->has_tap_name;
    if (field == DESK_CFG_GUEST_FIELD_SHARED_FOLDER_PATH) return guest->has_shared_folder_path;
    return guest->has_guest_name;
}

static void desk_cfg_guest_apply_text(guest_launch_settings *candidate, uint8_t field,
                                      const char *text) {
    if (field == DESK_CFG_GUEST_FIELD_IMAGE_PATH) candidate->image_path = text;
    else if (field == DESK_CFG_GUEST_FIELD_MONITOR_SOCKET_PATH) candidate->monitor_socket_path = text;
    else if (field == DESK_CFG_GUEST_FIELD_CONSOLE_SOCKET_PATH) candidate->console_socket_path = text;
    else if (field == DESK_CFG_GUEST_FIELD_SHARED_FOLDER_PATH) candidate->shared_folder_path = text;
    else if (field == DESK_CFG_GUEST_FIELD_GUEST_NAME) candidate->guest_name = text;
    else candidate->tap_name = text;
}

static uint32_t desk_cfg_guest_text_status(uint8_t field, desk_ctl_span tok) {
    char value[DESK_CTL_LINE_MAX + 1u];
    guest_launch_settings candidate = desk_cfg_guest_base_settings;
    if (tok.len > DESK_CTL_LINE_MAX) return GUEST_LAUNCH_PATH_LENGTH;
    memset(value, 0, sizeof value);
    memcpy(value, tok.ptr, tok.len);
    desk_cfg_guest_apply_text(&candidate, field, value);
    return desk_cfg_guest_check(&candidate);
}

static uint32_t desk_cfg_guest_number_status(uint8_t field, uint32_t value) {
    guest_launch_settings candidate = desk_cfg_guest_base_settings;
    if (field == DESK_CFG_GUEST_FIELD_MEMORY_MIB) candidate.memory_mib = value;
    else candidate.cpu_count = value;
    return desk_cfg_guest_check(&candidate);
}

static void desk_cfg_guest_store_path_first(desk_ctl_guest_settings *guest, uint8_t field,
                                            desk_ctl_span tok) {
    if (field == DESK_CFG_GUEST_FIELD_IMAGE_PATH) {
        memcpy(guest->image_path, tok.ptr, tok.len);
        guest->image_path[tok.len] = '\0';
        guest->image_path_len = desk_ctl_u16_from_u32(desk_ctl_u32_from_size(tok.len));
        guest->has_image_path = 1u;
        return;
    }
    memcpy(guest->monitor_socket_path, tok.ptr, tok.len);
    guest->monitor_socket_path[tok.len] = '\0';
    guest->monitor_socket_path_len = desk_ctl_u16_from_u32(desk_ctl_u32_from_size(tok.len));
    guest->has_monitor_socket_path = 1u;
}

static void desk_cfg_guest_store_path_second(desk_ctl_guest_settings *guest, uint8_t field,
                                             desk_ctl_span tok) {
    if (field == DESK_CFG_GUEST_FIELD_CONSOLE_SOCKET_PATH) {
        memcpy(guest->console_socket_path, tok.ptr, tok.len);
        guest->console_socket_path[tok.len] = '\0';
        guest->console_socket_path_len = desk_ctl_u16_from_u32(desk_ctl_u32_from_size(tok.len));
        guest->has_console_socket_path = 1u;
        return;
    }
    memcpy(guest->shared_folder_path, tok.ptr, tok.len);
    guest->shared_folder_path[tok.len] = '\0';
    guest->shared_folder_path_len = desk_ctl_u16_from_u32(desk_ctl_u32_from_size(tok.len));
    guest->has_shared_folder_path = 1u;
}

static void desk_cfg_guest_store_path(desk_ctl_guest_settings *guest, uint8_t field,
                                      desk_ctl_span tok) {
    if (field == DESK_CFG_GUEST_FIELD_IMAGE_PATH || field == DESK_CFG_GUEST_FIELD_MONITOR_SOCKET_PATH) {
        desk_cfg_guest_store_path_first(guest, field, tok);
        return;
    }
    desk_cfg_guest_store_path_second(guest, field, tok);
}

static void desk_cfg_guest_store_name(desk_ctl_guest_settings *guest, uint8_t field,
                                      desk_ctl_span tok) {
    if (field == DESK_CFG_GUEST_FIELD_GUEST_NAME) {
        memcpy(guest->guest_name, tok.ptr, tok.len);
        guest->guest_name[tok.len] = '\0';
        guest->guest_name_len = desk_ctl_u16_from_u32(desk_ctl_u32_from_size(tok.len));
        guest->has_guest_name = 1u;
        return;
    }
    memcpy(guest->tap_name, tok.ptr, tok.len);
    guest->tap_name[tok.len] = '\0';
    guest->tap_name_len = desk_ctl_u16_from_u32(desk_ctl_u32_from_size(tok.len));
    guest->has_tap_name = 1u;
}

static void desk_cfg_guest_store_text(desk_ctl_guest_settings *guest, uint8_t field,
                                      desk_ctl_span tok) {
    if (field == DESK_CFG_GUEST_FIELD_IMAGE_PATH || field == DESK_CFG_GUEST_FIELD_MONITOR_SOCKET_PATH ||
        field == DESK_CFG_GUEST_FIELD_CONSOLE_SOCKET_PATH ||
        field == DESK_CFG_GUEST_FIELD_SHARED_FOLDER_PATH) {
        desk_cfg_guest_store_path(guest, field, tok);
        return;
    }
    desk_cfg_guest_store_name(guest, field, tok);
}

static void desk_cfg_guest_store_number(desk_ctl_guest_settings *guest, uint8_t field,
                                        uint32_t value) {
    if (field == DESK_CFG_GUEST_FIELD_MEMORY_MIB) {
        guest->memory_mib = value;
        guest->has_memory_mib = 1u;
        return;
    }
    guest->cpu_count = value;
    guest->has_cpu_count = 1u;
}

static bool desk_cfg_guest_on_number(uint8_t field, desk_ctl_span key, desk_ctl_span tok,
                                     desk_cfg_ctx *ctx) {
    uint32_t value = 0u;
    uint32_t status;
    if (!desk_ctl_parse_u32_span(tok, &value)) {
        desk_cfg_set_key_err(ctx->err, ctx->line_num, key, "not_a_number");
        return false;
    }
    status = desk_cfg_guest_number_status(field, value);
    if (status != GUEST_LAUNCH_OK) {
        desk_cfg_set_key_err(ctx->err, ctx->line_num, key, desk_ctl_guest_reason(status));
        return false;
    }
    desk_cfg_guest_store_number(&ctx->out->guest, field, value);
    return true;
}

static bool desk_cfg_guest_on_text(uint8_t field, desk_ctl_span key, desk_ctl_span tok,
                                   desk_cfg_ctx *ctx) {
    uint32_t status = desk_cfg_guest_text_status(field, tok);
    if (status != GUEST_LAUNCH_OK) {
        desk_cfg_set_key_err(ctx->err, ctx->line_num, key, desk_ctl_guest_reason(status));
        return false;
    }
    desk_cfg_guest_store_text(&ctx->out->guest, field, tok);
    return true;
}

bool desk_cfg_on_guest_const(desk_ctl_span key, desk_ctl_span rest, desk_cfg_ctx *ctx) {
    desk_ctl_span tok;
    uint8_t field = desk_cfg_guest_field(key);
    if (field == DESK_CFG_GUEST_FIELD_NONE) return false;
    if (!desk_ctl_take_token(&rest, &tok) || rest.len != 0u) {
        desk_cfg_set_key_err(ctx->err, ctx->line_num, key, "bad_value");
        return false;
    }
    if (desk_cfg_guest_has(&ctx->out->guest, field) != 0u) {
        desk_cfg_set_key_err(ctx->err, ctx->line_num, key, "duplicate");
        return false;
    }
    if (field == DESK_CFG_GUEST_FIELD_MEMORY_MIB || field == DESK_CFG_GUEST_FIELD_CPU_COUNT) {
        return desk_cfg_guest_on_number(field, key, tok, ctx);
    }
    return desk_cfg_guest_on_text(field, key, tok, ctx);
}

static bool desk_cfg_guest_path_bad(const char *path, uint32_t status) {
    guest_launch_settings candidate = desk_cfg_guest_base_settings;
    candidate.image_path = path;
    return desk_cfg_guest_check(&candidate) == status;
}

static const char *desk_cfg_guest_path_key(const guest_launch_settings *settings, uint32_t status) {
    if (desk_cfg_guest_path_bad(settings->image_path, status)) return "guest_image_path";
    if (desk_cfg_guest_path_bad(settings->monitor_socket_path, status)) return "guest_monitor_socket_path";
    if (desk_cfg_guest_path_bad(settings->console_socket_path, status)) return "guest_console_socket_path";
    if (desk_cfg_guest_path_bad(settings->shared_folder_path, status)) return "guest_shared_folder_path";
    return "guest_args";
}

const char *desk_ctl_guest_status_key(const guest_launch_settings *settings, uint32_t status) {
    if (status == GUEST_LAUNCH_MEMORY) return "guest_memory_mib";
    if (status == GUEST_LAUNCH_CPU) return "guest_cpu_count";
    if (status == GUEST_LAUNCH_GUEST_NAME) return "guest_name";
    if (status == GUEST_LAUNCH_TAP_NAME) return "guest_tap_name";
    if (status >= GUEST_LAUNCH_PATH_ABSOLUTE && status <= GUEST_LAUNCH_PATH_DOTDOT) {
        return desk_cfg_guest_path_key(settings, status);
    }
    return "guest_args";
}

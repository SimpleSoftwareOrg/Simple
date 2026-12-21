#include <string.h>

#include "tools/deskimage/src/deskimage_internal.h"

static const char *const deskimage_precond_table[4] = {
    "session_alive", "console_unlocked", "media_staged", "host_allowed"
};

static uint32_t deskimage_precond_bit(core_str_t token) {
    for (uint32_t index = 0; index < 4u; index++) {
        if (core_str_eq(token, core_str_from_cstr(deskimage_precond_table[index]))) {
            return 1u << index;
        }
    }
    return 0u;
}

static bool deskimage_header_tokens_ok(deskimage_parser *parser, core_str_t line) {
    deskimage_playbook_split(parser, line, ' ');
    if (parser->token_overflow || parser->token_count != 5u) {
        return false;
    }
    return core_str_eq(parser->tokens[0], core_str_from_cstr("playbook"));
}

static bool deskimage_parse_header_values(deskimage_parser *parser) {
    uint64_t version = 0;
    uint64_t width = 0;
    uint64_t height = 0;
    if (!deskimage_parse_name_token(parser, parser->tokens[1], "playbook name")) {
        return false;
    }
    if (!deskimage_parse_uint_token(parser, parser->tokens[2], "format_ver", &version) ||
        !deskimage_parse_uint_token(parser, parser->tokens[3], "frame_w", &width) ||
        !deskimage_parse_uint_token(parser, parser->tokens[4], "frame_h", &height)) {
        return false;
    }
    if (version != DESKIMAGE_FORMAT_VERSION || width != DESKIMAGE_FRAME_WIDTH ||
        height != DESKIMAGE_FRAME_HEIGHT) {
        return deskimage_playbook_fail_text(parser, "header must specify version 1 and frame 1280x800");
    }
    return true;
}

bool deskimage_parse_header(deskimage_parser *parser) {
    core_str_t line;
    if (!deskimage_playbook_peek(parser, &line)) {
        return deskimage_playbook_fail_text(parser, "expected playbook header");
    }
    if (!deskimage_header_tokens_ok(parser, line)) {
        return deskimage_playbook_fail_text(parser, "expected playbook header");
    }
    return deskimage_parse_header_values(parser);
}

bool deskimage_parse_host(deskimage_parser *parser, core_str_t line) {
    deskimage_playbook_split(parser, line, ' ');
    if (parser->token_overflow || parser->token_count != 2u ||
        !core_str_eq(parser->tokens[0], core_str_from_cstr("host"))) {
        return deskimage_playbook_fail_text(parser, "invalid host record");
    }
    if (!deskimage_hostname_check(parser->error, parser->tokens[1], parser->path, parser->line)) {
        return false;
    }
    return deskimage_hosts_add_local(parser, parser->tokens[1]);
}

bool deskimage_parse_precond(deskimage_parser *parser, core_str_t line) {
    deskimage_playbook_split(parser, line, ' ');
    if (parser->token_overflow || parser->token_count != 2u ||
        !core_str_eq(parser->tokens[0], core_str_from_cstr("precond"))) {
        return deskimage_playbook_fail_text(parser, "invalid precond record");
    }
    uint32_t bit = deskimage_precond_bit(parser->tokens[1]);
    if (bit == 0u) {
        return deskimage_playbook_fail_text(parser, "invalid precond record");
    }
    if ((parser->precond_mask & bit) != 0u) {
        return deskimage_playbook_fail_token(parser, "duplicate precond: ", parser->tokens[1]);
    }
    parser->precond_mask |= bit;
    parser->precond_count++;
    return true;
}

bool deskimage_parse_landmark(deskimage_parser *parser) {
    core_str_t line;
    if (!deskimage_playbook_peek(parser, &line)) {
        return deskimage_error_file_text(parser->error, parser->path, "missing landmark record");
    }
    deskimage_playbook_split(parser, line, ' ');
    if (parser->token_overflow || parser->token_count != 2u ||
        !core_str_eq(parser->tokens[0], core_str_from_cstr("landmark"))) {
        return deskimage_playbook_fail_text(parser, "invalid landmark record");
    }
    return deskimage_parse_name_token(parser, parser->tokens[1], "landmark screen name");
}

static bool deskimage_control_duplicate(const deskimage_parser *parser, core_str_t name) {
    for (uint32_t index = 0; index < parser->control_count; index++) {
        if (core_str_eq(name, core_str_from_cstr(parser->control_names[index]))) {
            return true;
        }
    }
    return false;
}

static bool deskimage_validate_control_fields(deskimage_parser *parser) {
    if (!deskimage_parse_rect_token(parser, parser->tokens[2])) {
        return false;
    }
    if (!deskimage_text_matches_crop_ref(parser->tokens[3])) {
        return deskimage_playbook_fail_token(parser, "invalid crop_ref: ", parser->tokens[3]);
    }
    bool opt_none = core_str_eq(parser->tokens[4], core_str_from_cstr("none"));
    if (!opt_none && !deskimage_text_is_qid(parser->tokens[4])) {
        return deskimage_playbook_fail_token(parser, "invalid opt_qid: ", parser->tokens[4]);
    }
    if (!deskimage_text_matches_control_label(parser->tokens[5])) {
        return deskimage_playbook_fail_token(parser, "invalid control label: ", parser->tokens[5]);
    }
    return true;
}

bool deskimage_parse_control(deskimage_parser *parser, core_str_t line) {
    deskimage_playbook_split_control(parser, line);
    if (parser->token_count != 6u || !core_str_eq(parser->tokens[0], core_str_from_cstr("control"))) {
        return deskimage_playbook_fail_text(parser, "invalid control record");
    }
    if (!deskimage_parse_name_token(parser, parser->tokens[1], "control name")) {
        return false;
    }
    if (deskimage_control_duplicate(parser, parser->tokens[1])) {
        return deskimage_playbook_fail_token(parser, "duplicate control name: ", parser->tokens[1]);
    }
    if (!deskimage_validate_control_fields(parser)) {
        return false;
    }
    core_str_t name = parser->tokens[1];
    memcpy(parser->control_names[parser->control_count], name.ptr, name.len);
    parser->control_names[parser->control_count][name.len] = '\0';
    parser->control_count++;
    return true;
}

static bool deskimage_screen_duplicate(const deskimage_parser *parser, core_str_t name) {
    for (uint32_t index = 0; index < parser->screen_count; index++) {
        if (core_str_eq(name, core_str_from_cstr(parser->screen_names[index]))) {
            return true;
        }
    }
    return false;
}

static bool deskimage_screen_record_name(deskimage_parser *parser, core_str_t line, core_str_t *name_out) {
    deskimage_playbook_split(parser, line, ' ');
    if (parser->token_overflow || parser->token_count != 2u) {
        return deskimage_playbook_fail_text(parser, "invalid screen record");
    }
    *name_out = parser->tokens[1];
    return deskimage_parse_name_token(parser, *name_out, "screen name");
}

bool deskimage_parse_screen(deskimage_parser *parser, core_str_t line) {
    core_str_t name;
    if (!deskimage_screen_record_name(parser, line, &name)) {
        return false;
    }
    if (deskimage_screen_duplicate(parser, name)) {
        return deskimage_playbook_fail_token(parser, "duplicate screen name: ", name);
    }
    memcpy(parser->screen_names[parser->screen_count], name.ptr, name.len);
    parser->screen_names[parser->screen_count][name.len] = '\0';
    memcpy(parser->current_screen, name.ptr, name.len);
    parser->current_screen[name.len] = '\0';
    parser->current_screen_length = (uint32_t)name.len;
    parser->screen_count++;
    parser->current_check_count = 0;
    parser->check_kinds = 0;
    return true;
}

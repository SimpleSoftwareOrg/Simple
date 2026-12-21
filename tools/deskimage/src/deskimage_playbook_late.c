#include <string.h>

#include "tools/deskimage/src/deskimage_internal.h"

static uint32_t deskimage_check_kind_bit(core_str_t kind) {
    if (core_str_eq(kind, core_str_from_cstr("hash"))) {
        return 1u;
    }
    if (core_str_eq(kind, core_str_from_cstr("crop"))) {
        return 2u;
    }
    if (core_str_eq(kind, core_str_from_cstr("model"))) {
        return 4u;
    }
    return 0u;
}

static bool deskimage_fail_duplicate_check(deskimage_parser *parser, core_str_t kind) {
    core_buf_t buf;
    deskimage_error_start_line(parser->error, &buf, parser->path, parser->line);
    core_buf_put_str(&buf, core_str_from_cstr("duplicate check kind "));
    deskimage_put_repr(&buf, kind);
    core_buf_put_str(&buf, core_str_from_cstr(" for screen "));
    core_str_t screen = {parser->current_screen, parser->current_screen_length};
    deskimage_put_repr(&buf, screen);
    return false;
}

static bool deskimage_fail_tolerance(deskimage_parser *parser, uint64_t tolerance) {
    core_buf_t buf;
    deskimage_error_start_line(parser->error, &buf, parser->path, parser->line);
    core_buf_put_str(&buf, core_str_from_cstr("crop tolerance out of range: "));
    core_buf_put_u64(&buf, tolerance);
    return false;
}

static bool deskimage_fail_delta(deskimage_parser *parser, uint64_t delta) {
    core_buf_t buf;
    deskimage_error_start_line(parser->error, &buf, parser->path, parser->line);
    core_buf_put_str(&buf, core_str_from_cstr("crop delta out of range: "));
    core_buf_put_u64(&buf, delta);
    return false;
}

static bool deskimage_validate_hash_check(deskimage_parser *parser) {
    if (parser->token_overflow || parser->token_count != 5u ||
        !deskimage_text_matches_sha256(parser->tokens[4])) {
        return deskimage_playbook_fail_text(parser, "invalid hash check record");
    }
    return true;
}

static bool deskimage_validate_crop_delta(deskimage_parser *parser) {
    if (parser->token_count == 6u) {
        return true;
    }
    uint64_t delta = 0;
    if (!deskimage_parse_uint_token(parser, parser->tokens[6], "crop delta", &delta)) {
        return false;
    }
    if (delta > DESKIMAGE_MAX_CROP_DELTA) {
        return deskimage_fail_delta(parser, delta);
    }
    return true;
}

static bool deskimage_validate_crop_check(deskimage_parser *parser) {
    uint64_t tolerance = 0;
    if (parser->token_overflow || parser->token_count < 6u || parser->token_count > 7u ||
        !deskimage_text_matches_sha256(parser->tokens[4])) {
        return deskimage_playbook_fail_text(parser, "invalid crop check record");
    }
    if (!deskimage_parse_uint_token(parser, parser->tokens[5], "crop tolerance", &tolerance)) {
        return false;
    }
    if (tolerance > DESKIMAGE_MAX_CROP_TOLERANCE) {
        return deskimage_fail_tolerance(parser, tolerance);
    }
    return deskimage_validate_crop_delta(parser);
}

static bool deskimage_validate_model_check(deskimage_parser *parser) {
    if (parser->token_overflow || parser->token_count != 5u ||
        !deskimage_text_is_qid(parser->tokens[4])) {
        return deskimage_playbook_fail_text(parser, "invalid model check record");
    }
    return true;
}

static bool deskimage_validate_check_tail(deskimage_parser *parser, core_str_t kind) {
    if (core_str_eq(kind, core_str_from_cstr("hash"))) {
        return deskimage_validate_hash_check(parser);
    }
    if (core_str_eq(kind, core_str_from_cstr("crop"))) {
        return deskimage_validate_crop_check(parser);
    }
    if (core_str_eq(kind, core_str_from_cstr("model"))) {
        return deskimage_validate_model_check(parser);
    }
    return deskimage_playbook_fail_token(parser, "invalid check kind: ", kind);
}

static bool deskimage_check_tokens(deskimage_parser *parser, core_str_t line, core_str_t *kind_out) {
    deskimage_playbook_split(parser, line, ' ');
    if (parser->token_overflow || parser->token_count < 5u ||
        !core_str_eq(parser->tokens[0], core_str_from_cstr("check"))) {
        return deskimage_playbook_fail_text(parser, "invalid check record");
    }
    core_str_t screen = {parser->current_screen, parser->current_screen_length};
    if (!core_str_eq(parser->tokens[1], screen)) {
        return deskimage_playbook_fail_text(parser, "check does not match preceding screen");
    }
    core_str_t kind = parser->tokens[2];
    uint32_t bit = deskimage_check_kind_bit(kind);
    if (bit != 0u && (parser->check_kinds & bit) != 0u) {
        return deskimage_fail_duplicate_check(parser, kind);
    }
    *kind_out = kind;
    return true;
}

bool deskimage_parse_check(deskimage_parser *parser, core_str_t line) {
    core_str_t kind;
    if (!deskimage_check_tokens(parser, line, &kind)) {
        return false;
    }
    if (!deskimage_parse_rect_token(parser, parser->tokens[3])) {
        return false;
    }
    if (!deskimage_validate_check_tail(parser, kind)) {
        return false;
    }
    parser->check_kinds |= deskimage_check_kind_bit(kind);
    parser->current_check_count++;
    return true;
}

static bool deskimage_step_kind_is_control(core_str_t kind) {
    return core_str_eq(kind, core_str_from_cstr("move")) || core_str_eq(kind, core_str_from_cstr("click")) ||
           core_str_eq(kind, core_str_from_cstr("wait"));
}

static bool deskimage_validate_type_arg(deskimage_parser *parser, core_str_t arg) {
    if (!deskimage_text_is_field(arg)) {
        return deskimage_playbook_fail_token(parser, "invalid type field: ", arg);
    }
    return true;
}

static bool deskimage_validate_upload_arg(deskimage_parser *parser, core_str_t arg) {
    if (!deskimage_text_is_media(arg)) {
        return deskimage_playbook_fail_token(parser, "invalid upload slot: ", arg);
    }
    return true;
}

static bool deskimage_validate_key_arg(deskimage_parser *parser, core_str_t arg) {
    if (!deskimage_text_is_key(arg)) {
        return deskimage_playbook_fail_token(parser, "invalid key name: ", arg);
    }
    return true;
}

static bool deskimage_validate_step_arg(deskimage_parser *parser, core_str_t kind, core_str_t arg) {
    if (deskimage_step_kind_is_control(kind)) {
        return deskimage_parse_name_token(parser, arg, "step argument");
    }
    if (core_str_eq(kind, core_str_from_cstr("type"))) {
        return deskimage_validate_type_arg(parser, arg);
    }
    if (core_str_eq(kind, core_str_from_cstr("upload"))) {
        return deskimage_validate_upload_arg(parser, arg);
    }
    return deskimage_validate_key_arg(parser, arg);
}

static bool deskimage_fail_step_seq(deskimage_parser *parser, uint32_t expected, uint64_t actual) {
    core_buf_t buf;
    deskimage_error_start_line(parser->error, &buf, parser->path, parser->line);
    core_buf_put_str(&buf, core_str_from_cstr("step seq must be "));
    core_buf_put_u64(&buf, expected);
    core_buf_put_str(&buf, core_str_from_cstr(", got "));
    core_buf_put_u64(&buf, actual);
    return false;
}

static bool deskimage_step_tokens(deskimage_parser *parser, core_str_t line, uint32_t expected_seq) {
    deskimage_playbook_split(parser, line, ' ');
    if (parser->token_overflow || parser->token_count != 6u ||
        !core_str_eq(parser->tokens[0], core_str_from_cstr("step"))) {
        return deskimage_playbook_fail_text(parser, "invalid step record");
    }
    uint64_t seq = 0;
    if (!deskimage_parse_uint_token(parser, parser->tokens[1], "step seq", &seq)) {
        return false;
    }
    if (seq != expected_seq) {
        return deskimage_fail_step_seq(parser, expected_seq, seq);
    }
    return true;
}

static bool deskimage_step_wait(deskimage_parser *parser) {
    uint64_t wait_ms = 0;
    if (!deskimage_parse_uint_token(parser, parser->tokens[5], "step wait_ms", &wait_ms)) {
        return false;
    }
    if (wait_ms > DESKIMAGE_MAX_STEP_WAIT_MS) {
        return deskimage_playbook_fail_text(parser, "step wait_ms exceeds 30000");
    }
    return true;
}

bool deskimage_parse_step(deskimage_parser *parser, core_str_t line, uint32_t expected_seq) {
    if (!deskimage_step_tokens(parser, line, expected_seq)) {
        return false;
    }
    core_str_t kind = parser->tokens[2];
    if (!deskimage_text_is_step_kind(kind)) {
        return deskimage_playbook_fail_token(parser, "invalid step kind: ", kind);
    }
    if (!deskimage_validate_step_arg(parser, kind, parser->tokens[3])) {
        return false;
    }
    if (!deskimage_parse_name_token(parser, parser->tokens[4], "step screen name")) {
        return false;
    }
    return deskimage_step_wait(parser);
}

static bool deskimage_preview_duplicate(const deskimage_parser *parser) {
    for (uint32_t first = 0; first < parser->token_count; first++) {
        for (uint32_t second = first + 1u; second < parser->token_count; second++) {
            if (core_str_eq(parser->tokens[first], parser->tokens[second])) {
                return true;
            }
        }
    }
    return false;
}

static bool deskimage_preview_head(deskimage_parser *parser, core_str_t *csv_out) {
    core_str_t line;
    if (!deskimage_playbook_peek(parser, &line)) {
        return deskimage_error_file_text(parser->error, parser->path, "missing preview record");
    }
    deskimage_playbook_split(parser, line, ' ');
    if (parser->token_overflow || parser->token_count != 4u ||
        !core_str_eq(parser->tokens[0], core_str_from_cstr("preview"))) {
        return deskimage_playbook_fail_text(parser, "invalid preview record");
    }
    if (!deskimage_parse_rect_token(parser, parser->tokens[1])) {
        return false;
    }
    if (!deskimage_text_is_qid(parser->tokens[2])) {
        return deskimage_playbook_fail_token(parser, "invalid preview qid: ", parser->tokens[2]);
    }
    *csv_out = parser->tokens[3];
    return true;
}

bool deskimage_parse_preview(deskimage_parser *parser) {
    core_str_t csv;
    if (!deskimage_preview_head(parser, &csv)) {
        return false;
    }
    deskimage_playbook_split(parser, csv, ',');
    if (parser->token_overflow || parser->token_count > DESKIMAGE_MAX_FIELD_CSV_ITEMS ||
        deskimage_preview_duplicate(parser)) {
        return deskimage_playbook_fail_text(parser, "invalid preview field_csv");
    }
    for (uint32_t index = 0; index < parser->token_count; index++) {
        if (!deskimage_text_is_preview_item(parser->tokens[index])) {
            return deskimage_playbook_fail_token(parser, "invalid preview field: ", parser->tokens[index]);
        }
    }
    return true;
}

static bool deskimage_fail_gate_seq(deskimage_parser *parser, uint32_t step_count) {
    core_buf_t buf;
    deskimage_error_start_line(parser->error, &buf, parser->path, parser->line);
    core_buf_put_str(&buf, core_str_from_cstr("gate step_seq must equal step count "));
    core_buf_put_u64(&buf, step_count);
    return false;
}

static bool deskimage_gate_head(deskimage_parser *parser) {
    core_str_t line;
    if (!deskimage_playbook_peek(parser, &line)) {
        return deskimage_error_file_text(parser->error, parser->path, "missing gate record");
    }
    deskimage_playbook_split(parser, line, ' ');
    if (parser->token_overflow || parser->token_count != 4u ||
        !core_str_eq(parser->tokens[0], core_str_from_cstr("gate"))) {
        return deskimage_playbook_fail_text(parser, "invalid gate record");
    }
    uint64_t seq = 0;
    if (!deskimage_parse_uint_token(parser, parser->tokens[1], "gate step_seq", &seq)) {
        return false;
    }
    if (seq != parser->step_count) {
        return deskimage_fail_gate_seq(parser, parser->step_count);
    }
    return true;
}

bool deskimage_parse_gate(deskimage_parser *parser) {
    if (!deskimage_gate_head(parser)) {
        return false;
    }
    if (!deskimage_parse_name_token(parser, parser->tokens[2], "gate control name")) {
        return false;
    }
    if (!deskimage_text_is_qid(parser->tokens[3])) {
        return deskimage_playbook_fail_token(parser, "invalid gate qid: ", parser->tokens[3]);
    }
    return true;
}

static bool deskimage_readback_head(deskimage_parser *parser, core_str_t line) {
    deskimage_playbook_split(parser, line, ' ');
    if (parser->token_overflow || parser->token_count != 4u ||
        !core_str_eq(parser->tokens[0], core_str_from_cstr("readback"))) {
        return deskimage_playbook_fail_text(parser, "invalid readback record");
    }
    if (!deskimage_parse_name_token(parser, parser->tokens[1], "readback screen name")) {
        return false;
    }
    if (!deskimage_text_is_qid(parser->tokens[2])) {
        return deskimage_playbook_fail_token(parser, "invalid readback qid: ", parser->tokens[2]);
    }
    return true;
}

bool deskimage_parse_readback(deskimage_parser *parser, core_str_t line) {
    if (!deskimage_readback_head(parser, line)) {
        return false;
    }
    uint64_t wait_ms = 0;
    if (!deskimage_parse_uint_token(parser, parser->tokens[3], "readback wait_ms", &wait_ms)) {
        return false;
    }
    if (wait_ms < DESKIMAGE_MIN_READBACK_WAIT_MS || wait_ms > DESKIMAGE_MAX_READBACK_WAIT_MS) {
        return deskimage_playbook_fail_text(parser, "readback wait_ms must be 1000..30000");
    }
    parser->readback_count++;
    return true;
}

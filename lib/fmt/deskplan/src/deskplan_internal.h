#ifndef LIB_FMT_DESKPLAN_SRC_DESKPLAN_INTERNAL_H
#define LIB_FMT_DESKPLAN_SRC_DESKPLAN_INTERNAL_H

#include "lib/fmt/deskplan/deskplan.h"

typedef enum deskplan_phase {
    DESKPLAN_PHASE_HEADER = 0,
    DESKPLAN_PHASE_HOST,
    DESKPLAN_PHASE_FRAME_HOST,
    DESKPLAN_PHASE_SIGNED_IN,
    DESKPLAN_PHASE_CONTROL,
    DESKPLAN_PHASE_FORBIDDEN,
    DESKPLAN_PHASE_SCREEN,
    DESKPLAN_PHASE_STEP,
    DESKPLAN_PHASE_COMPARE,
    DESKPLAN_PHASE_MONEY_NAME,
    DESKPLAN_PHASE_MONEY_LIMIT,
    DESKPLAN_PHASE_GATE,
    DESKPLAN_PHASE_READBACK,
    DESKPLAN_PHASE_DONE
} deskplan_phase;

typedef struct deskplan_span_t {
    const char *ptr;
    uint32_t len;
    uint32_t col;
} deskplan_span_t;

typedef struct deskplan_parser_t {
    deskplan_t *plan;
    deskplan_error_t *err;
    deskplan_phase phase;
    uint32_t line_num;
    uint64_t ctrl_used;
    uint32_t screen_used;
    uint32_t forbidden_line;
    uint32_t ctrl_lines[DESKPLAN_CONTROLS_MAX];
    uint32_t screen_lines[DESKPLAN_SCREENS_MAX];
} deskplan_parser_t;

__attribute__((warn_unused_result)) bool deskplan_fail(deskplan_parser_t *parser, deskplan_rc reason, uint32_t col);
__attribute__((warn_unused_result)) bool deskplan_store_u8(uint32_t val, uint8_t *out);
__attribute__((warn_unused_result)) bool deskplan_store_u16(uint32_t val, uint16_t *out);
__attribute__((warn_unused_result)) bool deskplan_span_eq(deskplan_span_t span, const char *lit);
__attribute__((warn_unused_result)) bool deskplan_take_token(deskplan_span_t *rest, deskplan_span_t *out);
__attribute__((warn_unused_result)) bool deskplan_take_exact(deskplan_parser_t *parser, deskplan_span_t *rest, deskplan_span_t *toks, size_t count);
__attribute__((warn_unused_result)) bool deskplan_is_ident_chars(deskplan_span_t span);
__attribute__((warn_unused_result)) bool deskplan_parse_name(deskplan_parser_t *parser, deskplan_span_t span, char dst[DESKPLAN_NAME_CAP], uint8_t *len_out);
__attribute__((warn_unused_result)) bool deskplan_parse_uint(deskplan_parser_t *parser, deskplan_span_t span, uint32_t limit, uint32_t *out);
__attribute__((warn_unused_result)) bool deskplan_parse_wait(deskplan_parser_t *parser, deskplan_span_t span, uint32_t *out);
__attribute__((warn_unused_result)) bool deskplan_parse_host(deskplan_parser_t *parser, deskplan_span_t span, bool allow_wild, deskplan_host_t *out);
__attribute__((warn_unused_result)) bool deskplan_check_path(deskplan_parser_t *parser, deskplan_span_t span, deskplan_rc bad_rc);
__attribute__((warn_unused_result)) bool deskplan_unquote(deskplan_parser_t *parser, deskplan_span_t span, deskplan_span_t *inner);
__attribute__((warn_unused_result)) bool deskplan_parse_quoted(deskplan_parser_t *parser, deskplan_span_t span, char dst[DESKPLAN_TEXT_CAP], uint8_t *len_out);

__attribute__((warn_unused_result)) bool deskplan_lookup_job(deskplan_span_t span, uint8_t *out);
__attribute__((warn_unused_result)) bool deskplan_lookup_ctrl_kind(deskplan_span_t span, uint8_t *out);
__attribute__((warn_unused_result)) bool deskplan_lookup_step_kind(deskplan_span_t span, uint8_t *out);
__attribute__((warn_unused_result)) bool deskplan_lookup_field(deskplan_span_t span, uint8_t *out);
__attribute__((warn_unused_result)) bool deskplan_lookup_media(deskplan_span_t span, uint8_t *out);
__attribute__((warn_unused_result)) bool deskplan_lookup_key(deskplan_span_t span, uint8_t *out);

__attribute__((warn_unused_result)) const char *deskplan_job_name(uint8_t kind);
__attribute__((warn_unused_result)) const char *deskplan_ctrl_kind_name(uint8_t kind);
__attribute__((warn_unused_result)) const char *deskplan_step_name(uint8_t kind);
__attribute__((warn_unused_result)) const char *deskplan_field_name(uint8_t kind);
__attribute__((warn_unused_result)) const char *deskplan_media_name(uint8_t kind);
__attribute__((warn_unused_result)) const char *deskplan_key_name(uint8_t kind);
__attribute__((warn_unused_result)) const char *deskplan_scheme_name(uint8_t scheme);

__attribute__((warn_unused_result)) bool deskplan_is_check_job(uint8_t job);
__attribute__((warn_unused_result)) bool deskplan_is_money_job(uint8_t job);
__attribute__((warn_unused_result)) bool deskplan_job_needs_gate(uint8_t job);
__attribute__((warn_unused_result)) bool deskplan_job_needs_readback(uint8_t job);
__attribute__((warn_unused_result)) bool deskplan_is_clickable_ctrl(uint8_t kind);
__attribute__((warn_unused_result)) bool deskplan_step_has_ctrl(uint8_t kind);
__attribute__((warn_unused_result)) bool deskplan_find_control(const deskplan_t *plan, deskplan_span_t span, uint8_t *out);
__attribute__((warn_unused_result)) bool deskplan_find_screen(const deskplan_t *plan, deskplan_span_t span, uint8_t *out);
__attribute__((warn_unused_result)) bool deskplan_has_compare(const deskplan_t *plan, uint8_t ctrl_idx, uint8_t field);
void deskplan_mark_ctrl_used(deskplan_parser_t *parser, uint8_t idx);
void deskplan_mark_screen_used(deskplan_parser_t *parser, uint8_t idx);
__attribute__((warn_unused_result)) bool deskplan_add_wait(deskplan_parser_t *parser, uint32_t wait_ms, uint32_t col);

__attribute__((warn_unused_result)) bool deskplan_on_header(deskplan_parser_t *parser, deskplan_span_t rest);
__attribute__((warn_unused_result)) bool deskplan_on_host(deskplan_parser_t *parser, deskplan_span_t rest);
__attribute__((warn_unused_result)) bool deskplan_on_frame_host(deskplan_parser_t *parser, deskplan_span_t rest);
__attribute__((warn_unused_result)) bool deskplan_on_start(deskplan_parser_t *parser, deskplan_span_t rest);
__attribute__((warn_unused_result)) bool deskplan_on_signed_in(deskplan_parser_t *parser, deskplan_span_t rest);
__attribute__((warn_unused_result)) bool deskplan_on_control(deskplan_parser_t *parser, deskplan_span_t rest);
__attribute__((warn_unused_result)) bool deskplan_on_forbidden(deskplan_parser_t *parser, deskplan_span_t rest);
__attribute__((warn_unused_result)) bool deskplan_on_screen(deskplan_parser_t *parser, deskplan_span_t rest);
__attribute__((warn_unused_result)) bool deskplan_on_step(deskplan_parser_t *parser, deskplan_span_t rest);
__attribute__((warn_unused_result)) bool deskplan_on_compare(deskplan_parser_t *parser, deskplan_span_t rest);
__attribute__((warn_unused_result)) bool deskplan_on_money(deskplan_parser_t *parser, deskplan_span_t rest);
__attribute__((warn_unused_result)) bool deskplan_on_gate(deskplan_parser_t *parser, deskplan_span_t rest);
__attribute__((warn_unused_result)) bool deskplan_on_readback(deskplan_parser_t *parser, deskplan_span_t rest);
__attribute__((warn_unused_result)) deskplan_rc deskplan_judge_name(const deskplan_t *plan, core_str_t name);
__attribute__((warn_unused_result)) bool deskplan_check_plan(deskplan_parser_t *parser);

#endif

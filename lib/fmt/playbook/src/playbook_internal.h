#ifndef LIB_FMT_PLAYBOOK_SRC_PLAYBOOK_INTERNAL_H
#define LIB_FMT_PLAYBOOK_SRC_PLAYBOOK_INTERNAL_H

#include "lib/fmt/playbook/playbook.h"

enum {
    PLAYBOOK_HEX_LEN = 64,
    PLAYBOOK_PREVIEW_ITEMS_COUNT = 13
};

_Static_assert(PLAYBOOK_PREVIEW_ITEMS_COUNT == 9 + 4, "preview items equal fields plus media slots");

typedef enum playbook_phase {
    PHASE_HEADER = 0,
    PHASE_HOST,
    PHASE_PRECOND,
    PHASE_LANDMARK,
    PHASE_CONTROL,
    PHASE_SCREEN,
    PHASE_STEP,
    PHASE_PREVIEW,
    PHASE_GATE,
    PHASE_READBACK,
    PHASE_DONE
} playbook_phase;

typedef struct playbook_span_t {
    const char *ptr;
    uint32_t len;
    uint32_t col;
} playbook_span_t;

typedef struct playbook_parser_t {
    playbook_t *book;
    playbook_error_t *err;
    playbook_phase phase;
    uint32_t line_num;
    uint32_t current_screen;
    uint32_t precond_mask;
    uint8_t has_current_screen;
    uint8_t landmark_len;
    uint8_t reserved[2];
    char landmark_name[PLAYBOOK_NAME_CAP];
    uint8_t pad[3];
    uint32_t landmark_line;
    uint32_t landmark_col;
} playbook_parser_t;

__attribute__((warn_unused_result)) bool playbook_fail(playbook_parser_t *parser, playbook_rc reason, uint32_t col);
__attribute__((warn_unused_result)) bool playbook_store_u8(uint32_t val, uint8_t *out);
__attribute__((warn_unused_result)) bool playbook_store_u16(uint32_t val, uint16_t *out);
__attribute__((warn_unused_result)) bool playbook_span_eq(playbook_span_t span, const char *lit);
__attribute__((warn_unused_result)) bool playbook_span_take(playbook_span_t *rest, playbook_span_t *out);
__attribute__((warn_unused_result)) bool playbook_is_ident_chars(playbook_span_t span);
__attribute__((warn_unused_result)) bool playbook_parse_name(playbook_parser_t *parser, playbook_span_t span, char dst[PLAYBOOK_NAME_CAP], uint8_t *len_out);
__attribute__((warn_unused_result)) bool playbook_parse_uint(playbook_parser_t *parser, playbook_span_t span, uint32_t limit, uint32_t *out);
__attribute__((warn_unused_result)) bool playbook_parse_rect(playbook_parser_t *parser, playbook_span_t span, playbook_rect_t *out);
__attribute__((warn_unused_result)) bool playbook_parse_hex(playbook_parser_t *parser, playbook_span_t span, uint8_t out[PLAYBOOK_HASH_BYTES]);
__attribute__((warn_unused_result)) bool playbook_parse_host(playbook_parser_t *parser, playbook_span_t span, playbook_host_t *out);

__attribute__((warn_unused_result)) bool playbook_lookup_precond(playbook_span_t span, uint8_t *out);
__attribute__((warn_unused_result)) bool playbook_lookup_check_kind(playbook_span_t span, uint8_t *out);
__attribute__((warn_unused_result)) bool playbook_lookup_step_kind(playbook_span_t span, uint8_t *out);
__attribute__((warn_unused_result)) bool playbook_lookup_field(playbook_span_t span, uint8_t *out);
__attribute__((warn_unused_result)) bool playbook_lookup_media(playbook_span_t span, uint8_t *out);
__attribute__((warn_unused_result)) bool playbook_lookup_key(playbook_span_t span, uint8_t *out);
__attribute__((warn_unused_result)) bool playbook_lookup_qid(playbook_span_t span, uint8_t *out);
__attribute__((warn_unused_result)) bool playbook_lookup_preview_item(playbook_span_t span, uint8_t *out);

__attribute__((warn_unused_result)) const char *playbook_precond_name(uint8_t kind);
__attribute__((warn_unused_result)) const char *playbook_check_name(uint8_t kind);
__attribute__((warn_unused_result)) const char *playbook_step_name(uint8_t kind);
__attribute__((warn_unused_result)) const char *playbook_field_name(uint8_t kind);
__attribute__((warn_unused_result)) const char *playbook_media_name(uint8_t kind);
__attribute__((warn_unused_result)) const char *playbook_key_name(uint8_t kind);
__attribute__((warn_unused_result)) const char *playbook_qid_name(uint8_t qid);
__attribute__((warn_unused_result)) const char *playbook_preview_item_name(uint8_t item);

__attribute__((warn_unused_result)) bool playbook_find_control(const playbook_t *book, playbook_span_t span, uint8_t *out);
__attribute__((warn_unused_result)) bool playbook_find_screen(const playbook_t *book, playbook_span_t span, uint8_t *out);
__attribute__((warn_unused_result)) bool playbook_add_wait(playbook_parser_t *parser, uint32_t wait_ms, uint32_t col);

__attribute__((warn_unused_result)) bool playbook_on_header(playbook_parser_t *parser, playbook_span_t rest);
__attribute__((warn_unused_result)) bool playbook_on_host(playbook_parser_t *parser, playbook_span_t rest);
__attribute__((warn_unused_result)) bool playbook_on_precond(playbook_parser_t *parser, playbook_span_t rest);
__attribute__((warn_unused_result)) bool playbook_on_landmark(playbook_parser_t *parser, playbook_span_t rest);
__attribute__((warn_unused_result)) bool playbook_on_control(playbook_parser_t *parser, playbook_span_t rest);
__attribute__((warn_unused_result)) bool playbook_on_screen(playbook_parser_t *parser, playbook_span_t rest);
__attribute__((warn_unused_result)) bool playbook_on_check(playbook_parser_t *parser, playbook_span_t rest);
__attribute__((warn_unused_result)) bool playbook_on_step(playbook_parser_t *parser, playbook_span_t rest);
__attribute__((warn_unused_result)) bool playbook_on_preview(playbook_parser_t *parser, playbook_span_t rest);
__attribute__((warn_unused_result)) bool playbook_on_gate(playbook_parser_t *parser, playbook_span_t rest);
__attribute__((warn_unused_result)) bool playbook_on_readback(playbook_parser_t *parser, playbook_span_t rest);

#endif

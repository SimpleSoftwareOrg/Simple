#ifndef SYSTEMS_OUTSIDE_D1_D1_CONTENT_SRC_D1_CONTENT_PART_H
#define SYSTEMS_OUTSIDE_D1_D1_CONTENT_SRC_D1_CONTENT_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/outside/d1/d1_content/d1_content.h"

enum { D1_CONTENT_INNER_DEPTH = 4 };

__attribute__((warn_unused_result)) bool d1_content_utf8_no_nul(const char *bytes, size_t length);
__attribute__((warn_unused_result)) size_t d1_content_utf8_prefix(const char *bytes, size_t length, size_t limit);
__attribute__((warn_unused_result)) uint16_t d1_content_u16(uint64_t value);
__attribute__((warn_unused_result)) uint8_t d1_content_u8(uint64_t value);
void d1_content_set_text_field(d1_content *content, uint8_t field, const jpull_tok_t *tok);
void d1_content_set_djs(d1_content *content, const jpull_tok_t *tok);
void d1_content_parse_tickets(d1_content *content, const jpull_tok_t *tok);
void d1_content_parse_images(d1_content *content, const d1_content_base *base, const jpull_tok_t *tok);
void d1_content_sort_tickets(d1_content *content);
void d1_content_sort_images(d1_content *content);
__attribute__((warn_unused_result)) bool d1_content_token_string(const jpull_tok_t *tok, core_str_t *out);
__attribute__((warn_unused_result)) bool d1_content_parse_int64(const jpull_tok_t *tok, int64_t *value);
__attribute__((warn_unused_result)) bool d1_content_array_open(d1_content *content, const jpull_tok_t *tok, bool *absent);
__attribute__((warn_unused_result)) bool d1_content_inner_next(jpull_t *parser, jpull_tok_t *tok);
__attribute__((warn_unused_result)) uint16_t d1_content_text_offset(uint8_t field);
__attribute__((warn_unused_result)) uint16_t d1_content_text_limit(uint8_t field);
void d1_content_mark_cut(d1_content *content, uint8_t field);
__attribute__((warn_unused_result)) bool d1_content_copy_name(const jpull_tok_t *tok, char *dest, uint8_t limit, uint8_t *length);

#endif

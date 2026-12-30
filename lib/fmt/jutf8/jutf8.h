/* lib/fmt/jutf8/jutf8.h: strict UTF-8 sequence check (json_utf8_seq_len) shared by jdom (parser) and jw (writer),
 * which must not depend on each other.
 * Level L3. Deps: none (std only). */
#ifndef LIB_FMT_JUTF8_JUTF8_H
#define LIB_FMT_JUTF8_JUTF8_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    UTF8_ONE_BYTE_LIMIT = 0x80,
    UTF8_TWO_BYTE_LIMIT = 0x800,
    UNICODE_SUPPLEMENTARY_FIRST = 0x10000,
    UTF8_CONTINUATION = 0x80,
    UTF8_CONTINUATION_MASK = 0x3F,
    UTF8_CONTINUATION_LAST = UTF8_CONTINUATION | UTF8_CONTINUATION_MASK,
    UTF8_CONTINUATION_BITS = 6,
    UTF8_TWO_CONTINUATIONS_BITS = 2 * UTF8_CONTINUATION_BITS,
    UTF8_THREE_CONTINUATIONS_BITS = 3 * UTF8_CONTINUATION_BITS,
    UTF8_TWO_BYTE_LEAD = 0xC0,
    UTF8_TWO_BYTE_LEAD_FIRST = 0xC2,
    UTF8_TWO_BYTE_LEAD_LAST = 0xDF,
    UTF8_THREE_BYTE_LEAD = 0xE0,
    UTF8_THREE_BYTE_LEAD_LAST = 0xEF,
    UTF8_SURROGATE_LEAD = 0xED,
    UTF8_FOUR_BYTE_LEAD = 0xF0,
    UTF8_FOUR_BYTE_LEAD_LAST = 0xF4,
    UTF8_MULTIBYTE_MIN_LENGTH = 2,
    UTF8_BMP_MAX_LENGTH = 3,
    UTF8_MAX_LENGTH = 4,
    UTF16_HIGH_SURROGATE_FIRST = 0xD800,
    UTF16_HIGH_SURROGATE_LAST = 0xDBFF,
    UTF16_LOW_SURROGATE_FIRST = 0xDC00,
    UTF16_LOW_SURROGATE_LAST = 0xDFFF,
    UTF16_SURROGATE_PAYLOAD_BITS = 10,
    UTF16_SURROGATE_PAYLOAD_MASK = 0x3FF
};

/* Length (1..4) of the valid UTF-8 sequence starting at p[0], looking at no more than n bytes; 0 when the
 * sequence is malformed, truncated, overlong, a surrogate, or above U+10FFFF. p is non-NULL and n >= 1. */
__attribute__((warn_unused_result)) size_t json_utf8_seq_len(const unsigned char *p, size_t n);

__attribute__((warn_unused_result)) static inline bool json_utf8_continues(unsigned char byte) {
    return byte >= UTF8_CONTINUATION && byte <= UTF8_CONTINUATION_LAST;
}

/* The character of a valid sequence of len bytes (json_utf8_seq_len has said so): U+0000 to U+10FFFF. */
__attribute__((warn_unused_result)) uint32_t json_utf8_character(const unsigned char *p, size_t len);

/* Whether the valid sequence of len bytes at p is a character that shows as nothing or turns the reading direction:
 * the whole of Unicode's Default_Ignorable_Code_Point (DerivedCoreProperties.txt 18.0.0; the same 4,174 code points in
 * 15.0.0), and U+0080-009F, U+2028, U+2029, U+FFF9-FFFB. U+200D and U+FE0F, which emoji are built with, are in the set:
 * a caller that shows emoji asks json_utf8_in_emoji first. False when len is 0. */
__attribute__((warn_unused_result)) bool json_utf8_hidden(const unsigned char *p, size_t len);

/* Whether the character at byte `place` of a text of len bytes is a U+FE0F or U+200D where an emoji has it, by the emoji
 * tables of Unicode 18.0.0. U+FE0F right after a character that has an emoji style (emoji-variation-sequences.txt: hearts,
 * U+00A9, U+00AE, U+2122, some arrows), and after a digit, # or * only when U+20E3 follows directly. U+200D after an
 * emoji (the property Emoji of emoji-data.txt), or after its one U+FE0F, and before an emoji; digits, #, *, flag letters
 * and a skin tone that begins a part join nothing. Everywhere else, a second U+FE0F among it, the two show as nothing and
 * the answer is false. Looks at most two characters back and one ahead. False for bad UTF-8 and when place >= len. */
__attribute__((warn_unused_result)) bool json_utf8_in_emoji(const unsigned char *text, size_t len, size_t place);

typedef enum json_utf8_blank_kind {
    JSON_UTF8_NOT_BLANK = 0,
    JSON_UTF8_BLANK_WIDE = 1,
    JSON_UTF8_BLANK_NARROW = 2
} json_utf8_blank_kind;

__attribute__((warn_unused_result)) json_utf8_blank_kind json_utf8_blank(const unsigned char *bytes, size_t len);

#endif

#ifndef LIB_FMT_TLSHELLO_SRC_TLSHELLO_INTERNAL_H
#define LIB_FMT_TLSHELLO_SRC_TLSHELLO_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/tlshello/tlshello.h"

enum {
    TLSHELLO_REC_HEAD = 5,
    TLSHELLO_HS_HEAD = 4,
    TLSHELLO_REC_TYPE_HS = 22,
    TLSHELLO_VER_MAJOR = 3,
    TLSHELLO_HS_CLIENT_HELLO = 1,
    TLSHELLO_SID_MAX = 32,
    TLSHELLO_RANDOM_LEN = 32,
    TLSHELLO_VER_LEN = 2,
    TLSHELLO_EXT_SNI = 0,
    TLSHELLO_EXT_ECH = 65037,
    TLSHELLO_EXT_ESNI = 65486
};

typedef struct tlshello_scan {
    size_t used;
    size_t hs_len;
    size_t hs_seen;
    size_t raw_pos;
    size_t head_len;
    uint8_t head[TLSHELLO_HS_HEAD];
    tlshello_why why;
} tlshello_scan;

typedef struct tlshello_cursor {
    const unsigned char *bytes;
    size_t rec_pos;
    size_t rec_end;
    size_t used;
    size_t left;
} tlshello_cursor;

typedef struct tlshello_sni_state {
    size_t ext_count;
    size_t entry_count;
    uint8_t first_type;
    tlshello_why why;
} tlshello_sni_state;

uint32_t tlshello_read_u16(const unsigned char *ptr);
uint32_t tlshello_read_u24(const unsigned char *ptr);
tlshello_result tlshello_scan_records(const unsigned char *bytes, size_t len, tlshello_scan *scan);
bool tlshello_cur_byte(tlshello_cursor *cur, uint8_t *out);
bool tlshello_cur_u16(tlshello_cursor *cur, uint32_t *out);
bool tlshello_cur_skip(tlshello_cursor *cur, size_t count);
bool tlshello_cur_copy(tlshello_cursor *cur, char *dst, size_t count);
tlshello_why tlshello_parse_body(const unsigned char *bytes, const tlshello_scan *scan, tlshello_facts *facts);

#endif

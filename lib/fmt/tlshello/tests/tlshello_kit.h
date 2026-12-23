#ifndef LIB_FMT_TLSHELLO_TESTS_TLSHELLO_KIT_H
#define LIB_FMT_TLSHELLO_TESTS_TLSHELLO_KIT_H

#include <stddef.h>
#include <stdint.h>

enum { TLSKIT_BUF_MAX = 20000 };

typedef struct tlskit_buf {
    unsigned char data[TLSKIT_BUF_MAX];
    size_t len;
} tlskit_buf;

void tlskit_reset(tlskit_buf *buf);
void tlskit_push_byte(tlskit_buf *buf, uint32_t val);
void tlskit_push_u16(tlskit_buf *buf, uint32_t val);
void tlskit_push_u24(tlskit_buf *buf, uint32_t val);
void tlskit_push_bytes(tlskit_buf *buf, const void *src, size_t count);
void tlskit_push_fill(tlskit_buf *buf, uint32_t val, size_t count);
void tlskit_push_ext(tlskit_buf *buf, uint32_t ext_type, const unsigned char *payload, size_t plen);
void tlskit_push_sni_entry(tlskit_buf *buf, uint32_t entry_type, const char *name, size_t name_len);
void tlskit_push_sni_ext(tlskit_buf *buf, const tlskit_buf *entries);
void tlskit_push_hello_head(tlskit_buf *buf, size_t body_len);
void tlskit_push_hello_fixed(tlskit_buf *buf, size_t sid_len, size_t cipher_bytes, size_t comp_len);
void tlskit_build_ext_hello(tlskit_buf *msg, const tlskit_buf *exts);
void tlskit_build_simple(tlskit_buf *msg, const char *name, size_t name_len, size_t key_share_len);
void tlskit_wrap_one(tlskit_buf *out, const tlskit_buf *msg, uint32_t minor);
void tlskit_wrap_split(tlskit_buf *out, const tlskit_buf *msg, const size_t *cuts, size_t cut_count);

#endif

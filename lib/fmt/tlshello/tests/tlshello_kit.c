#include <string.h>

#include "lib/fmt/tlshello/tests/tlshello_kit.h"

static tlskit_buf g_kit_entries;
static tlskit_buf g_kit_exts;

static uint8_t tlskit_low_byte(uint32_t val) {
    uint32_t masked = val & 0xFFu;
    uint8_t out = 0u;
    memcpy(&out, &masked, sizeof out);
    return out;
}

static uint32_t tlskit_size_u32(size_t val) {
    uint32_t out = 0u;
    if (val <= UINT32_MAX) {
        memcpy(&out, &val, sizeof out);
    }
    return out;
}

void tlskit_reset(tlskit_buf *buf) {
    buf->len = 0;
}

void tlskit_push_byte(tlskit_buf *buf, uint32_t val) {
    if (buf->len < TLSKIT_BUF_MAX) {
        buf->data[buf->len] = tlskit_low_byte(val);
        buf->len++;
    }
}

void tlskit_push_u16(tlskit_buf *buf, uint32_t val) {
    tlskit_push_byte(buf, val >> 8u);
    tlskit_push_byte(buf, val);
}

void tlskit_push_u24(tlskit_buf *buf, uint32_t val) {
    tlskit_push_byte(buf, val >> 16u);
    tlskit_push_byte(buf, val >> 8u);
    tlskit_push_byte(buf, val);
}

void tlskit_push_bytes(tlskit_buf *buf, const void *src, size_t count) {
    if (count > 0 && buf->len + count <= TLSKIT_BUF_MAX) {
        memcpy(buf->data + buf->len, src, count);
        buf->len += count;
    }
}

void tlskit_push_fill(tlskit_buf *buf, uint32_t val, size_t count) {
    if (count > 0 && buf->len + count <= TLSKIT_BUF_MAX) {
        memset(buf->data + buf->len, tlskit_low_byte(val), count);
        buf->len += count;
    }
}

void tlskit_push_ext(tlskit_buf *buf, uint32_t ext_type, const unsigned char *payload, size_t plen) {
    tlskit_push_u16(buf, ext_type);
    tlskit_push_u16(buf, tlskit_size_u32(plen));
    tlskit_push_bytes(buf, payload, plen);
}

void tlskit_push_sni_entry(tlskit_buf *buf, uint32_t entry_type, const char *name, size_t name_len) {
    tlskit_push_byte(buf, entry_type);
    tlskit_push_u16(buf, tlskit_size_u32(name_len));
    tlskit_push_bytes(buf, name, name_len);
}

void tlskit_push_sni_ext(tlskit_buf *buf, const tlskit_buf *entries) {
    uint32_t list_len = tlskit_size_u32(entries->len);
    tlskit_push_u16(buf, 0u);
    tlskit_push_u16(buf, list_len + 2u);
    tlskit_push_u16(buf, list_len);
    tlskit_push_bytes(buf, entries->data, entries->len);
}

void tlskit_push_hello_head(tlskit_buf *buf, size_t body_len) {
    tlskit_push_byte(buf, 1u);
    tlskit_push_u24(buf, tlskit_size_u32(body_len));
}

void tlskit_push_hello_fixed(tlskit_buf *buf, size_t sid_len, size_t cipher_bytes, size_t comp_len) {
    tlskit_push_u16(buf, 0x0303u);
    tlskit_push_fill(buf, 0x42u, 32u);
    tlskit_push_byte(buf, tlskit_size_u32(sid_len));
    tlskit_push_fill(buf, 0x11u, sid_len);
    tlskit_push_u16(buf, tlskit_size_u32(cipher_bytes));
    tlskit_push_fill(buf, 0x13u, cipher_bytes);
    tlskit_push_byte(buf, tlskit_size_u32(comp_len));
    tlskit_push_fill(buf, 0x00u, comp_len);
}

void tlskit_build_ext_hello(tlskit_buf *msg, const tlskit_buf *exts) {
    tlskit_reset(msg);
    tlskit_push_hello_head(msg, 43u + exts->len);
    tlskit_push_hello_fixed(msg, 0u, 2u, 1u);
    tlskit_push_u16(msg, tlskit_size_u32(exts->len));
    tlskit_push_bytes(msg, exts->data, exts->len);
}

void tlskit_build_simple(tlskit_buf *msg, const char *name, size_t name_len, size_t key_share_len) {
    tlskit_reset(&g_kit_entries);
    tlskit_push_sni_entry(&g_kit_entries, 0u, name, name_len);
    tlskit_reset(&g_kit_exts);
    tlskit_push_sni_ext(&g_kit_exts, &g_kit_entries);
    if (key_share_len > 0) {
        tlskit_push_u16(&g_kit_exts, 51u);
        tlskit_push_u16(&g_kit_exts, tlskit_size_u32(key_share_len));
        tlskit_push_fill(&g_kit_exts, 0x77u, key_share_len);
    }
    tlskit_build_ext_hello(msg, &g_kit_exts);
}

void tlskit_wrap_one(tlskit_buf *out, const tlskit_buf *msg, uint32_t minor) {
    tlskit_reset(out);
    tlskit_push_byte(out, 22u);
    tlskit_push_byte(out, 3u);
    tlskit_push_byte(out, minor);
    tlskit_push_u16(out, tlskit_size_u32(msg->len));
    tlskit_push_bytes(out, msg->data, msg->len);
}

void tlskit_wrap_split(tlskit_buf *out, const tlskit_buf *msg, const size_t *cuts, size_t cut_count) {
    size_t prev = 0;
    size_t idx = 0;
    tlskit_reset(out);
    while (idx <= cut_count) {
        size_t next = (idx < cut_count) ? cuts[idx] : msg->len;
        size_t chunk = next - prev;
        tlskit_push_byte(out, 22u);
        tlskit_push_byte(out, 3u);
        tlskit_push_byte(out, 1u);
        tlskit_push_u16(out, tlskit_size_u32(chunk));
        tlskit_push_bytes(out, msg->data + prev, chunk);
        prev = next;
        idx++;
    }
}

#include "tools/eventcopy/src/ec_internal.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

typedef struct ec_writer {
    int32_t desc;
    size_t used;
    unsigned char buf[EC_CHUNK];
} ec_writer;

typedef struct ec_reader {
    int32_t desc;
    size_t pos;
    size_t len;
    unsigned char buf[EC_CHUNK];
} ec_reader;

static ec_writer ask_writer;
static ec_reader ask_reader;

static bool writer_flush(ec_writer *out) {
    bool good = out->used == 0u || tk_write_all(out->desc, out->buf, out->used);
    out->used = 0u;
    return good;
}

static bool writer_put(ec_writer *out, const void *data, size_t len) {
    const unsigned char *bytes = (const unsigned char *)data;
    while (len > 0u) {
        size_t space = sizeof out->buf - out->used;
        size_t take = len < space ? len : space;
        memcpy(out->buf + out->used, bytes, take);
        out->used += take;
        bytes += take;
        len -= take;
        if (out->used == sizeof out->buf && !writer_flush(out)) return false;
    }
    return true;
}

static bool write_ask_blobs(ec_writer *out, const ec_blob_list *blobs) {
    char hex[EC_HEX_BYTES];
    for (uint32_t idx = 0; idx < blobs->count; idx++) {
        ec_hex_of(blobs->ids[idx], hex);
        if (idx > 0u && !writer_put(out, ",", 1u)) return false;
        if (!writer_put(out, "\"", 1u) || !writer_put(out, hex, EC_BLOB_LEN) || !writer_put(out, "\"", 1u)) return false;
    }
    return true;
}

bool ec_write_ask(int32_t desc, const ec_ask_msg *msg, char *err) {
    char head[160];
    int32_t hlen = snprintf(head, sizeof head, "{\"have\":%llu,\"sum\":\"%s\",\"blobs\":[",
                            (unsigned long long)msg->have, msg->sum);
    if (hlen < 0 || (size_t)hlen >= sizeof head) {
        (void)snprintf(err, EC_ERR_ROOM, "cannot format ask header");
        return false;
    }
    ask_writer.desc = desc;
    ask_writer.used = 0u;
    bool good = writer_put(&ask_writer, head, (size_t)hlen) && write_ask_blobs(&ask_writer, &msg->blobs) &&
                writer_put(&ask_writer, "]}\n", 3u) && writer_flush(&ask_writer);
    if (!good) (void)snprintf(err, EC_ERR_ROOM, "cannot send ask");
    return good;
}

static bool reader_refill(ec_reader *inp) {
    inp->pos = 0u;
    inp->len = 0u;
    for (;;) {
        ssize_t got = read(inp->desc, inp->buf, sizeof inp->buf);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) return false;
        inp->len = (size_t)got;
        return true;
    }
}

static int32_t reader_peek(ec_reader *inp) {
    return (inp->pos < inp->len || reader_refill(inp)) ? (int32_t)inp->buf[inp->pos] : -1;
}

static int32_t skip_ws(ec_reader *inp) {
    for (;;) {
        int32_t byte = reader_peek(inp);
        if (byte != ' ' && byte != '\t' && byte != '\r') return byte;
        inp->pos++;
    }
}

static bool expect_char(ec_reader *inp, char want) {
    if (skip_ws(inp) != (int32_t)want) return false;
    inp->pos++;
    return true;
}

static bool read_quoted(ec_reader *inp, char *out, size_t cap, size_t *len_out) {
    if (!expect_char(inp, '"')) return false;
    size_t used = 0u;
    for (;;) {
        int32_t byte = reader_peek(inp);
        if (byte < 0x20 || byte == '\\') return false;
        inp->pos++;
        if (byte == '"') {
            out[used] = '\0';
            *len_out = used;
            return true;
        }
        if (used + 1u >= cap) return false;
        out[used++] = (char)byte;
    }
}

static bool read_u64(ec_reader *inp, uint64_t *out) {
    int32_t first = skip_ws(inp);
    if (first < '0' || first > '9') return false;
    uint64_t total = 0u;
    size_t digits = 0u;
    for (;;) {
        int32_t byte = reader_peek(inp);
        if (byte < '0' || byte > '9') break;
        inp->pos++;
        uint64_t digit = (uint64_t)(byte - '0');
        if (total > (UINT64_MAX - digit) / 10u || (++digits > 1u && first == '0')) return false;
        total = total * 10u + digit;
    }
    *out = total;
    return digits > 0u;
}

static bool read_one_blob(ec_reader *inp, ec_blob_list *blobs, uint64_t *total, char *err) {
    char hex[EC_HEX_BYTES];
    uint8_t raw[SHA256_BYTES];
    size_t hlen = 0u;
    if (!read_quoted(inp, hex, sizeof hex, &hlen) || hlen != EC_BLOB_LEN || !ec_hex_to_bytes(hex, raw)) {
        (void)snprintf(err, EC_ERR_ROOM, "invalid blob name in ask");
        return false;
    }
    if (*total < EC_MAX_BLOBS) memcpy(blobs->ids[*total], raw, SHA256_BYTES);
    (*total)++;
    return true;
}

static bool finish_blob_array(ec_blob_list *blobs, uint64_t total, char *err) {
    if (total > EC_MAX_BLOBS) {
        (void)snprintf(err, EC_ERR_ROOM, "too many blobs in ask: %llu exceeds %u",
                       (unsigned long long)total, (unsigned)EC_MAX_BLOBS);
        return false;
    }
    blobs->count = (uint32_t)total;
    ec_blob_sort(blobs);
    return true;
}

static bool read_blob_array(ec_reader *inp, ec_blob_list *blobs, char *err) {
    uint64_t total = 0u;
    blobs->count = 0u;
    if (!expect_char(inp, '[')) return false;
    if (skip_ws(inp) == ']') {
        inp->pos++;
        return true;
    }
    for (;;) {
        if (!read_one_blob(inp, blobs, &total, err)) return false;
        int32_t next = skip_ws(inp);
        if (next == ']') {
            inp->pos++;
            return finish_blob_array(blobs, total, err);
        }
        if (next != ',') return false;
        inp->pos++;
    }
}

static bool read_ask_field(ec_reader *inp, ec_ask_msg *msg, uint32_t *seen, char *err) {
    char key[16];
    size_t klen = 0u;
    size_t slen = 0u;
    if (!read_quoted(inp, key, sizeof key, &klen) || !expect_char(inp, ':')) return false;
    if (strcmp(key, "have") == 0 && (*seen & 1u) == 0u) {
        *seen |= 1u;
        return read_u64(inp, &msg->have);
    }
    if (strcmp(key, "sum") == 0 && (*seen & 2u) == 0u) {
        *seen |= 2u;
        return read_quoted(inp, msg->sum, sizeof msg->sum, &slen);
    }
    if (strcmp(key, "blobs") == 0 && (*seen & 4u) == 0u) {
        *seen |= 4u;
        return read_blob_array(inp, &msg->blobs, err);
    }
    return false;
}

void ec_reset_reader(void) {
    ask_reader.desc = -1;
    ask_reader.pos = 0u;
    ask_reader.len = 0u;
}

static void ensure_desc(int32_t desc) {
    if (ask_reader.desc == desc) return;
    ask_reader.desc = desc;
    ask_reader.pos = 0u;
    ask_reader.len = 0u;
}

bool ec_read_line(int32_t desc, char *buf, size_t cap, size_t *len_out) {
    ensure_desc(desc);
    size_t used = 0u;
    while (used + 1u < cap) {
        int32_t byte = reader_peek(&ask_reader);
        if (byte < 0) return false;
        ask_reader.pos++;
        buf[used++] = (char)byte;
        if (byte == '\n') {
            buf[used] = '\0';
            *len_out = used;
            return true;
        }
    }
    return false;
}

bool ec_read_stream(int32_t desc, void *data, size_t len) {
    unsigned char *bytes = (unsigned char *)data;
    ensure_desc(desc);
    while (len > 0u) {
        if (ask_reader.pos >= ask_reader.len && !reader_refill(&ask_reader)) return false;
        size_t avail = ask_reader.len - ask_reader.pos;
        size_t take = len < avail ? len : avail;
        memcpy(bytes, ask_reader.buf + ask_reader.pos, take);
        ask_reader.pos += take;
        bytes += take;
        len -= take;
    }
    return true;
}

static bool read_ask_object(ec_reader *inp, ec_ask_msg *msg, char *err) {
    uint32_t seen = 0u;
    if (!expect_char(inp, '{') || skip_ws(inp) == '}') return false;
    for (;;) {
        if (!read_ask_field(inp, msg, &seen, err)) return false;
        int32_t next = skip_ws(inp);
        if (next == '}') {
            inp->pos++;
            return seen == 7u && expect_char(inp, '\n');
        }
        if (next != ',') return false;
        inp->pos++;
    }
}

bool ec_read_ask(int32_t desc, ec_ask_msg *msg, char *err) {
    ensure_desc(desc);
    msg->have = 0u;
    msg->sum[0] = '\0';
    msg->blobs.count = 0u;
    if (read_ask_object(&ask_reader, msg, err)) return true;
    if (err[0] == '\0') (void)snprintf(err, EC_ERR_ROOM, "invalid ask message");
    return false;
}

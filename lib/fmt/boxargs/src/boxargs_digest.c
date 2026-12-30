#include "lib/fmt/boxargs/boxargs.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/boxargs/src/boxargs_check.h"
#include "lib/fmt/sha256/sha256.h"

_Static_assert((int)BOXARGS_DIGEST_BYTES == (int)SHA256_BYTES, "the digest is a SHA-256");

static void boxargs_put_word(core_buf_t *into, const char *word) {
    core_buf_put_str(into, core_str_from_cstr(word));
}

static void boxargs_put_number(core_buf_t *into, const char *word, uint64_t number) {
    boxargs_put_word(into, word);
    core_buf_put_char(into, ' ');
    core_buf_put_u64(into, number);
}

static void boxargs_put_text(core_buf_t *into, const char *text) {
    core_str_t bytes = core_str_from_cstr(text);
    core_buf_put_char(into, ' ');
    core_buf_put_u64(into, bytes.len);
    core_buf_put_char(into, ':');
    core_buf_put_str(into, bytes);
}

static void boxargs_put_limits(core_buf_t *into, const boxargs_limits *limits) {
    boxargs_put_number(into, "\ncpu_ms", limits->cpu_ms);
    boxargs_put_number(into, "\nwall_ms", limits->wall_ms);
    boxargs_put_number(into, "\nmemory_bytes", limits->memory_bytes);
    boxargs_put_number(into, "\nprocesses", limits->processes);
    boxargs_put_number(into, "\nopen_files", limits->open_files);
}

static void boxargs_put_mount(core_buf_t *into, const boxargs_mount *mount) {
    static const char *const words[] = {"\nread-only", "\nwritable", "\nmemory"};
    boxargs_put_number(into, words[mount->access - 1u], mount->size);
    boxargs_put_text(into, mount->to);
    boxargs_put_text(into, mount->from);
}

static void boxargs_put_box(core_buf_t *into, const boxargs *box, const boxargs_order *order) {
    boxargs_put_word(into, "box 1");
    boxargs_put_limits(into, &box->limits);
    boxargs_put_word(into, "\nwork");
    boxargs_put_text(into, box->work);
    for (uint32_t place = 0; place < box->mount_count; place++) {
        boxargs_put_mount(into, &box->mounts[order->mounts[place]]);
    }
    for (uint32_t place = 0; place < box->pair_count; place++) {
        const boxargs_pair *pair = &box->pairs[order->pairs[place]];
        boxargs_put_word(into, "\nvalue");
        boxargs_put_text(into, pair->name);
        boxargs_put_text(into, pair->value);
    }
    core_buf_put_char(into, '\n');
}

static boxargs_refusal boxargs_sum(const boxargs *box, const boxargs_order *order, char *store, uint8_t *digest) {
    core_buf_t into;
    if (!core_buf_init(&into, store, BOXARGS_STORE)) {
        return BOXARGS_TOO_LONG;
    }
    boxargs_put_box(&into, box, order);
    if (core_buf_overflow(&into)) {
        return BOXARGS_TOO_LONG;
    }
    return sha256_of(core_buf_cstr(&into), core_buf_len(&into), digest) ? BOXARGS_FINE : BOXARGS_NO_HASH;
}

boxargs_refusal boxargs_digest(const boxargs *box, char store[BOXARGS_STORE], uint8_t digest[BOXARGS_DIGEST_BYTES]) {
    boxargs_order order;
    boxargs_refusal refusal = boxargs_check(box, &order);
    refusal = refusal == BOXARGS_FINE ? boxargs_sum(box, &order, store, digest) : refusal;
    if (refusal != BOXARGS_FINE) {
        memset(digest, 0, BOXARGS_DIGEST_BYTES);
    }
    return refusal;
}

#include "tools/eventcopy/src/ec_internal.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

typedef struct ec_batch_item {
    char name[EC_HEX_BYTES];
    unsigned char *data;
    size_t len;
} ec_batch_item;

typedef struct ec_range {
    uint32_t start;
    uint32_t end;
} ec_range;

enum { EC_MAX_BATCH = 64, EC_BLOB_ARENA = 2097152 };

static char json_out[EC_JSON_ROOM];
static unsigned char copy_chunk[EC_CHUNK];
static unsigned char scan_buf[EC_SCAN_PIECE];
static unsigned char blob_arena[EC_BLOB_ARENA];
static unsigned char join_buf[EC_BLOB_ARENA + 1024];
static ec_ask_msg req_state;
static ec_blob_list src_blobs;
static ec_batch_item batch[EC_MAX_BATCH];
static bool batch_held[EC_MAX_BATCH];
static uint8_t tail_digest[SHA256_BYTES];
static uint64_t g_held;
static uint64_t g_odd;
static uint32_t g_bcount;
static size_t g_used;

static bool check_beginning(const char *path, uint64_t size, const ec_ask_msg *req, sha256_steps *steps) {
    char hex[EC_HEX_BYTES];
    static uint8_t digest[SHA256_BYTES];
    if (size < req->have) return false;
    sha256_steps_begin(steps);
    int32_t desc = open(path, O_RDONLY);
    if (desc < 0) return false;
    bool read_ok = ec_hash_fd(desc, req->have, steps);
    (void)close(desc);
    sha256_steps save = *steps;
    if (!read_ok || !sha256_steps_end(&save, digest)) return false;
    ec_hex_of(digest, hex);
    return strcmp(hex, req->sum) == 0;
}

static bool send_simple_answer(const ec_options *opts, const char *word, const char *why) {
    core_buf_t buf;
    json_writer_t writer;
    if (!core_buf_init(&buf, json_out, sizeof json_out) || !json_w_init(&writer, &buf)) return false;
    json_w_begin_object(&writer);
    json_w_key(&writer, core_str_from_cstr("answer"));
    json_w_string(&writer, core_str_from_cstr(word));
    if (why != NULL) {
        json_w_key(&writer, core_str_from_cstr("why"));
        json_w_string(&writer, core_str_from_cstr(why));
    }
    json_w_end_object(&writer);
    return json_w_done(&writer) && ec_send_json(ec_out_fd(opts), &buf);
}

static bool copy_hash_bytes(int32_t src, int32_t dst, uint64_t count, sha256_steps *steps) {
    uint64_t left = count;
    while (left > 0u) {
        size_t ask = left < EC_CHUNK ? (size_t)left : EC_CHUNK;
        ssize_t got = read(src, copy_chunk, ask);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0 || !tk_write_all(dst, copy_chunk, (size_t)got)) return false;
        sha256_steps_add(steps, copy_chunk, (size_t)got);
        left -= (uint64_t)got;
    }
    return true;
}

static bool read_overlap(const char *path, uint64_t begin, size_t *front_out) {
    uint64_t start = begin > EC_SCAN_OVERLAP ? begin - EC_SCAN_OVERLAP : 0u;
    size_t front = (size_t)(begin - start);
    *front_out = front;
    if (front == 0u) return true;
    int32_t src = open(path, O_RDONLY);
    if (src < 0) return false;
    bool good = lseek(src, (off_t)start, SEEK_SET) == (off_t)start && tk_read_exact(src, scan_buf, front);
    (void)close(src);
    return good;
}

static bool clean_tail(const ec_options *opts, const char *path, uint64_t begin, int32_t tail_fd) {
    size_t front = 0u;
    if (opts->scan_count == 0u) return true;
    if (!read_overlap(path, begin, &front) || lseek(tail_fd, 0, SEEK_SET) != 0) return false;
    for (;;) {
        ssize_t got = read(tail_fd, scan_buf + front, EC_SCAN_PIECE - EC_SCAN_OVERLAP);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) return got == 0;
        size_t total = front + (size_t)got;
        if (!ec_scan_buffer(opts, scan_buf, total)) return false;
        front = total > EC_SCAN_OVERLAP ? EC_SCAN_OVERLAP : total;
        memmove(scan_buf, scan_buf + total - front, front);
    }
}

static bool copy_pair_for_proof(const char *ev_path, int32_t tail_fd, const char *ev_copy) {
    int32_t src = open(ev_path, O_RDONLY);
    int32_t dst = open(ev_copy, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    bool good = src >= 0 && dst >= 0 && tk_copy_fd(src, dst, req_state.have, true) &&
                lseek(tail_fd, 0, SEEK_SET) == 0 && tk_copy_fd(tail_fd, dst, 0u, false);
    if (src >= 0) (void)close(src);
    if (dst >= 0) (void)close(dst);
    return good;
}

static void prove_tail(const ec_options *opts, const char *ev_path, int32_t tail_fd, ec_proof *proof) {
    static char dir[EC_PATH_ROOM];
    static char ev_copy[EC_PATH_ROOM];
    memset(proof, 0, sizeof *proof);
    if (opts->prove == NULL || opts->prove[0] == '\0' || !ec_make_temp_dir(opts->room, dir, sizeof dir)) return;
    (void)tk_join_path(dir, "events.raw", ev_copy, sizeof ev_copy);
    if (copy_pair_for_proof(ev_path, tail_fd, ev_copy)) (void)ec_run_prove(opts->prove, dir, proof);
    ec_remove_run_dir(dir, opts->quiet_stderr);
}

static bool send_more_header(const ec_options *opts, uint64_t size, const char *sum, const ec_proof *proof) {
    static char prog_hex[EC_HEX_BYTES];
    static char pbuf[256];
    (void)ec_program_digest(opts->prove, prog_hex);
    if (proof->valid) {
        (void)snprintf(pbuf, sizeof pbuf,
                       "{\"records\":%llu,\"torn\":%llu,\"skipped\":%llu,\"digest\":\"%s\"}",
                       (unsigned long long)proof->records, (unsigned long long)proof->torn,
                       (unsigned long long)proof->skipped, proof->digest);
    } else {
        (void)snprintf(pbuf, sizeof pbuf, "null");
    }
    int32_t len = snprintf(json_out, sizeof json_out,
                           "{\"answer\":\"more\",\"size\":%llu,\"sum\":\"%s\",\"proof\":%s,\"program\":\"%s\"}\n",
                           (unsigned long long)size, sum, pbuf, prog_hex);
    return len > 0 && (size_t)len < sizeof json_out && tk_write_all(ec_out_fd(opts), json_out, (size_t)len);
}

static bool clean_long_blob(const ec_options *opts, const unsigned char *data, size_t len) {
    if (opts->scan_count == 0u || len == 0u) return true;
    size_t step = EC_SCAN_PIECE - EC_SCAN_OVERLAP;
    for (size_t pos = 0; pos < len; pos += step) {
        size_t take = len - pos < EC_SCAN_PIECE ? len - pos : EC_SCAN_PIECE;
        if (!ec_scan_buffer(opts, data + pos, take)) return false;
        if (pos + take >= len) break;
    }
    return true;
}

static size_t pack_batch_range(ec_range cur) {
    size_t used = 0;
    for (uint32_t idx = cur.start; idx < cur.end; idx++) {
        if (idx > cur.start) join_buf[used++] = '\n';
        memcpy(join_buf + used, batch[idx].data, batch[idx].len);
        used += batch[idx].len;
    }
    return used;
}

static void scan_batch_iterative(const ec_options *opts, uint32_t count) {
    static ec_range stack[64];
    for (uint32_t idx = 0; idx < count; idx++) batch_held[idx] = false;
    uint32_t top = 0;
    stack[top++] = (ec_range){0u, count};
    while (top > 0u) {
        ec_range cur = stack[--top];
        if (clean_long_blob(opts, join_buf, pack_batch_range(cur))) continue;
        if (cur.end - cur.start == 1u) {
            batch_held[cur.start] = true;
            continue;
        }
        uint32_t mid = cur.start + (cur.end - cur.start) / 2u;
        stack[top++] = (ec_range){mid, cur.end};
        stack[top++] = (ec_range){cur.start, mid};
    }
}

static bool send_blob_header(const ec_options *opts, const char *name, uint64_t size) {
    int32_t len = snprintf(json_out, sizeof json_out, "{\"blob\":\"%s\",\"size\":%llu}\n", name, (unsigned long long)size);
    return len > 0 && (size_t)len < sizeof json_out && tk_write_all(ec_out_fd(opts), json_out, (size_t)len);
}

static bool emit_batch(const ec_options *opts) {
    if (g_bcount == 0u) return true;
    scan_batch_iterative(opts, g_bcount);
    for (uint32_t idx = 0; idx < g_bcount; idx++) {
        if (batch_held[idx]) g_held++;
        else if (!send_blob_header(opts, batch[idx].name, batch[idx].len) ||
                 !tk_write_all(ec_out_fd(opts), batch[idx].data, batch[idx].len)) return false;
    }
    g_bcount = 0u;
    g_used = 0u;
    return true;
}

static int32_t scan_large_fd(const ec_options *opts, int32_t desc, uint64_t size) {
    if (opts->scan_count == 0u) return 0;
    size_t step = EC_SCAN_PIECE - EC_SCAN_OVERLAP;
    for (uint64_t pos = 0; pos < size; pos += step) {
        size_t take = size - pos < EC_SCAN_PIECE ? (size_t)(size - pos) : EC_SCAN_PIECE;
        if (lseek(desc, (off_t)pos, SEEK_SET) != (off_t)pos || !tk_read_exact(desc, scan_buf, take)) return -1;
        if (!ec_scan_buffer(opts, scan_buf, take)) return 1;
        if (pos + take >= size) break;
    }
    return 0;
}

static bool emit_large_blob(const ec_options *opts, const char *path, const char *name, uint64_t size) {
    static char hex[EC_HEX_BYTES];
    static uint8_t digest[SHA256_BYTES];
    int32_t desc = (size <= EC_BLOB_MOST && ec_hash_prefix(path, size, digest)) ? open(path, O_RDONLY) : -1;
    ec_hex_of(digest, hex);
    if (desc < 0 || strcmp(hex, name) != 0) {
        if (desc >= 0) (void)close(desc);
        g_odd++;
        return true;
    }
    int32_t scan_rc = scan_large_fd(opts, desc, size);
    bool good = true;
    if (scan_rc < 0) g_odd++;
    else if (scan_rc > 0) g_held++;
    else good = send_blob_header(opts, name, size) && lseek(desc, 0, SEEK_SET) == 0 && tk_copy_fd(desc, ec_out_fd(opts), size, true);
    (void)close(desc);
    return good;
}

static bool read_blob_verified(const char *path, const char *name, uint64_t size, unsigned char *dst) {
    static char hex[EC_HEX_BYTES];
    static uint8_t digest[SHA256_BYTES];
    if (size > EC_BLOB_MOST || size > sizeof blob_arena - g_used) return false;
    int32_t desc = open(path, O_RDONLY);
    if (desc < 0) return false;
    bool good = tk_read_exact(desc, dst, (size_t)size);
    (void)close(desc);
    if (!good || !sha256_of(dst, (size_t)size, digest)) return false;
    ec_hex_of(digest, hex);
    return strcmp(hex, name) == 0;
}

static bool queue_one_blob(const ec_options *opts, const char *dir, const char *name) {
    static char full[EC_PATH_ROOM];
    uint64_t size = 0;
    if (!tk_join_path(dir, name, full, sizeof full) || !tk_file_size(full, &size)) {
        g_odd++;
        return true;
    }
    if (size >= EC_SCAN_PIECE) return emit_batch(opts) && emit_large_blob(opts, full, name, size);
    if ((g_bcount >= EC_MAX_BATCH || (g_bcount > 0u && g_used + size + 1u >= EC_SCAN_PIECE)) && !emit_batch(opts)) return false;
    if (!read_blob_verified(full, name, size, blob_arena + g_used)) {
        g_odd++;
        return true;
    }
    memcpy(batch[g_bcount].name, name, EC_HEX_BYTES);
    batch[g_bcount].data = blob_arena + g_used;
    batch[g_bcount++].len = (size_t)size;
    g_used += (size_t)size;
    return true;
}

static bool give_blobs(ec_options *opts, const char *dir, const ec_blob_list *known) {
    char hex[EC_HEX_BYTES];
    g_held = 0u;
    g_odd = 0u;
    g_bcount = 0u;
    g_used = 0u;
    if (ec_list_blobs(dir, &src_blobs, opts->error) < 0) return false;
    for (uint32_t idx = 0; idx < src_blobs.count; idx++) {
        if (ec_blob_contains(known, src_blobs.ids[idx])) continue;
        ec_hex_of(src_blobs.ids[idx], hex);
        if (!queue_one_blob(opts, dir, hex)) return false;
    }
    if (!emit_batch(opts)) return false;
    int32_t len = snprintf(json_out, sizeof json_out, "{\"end\":true,\"there\":%u,\"held\":%llu,\"odd\":%llu}\n",
                           src_blobs.count, (unsigned long long)g_held, (unsigned long long)g_odd);
    return len > 0 && (size_t)len < sizeof json_out && tk_write_all(ec_out_fd(opts), json_out, (size_t)len);
}

static bool negotiate_give(ec_options *opts, const char *ev_path, uint64_t *size_out, sha256_steps *steps) {
    if (!ec_read_ask(ec_in_fd(opts), &req_state, opts->error) || !tk_file_size(ev_path, size_out)) return false;
    if (check_beginning(ev_path, *size_out, &req_state, steps)) return true;
    return send_simple_answer(opts, "other", NULL) && ec_read_ask(ec_in_fd(opts), &req_state, opts->error) &&
           check_beginning(ev_path, *size_out, &req_state, steps);
}

static bool finish_give(ec_options *opts, const char *ev_path, uint64_t size, int32_t tail_fd) {
    static char blobs_dir[EC_PATH_ROOM];
    static char sum_hex[EC_HEX_BYTES];
    static ec_proof proof;
    if (!clean_tail(opts, ev_path, req_state.have, tail_fd)) {
        (void)send_simple_answer(opts, "no", "the scan finds a secret in the event file");
        return false;
    }
    prove_tail(opts, ev_path, tail_fd, &proof);
    ec_hex_of(tail_digest, sum_hex);
    (void)tk_join_path(opts->folder, "blobs", blobs_dir, sizeof blobs_dir);
    return send_more_header(opts, size, sum_hex, &proof) && lseek(tail_fd, 0, SEEK_SET) == 0 &&
           tk_copy_fd(tail_fd, ec_out_fd(opts), 0u, false) && give_blobs(opts, blobs_dir, &req_state.blobs);
}

static bool run_give_tail(ec_options *opts, const char *ev_path, uint64_t size, sha256_steps *steps) {
    static char tail_path[EC_PATH_ROOM];
    static uint8_t digest[SHA256_BYTES];
    int32_t tail_fd = ec_open_temp_in(opts->room, tail_path, sizeof tail_path);
    if (tail_fd < 0) return false;
    (void)unlink(tail_path);
    int32_t src = open(ev_path, O_RDONLY);
    bool good = src >= 0 && lseek(src, (off_t)req_state.have, SEEK_SET) == (off_t)req_state.have &&
                copy_hash_bytes(src, tail_fd, size - req_state.have, steps) && sha256_steps_end(steps, digest);
    if (src >= 0) (void)close(src);
    if (good) {
        memcpy(tail_digest, digest, sizeof tail_digest);
        good = finish_give(opts, ev_path, size, tail_fd);
    }
    (void)close(tail_fd);
    return good;
}

int32_t ec_cmd_give(ec_options *opts) {
    static char ev_path[EC_PATH_ROOM];
    static sha256_steps steps;
    uint64_t size = 0;
    ec_reset_reader();
    (void)tk_join_path(opts->folder, "events.raw", ev_path, sizeof ev_path);
    ec_clear_room(opts);
    void (*saved)(int) = signal(SIGPIPE, SIG_IGN);
    bool good = negotiate_give(opts, ev_path, &size, &steps) && run_give_tail(opts, ev_path, size, &steps);
    if (!good && !opts->quiet_stderr && opts->error[0] != '\0') (void)fprintf(stderr, "eventcopy: give: %s\n", opts->error);
    if (saved != SIG_ERR) (void)signal(SIGPIPE, saved);
    return good ? EC_DONE : EC_FAILED;
}

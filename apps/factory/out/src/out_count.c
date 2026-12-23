#include <asm/fcntl.h>
#include <errno.h>
#include <string.h>

#include "apps/factory/out/factory_out.h"
#include "lib/io/posix_proc/posix_proc.h"

typedef struct fout_span_t {
    const char *ptr;
    size_t len;
} fout_span_t;

typedef struct fout_writer_t {
    char *buf;
    size_t cap;
    size_t used;
    bool overflow;
} fout_writer_t;

static unsigned char fout_log_chunk[FOUT_LOG_CHUNK];

static bool fout_span_eq(fout_span_t span, const char *word) {
    size_t wlen = strlen(word);
    return span.len == wlen && memcmp(span.ptr, word, wlen) == 0;
}

static size_t fout_split_tokens(const char *line, size_t len, fout_span_t out[6]) {
    size_t count = 0;
    size_t pos = 0;
    while (pos <= len && count < 6u) {
        size_t start = pos;
        while (pos < len && line[pos] != ' ') {
            pos++;
        }
        if (pos == start) {
            return 0u;
        }
        out[count] = (fout_span_t){line + start, pos - start};
        count += 1u;
        if (pos == len) {
            break;
        }
        pos++;
    }
    return count;
}

static bool fout_pair_match(const fout_pair_t *pair, fout_span_t name, fout_span_t reason) {
    return fout_span_eq(name, pair->name) && fout_span_eq(reason, pair->reason);
}

static void fout_pair_copy(char *dst, fout_span_t src) {
    size_t take = src.len < FOUT_TOKEN_MAX - 1u ? src.len : FOUT_TOKEN_MAX - 1u;
    memcpy(dst, src.ptr, take);
    dst[take] = '\0';
}

static void fout_pair_add(fout_summary_t *summary, fout_span_t name, fout_span_t reason) {
    for (uint32_t idx = 0; idx < summary->pair_count; idx++) {
        if (fout_pair_match(&summary->pairs[idx], name, reason)) {
            summary->pairs[idx].count++;
            return;
        }
    }
    if (summary->pair_count >= FOUT_MAX_PAIRS) {
        summary->more++;
        return;
    }
    fout_pair_t *slot = &summary->pairs[summary->pair_count];
    summary->pair_count += 1u;
    fout_pair_copy(slot->name, name);
    fout_pair_copy(slot->reason, reason);
    slot->count = 1u;
}

static void fout_apply_tokens(fout_summary_t *summary, size_t len) {
    fout_span_t tokens[6];
    size_t count = fout_split_tokens(summary->line_buf, len, tokens);
    if (count == 4u && fout_span_eq(tokens[3], "allowed")) {
        summary->allowed++;
        return;
    }
    if (count == 5u && fout_span_eq(tokens[3], "refused") && !fout_span_eq(tokens[4], "no-request")) {
        summary->refused++;
        fout_pair_add(summary, tokens[1], tokens[4]);
    }
}

static void fout_commit_line(fout_summary_t *summary) {
    bool bad = summary->line_bad;
    size_t len = summary->line_len;
    summary->line_bad = false;
    summary->line_len = 0u;
    if (bad) {
        summary->unreadable++;
        return;
    }
    if (len > 0u) {
        fout_apply_tokens(summary, len);
    }
}

void fout_count_reset(fout_summary_t *summary) {
    memset(summary, 0, sizeof *summary);
}

static void fout_feed_byte(fout_summary_t *summary, unsigned char byte) {
    if (byte == '\n') {
        fout_commit_line(summary);
        return;
    }
    if (byte < FOUT_BYTE_MIN || byte > FOUT_BYTE_MAX) {
        summary->line_bad = true;
        return;
    }
    if (summary->line_len >= FOUT_LINE_MAX) {
        summary->line_bad = true;
        return;
    }
    summary->line_buf[summary->line_len] = (char)byte;
    summary->line_len += 1u;
}

void fout_count_feed(fout_summary_t *summary, const unsigned char *data, size_t len) {
    for (size_t idx = 0; idx < len; idx++) {
        fout_feed_byte(summary, data[idx]);
    }
}

void fout_count_finish(fout_summary_t *summary) {
    if (summary->line_len > 0u || summary->line_bad) {
        fout_commit_line(summary);
    }
}

static void fout_put_bytes(fout_writer_t *writer, const char *src, size_t len) {
    if (writer->overflow || writer->used + len >= writer->cap) {
        writer->overflow = true;
        return;
    }
    memcpy(writer->buf + writer->used, src, len);
    writer->used += len;
}

static void fout_put_cstr(fout_writer_t *writer, const char *text) {
    fout_put_bytes(writer, text, strlen(text));
}

static void fout_put_u64(fout_writer_t *writer, uint64_t val) {
    static const char digit_chars[] = "0123456789";
    char digits[24];
    size_t pos = sizeof digits;
    do {
        pos--;
        digits[pos] = digit_chars[val % 10u];
        val /= 10u;
    } while (val > 0u);
    fout_put_bytes(writer, digits + pos, sizeof digits - pos);
}

static void fout_format_pair(fout_writer_t *writer, const fout_pair_t *pair) {
    fout_put_cstr(writer, "network: refused ");
    fout_put_cstr(writer, pair->name);
    fout_put_cstr(writer, " ");
    fout_put_u64(writer, pair->count);
    fout_put_cstr(writer, " ");
    fout_put_cstr(writer, pair->reason);
    fout_put_cstr(writer, "\n");
}

static void fout_format_counts(fout_writer_t *writer, const fout_summary_t *summary) {
    fout_put_cstr(writer, "network: ");
    fout_put_u64(writer, summary->allowed);
    fout_put_cstr(writer, " let through, ");
    fout_put_u64(writer, summary->refused);
    fout_put_cstr(writer, " refused, ");
    fout_put_u64(writer, summary->busy);
    fout_put_cstr(writer, " busy\n");
}

static void fout_format_tail(fout_writer_t *writer, const fout_summary_t *summary) {
    if (summary->more > 0u) {
        fout_put_cstr(writer, "network: refused ");
        fout_put_u64(writer, summary->more);
        fout_put_cstr(writer, " more\n");
    }
    if (summary->unreadable > 0u) {
        fout_put_cstr(writer, "network: ");
        fout_put_u64(writer, summary->unreadable);
        fout_put_cstr(writer, " lines not readable\n");
    }
    if (summary->over > 0u) {
        fout_put_cstr(writer, "network: ");
        fout_put_u64(writer, summary->over);
        fout_put_cstr(writer, " refused, the run had used all its requests\n");
    }
    if (summary->log_partial) {
        fout_put_cstr(writer, "network: the log was not read to its end\n");
    }
}

static void fout_format_body(fout_writer_t *writer, const fout_summary_t *summary) {
    fout_format_counts(writer, summary);
    for (uint32_t idx = 0; idx < summary->pair_count; idx++) {
        fout_format_pair(writer, &summary->pairs[idx]);
    }
    fout_format_tail(writer, summary);
}

size_t fout_count_format(const fout_summary_t *summary, char *out, size_t cap) {
    if (summary == NULL || out == NULL || cap == 0u) {
        return 0u;
    }
    fout_writer_t writer = {out, cap, 0u, false};
    if (summary->no_log_file && summary->busy == 0u && summary->over == 0u) {
        fout_put_cstr(&writer, "network: no connection was asked for\n");
    } else {
        fout_format_body(&writer, summary);
    }
    if (writer.overflow) {
        out[0] = '\0';
        return 0u;
    }
    out[writer.used] = '\0';
    return writer.used;
}

static int64_t fout_open_log(const pproc_sys_t *proc, void *proc_ctx, const char *path) {
    int64_t res;
    do {
        res = proc->open(proc_ctx, path, O_RDONLY | O_CLOEXEC, 0);
    } while (res == -(int64_t)EINTR);
    return res;
}

static void fout_stream_log(const pproc_sys_t *proc, void *proc_ctx, int32_t desc, fout_summary_t *summary) {
    size_t total = 0u;
    while (total < FOUT_LOG_MAX_BYTES) {
        size_t want = FOUT_LOG_MAX_BYTES - total;
        size_t ask = want < sizeof fout_log_chunk ? want : sizeof fout_log_chunk;
        int64_t got = proc->read(proc_ctx, desc, fout_log_chunk, ask);
        if (got == -(int64_t)EINTR) {
            continue;
        }
        if (got <= 0) {
            summary->log_partial = got < 0;
            return;
        }
        fout_count_feed(summary, fout_log_chunk, (size_t)got);
        total += (size_t)got;
    }
    summary->log_partial = true;
}

void fout_count_read_file(const pproc_sys_t *proc, void *proc_ctx, const char *path, fout_summary_t *summary) {
    uint64_t saved_busy = summary->busy;
    uint64_t saved_over = summary->over;
    fout_count_reset(summary);
    summary->busy = saved_busy;
    summary->over = saved_over;
    int64_t desc = fout_open_log(proc, proc_ctx, path);
    int32_t desc32 = 0;
    if (!pproc_int32_of(desc, &desc32) || desc32 < 0) {
        summary->no_log_file = desc == -(int64_t)ENOENT;
        summary->log_partial = !summary->no_log_file;
        return;
    }
    fout_stream_log(proc, proc_ctx, desc32, summary);
    fout_count_finish(summary);
    (void)proc->close(proc_ctx, desc);
}

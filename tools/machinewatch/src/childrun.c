#include "tools/machinewatch/childrun.h"
#include "tools/machinewatch/timerkit.h"

#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/io/posix_proc/posix_proc.h"

extern char **environ;

enum { CHILDRUN_ERR_ROOM = 65536, CHILDRUN_LINE_ROOM = 4096, CHILDRUN_PIPE_BUF = 4096, CHILDRUN_STEP_MS = 2 };

typedef struct childrun_buf {
    char *data;
    size_t cap;
    size_t len;
} childrun_buf;

typedef struct childrun_pipe_buf {
    unsigned char data[CHILDRUN_PIPE_BUF];
    size_t start;
    size_t end;
    bool src_eof;
    bool dst_closed;
} childrun_pipe_buf;

typedef struct childrun_pump_ctx {
    pproc_t giver;
    pproc_t taker;
    bool giver_up;
    bool taker_up;
    childrun_pipe_buf to_take;
    childrun_pipe_buf to_give;
} childrun_pump_ctx;

typedef struct childrun_err_tail {
    char cur[CHILDRUN_LINE_ROOM];
    char last[CHILDRUN_LINE_ROOM];
    size_t cur_pos;
    size_t cur_len;
    size_t last_len;
    bool cur_nonws;
    bool overflow;
} childrun_err_tail;

static char err_capture[CHILDRUN_ERR_ROOM];
static childrun_err_tail err_tail;
static char exe_buf[CHILDRUN_PATH_ROOM];
static char cwd_buf[CHILDRUN_PATH_ROOM];
static unsigned char read_chunk[256];

static uint64_t read_now_ms(childrun_clock_fn clock_fn, void *ctx, posix_clock_t *clk) {
    return clock_fn != NULL ? clock_fn(ctx) : posix_clock_now_us(clk) / 1000u;
}

static uint64_t deadline_add(uint64_t start, uint64_t delta) {
    return delta > UINT64_MAX - start ? UINT64_MAX : start + delta;
}

static void save_err_line(void) {
    size_t cap = CHILDRUN_LINE_ROOM - 1u;
    if (!err_tail.cur_nonws) return;
    if (err_tail.cur_len < cap) {
        memcpy(err_tail.last, err_tail.cur, err_tail.cur_len);
    } else {
        size_t tail = cap - err_tail.cur_pos;
        memcpy(err_tail.last, err_tail.cur + err_tail.cur_pos, tail);
        if (err_tail.cur_pos > 0u) memcpy(err_tail.last + tail, err_tail.cur, err_tail.cur_pos);
    }
    err_tail.last[err_tail.cur_len] = '\0';
    err_tail.last_len = err_tail.cur_len;
}

static void feed_err_tail(const char *src, size_t got) {
    size_t cap = CHILDRUN_LINE_ROOM - 1u;
    for (size_t idx = 0; idx < got; idx++) {
        char byte = src[idx];
        if (byte == '\n' || byte == '\r') {
            save_err_line();
            err_tail.cur_pos = 0u;
            err_tail.cur_len = 0u;
            err_tail.cur_nonws = false;
            continue;
        }
        err_tail.cur[err_tail.cur_pos] = byte;
        err_tail.cur_pos = (err_tail.cur_pos + 1u) % cap;
        if (err_tail.cur_len < cap) err_tail.cur_len++;
        if (byte != ' ' && byte != '\t') err_tail.cur_nonws = true;
    }
}

static bool is_exec_file(const char *path) {
    struct stat info;
    return stat(path, &info) == 0 && S_ISREG(info.st_mode) && access(path, X_OK) == 0;
}

static bool join_dir_exe(const char *dir, size_t dlen, const char *name, char *out) {
    size_t nlen = strlen(name);
    size_t base = dlen == 0u ? 1u : dlen;
    if (base + 1u + nlen + 1u > CHILDRUN_PATH_ROOM) return false;
    if (dlen == 0u) out[0] = '.';
    else memcpy(out, dir, dlen);
    out[base] = '/';
    memcpy(out + base + 1u, name, nlen + 1u);
    return true;
}

static bool resolve_rel(const char *name, char *out, size_t cap) {
    size_t nlen = strlen(name);
    if (name[0] == '/') return nlen + 1u <= cap && memcpy(out, name, nlen + 1u) != NULL && is_exec_file(out);
    if (getcwd(cwd_buf, sizeof cwd_buf) == NULL) return false;
    return join_dir_exe(cwd_buf, strlen(cwd_buf), name, out) && is_exec_file(out);
}

static bool search_path_exe(const char *name, char *out) {
    const char *cur = getenv("PATH");
    while (cur != NULL && *cur != '\0') {
        const char *colon = strchr(cur, ':');
        size_t dlen = colon != NULL ? (size_t)(colon - cur) : strlen(cur);
        if (join_dir_exe(cur, dlen, name, out) && is_exec_file(out)) return true;
        cur = colon != NULL ? colon + 1 : NULL;
    }
    return false;
}

bool childrun_find_exe(const char *name, char *out, size_t cap) {
    if (name == NULL || name[0] == '\0' || cap < CHILDRUN_PATH_ROOM) return false;
    return strchr(name, '/') != NULL ? resolve_rel(name, out, cap) : search_path_exe(name, out);
}

static void append_bytes(childrun_buf *dst, const char *src, size_t got, bool track_tail) {
    if (track_tail) feed_err_tail(src, got);
    if (dst->data == NULL || dst->cap == 0u) return;
    size_t room = dst->cap > dst->len + 1u ? dst->cap - dst->len - 1u : 0u;
    size_t take = got < room ? got : room;
    if (track_tail && got > room) err_tail.overflow = true;
    if (take == 0u) return;
    memcpy(dst->data + dst->len, src, take);
    dst->len += take;
    dst->data[dst->len] = '\0';
}

static bool drain_stream(pproc_t *proc, pproc_stream_t stream, childrun_buf *dst) {
    bool did = false;
    for (;;) {
        size_t got = 0;
        if (pproc_read(proc, stream, (pproc_buffer_t){read_chunk, sizeof read_chunk}, &got) != PPROC_OK || got == 0u) return did;
        did = true;
        if (dst != NULL) append_bytes(dst, (const char *)read_chunk, got, stream == PPROC_STDERR);
        else (void)tk_write_all(STDERR_FILENO, read_chunk, got);
    }
}

static void kill_and_reap(pproc_t *proc, posix_clock_t *clk) {
    pproc_exit_t exited;
    pproc_kill_now(proc, posix_clock_now_us(clk) / 1000u);
    for (uint32_t step = 0; step < 500u && pproc_poll_exit(proc, &exited) != PPROC_OK; step++) {
        (void)poll(NULL, 0, CHILDRUN_STEP_MS);
    }
    pproc_drop(proc);
}

static bool finish_start(pproc_t *proc, pproc_rc_t status) {
    if (status == PPROC_OK) {
        while ((status = pproc_start_poll(proc)) == PPROC_AGAIN) (void)poll(NULL, 0, 1);
    }
    if (status != PPROC_OK && pproc_error(proc) != 0) errno = (int)pproc_error(proc);
    return status == PPROC_OK;
}

static bool start_proc(pproc_t *proc, char *const argv[], bool with_input) {
    if (argv == NULL || argv[0] == NULL || !childrun_find_exe(argv[0], exe_buf, sizeof exe_buf)) return false;
    int64_t cwd_fd = posix_fs_sys_libc.open_dir(NULL, ".");
    if (cwd_fd < 0 || !pproc_init_real(proc)) {
        if (cwd_fd >= 0) (void)posix_fs_sys_libc.close(NULL, (int32_t)cwd_fd);
        return false;
    }
    pproc_start_t spec = {exe_buf, argv, environ, (int32_t)cwd_fd, {0u, 0u, 0u}};
    pproc_rc_t status = with_input ? pproc_start_with_input(proc, &spec) : pproc_start(proc, &spec);
    (void)posix_fs_sys_libc.close(NULL, (int32_t)cwd_fd);
    return finish_start(proc, status);
}

static bool is_blank(const char *text, size_t len) {
    for (size_t idx = 0; idx < len; idx++) {
        if (!tk_is_ws(text[idx])) return false;
    }
    return true;
}

static void copy_err_out(const childrun_spec *spec, childrun_result *res, const char *src, size_t slen) {
    if (slen == 0u) return;
    size_t copy_len = slen < spec->out_cap - 1u ? slen : spec->out_cap - 1u;
    memcpy(spec->out, src, copy_len);
    spec->out[copy_len] = '\0';
    res->len = copy_len;
}

static void merge_stderr(const childrun_spec *spec, childrun_result *res, const childrun_buf *err_buf) {
    if (!spec->merge_err_if_blank || spec->out == NULL || spec->out_cap == 0u || !is_blank(spec->out, res->len)) return;
    save_err_line();
    if (spec->err_tail && err_tail.overflow && err_tail.last_len > 0u) {
        copy_err_out(spec, res, err_tail.last, err_tail.last_len);
    } else {
        copy_err_out(spec, res, err_capture, err_buf->len);
    }
}

static bool drain_both(pproc_t *proc, childrun_buf *out_buf, childrun_buf *err_buf) {
    bool did_out = drain_stream(proc, PPROC_STDOUT, out_buf);
    bool did_err = drain_stream(proc, PPROC_STDERR, err_buf);
    return did_out || did_err;
}

typedef struct childrun_wait_ctx {
    childrun_buf out_buf;
    childrun_buf err_buf;
    pproc_exit_t info;
} childrun_wait_ctx;

static childrun_result finish_wait(pproc_t *proc, const childrun_spec *spec, childrun_wait_ctx *wctx) {
    childrun_result res = {wctx->info.signal_number != 0 ? -wctx->info.signal_number : wctx->info.status, true, false, 0u};
    (void)drain_both(proc, &wctx->out_buf, &wctx->err_buf);
    pproc_drop(proc);
    res.len = wctx->out_buf.len;
    merge_stderr(spec, &res, &wctx->err_buf);
    return res;
}

static childrun_result wait_child(pproc_t *proc, const childrun_spec *spec, posix_clock_t *clk) {
    childrun_wait_ctx wctx;
    memset(&wctx, 0, sizeof wctx);
    wctx.out_buf = (childrun_buf){spec->quiet ? NULL : spec->out, spec->quiet ? 0u : spec->out_cap, 0u};
    wctx.err_buf = (childrun_buf){err_capture, sizeof err_capture, 0u};
    childrun_result res = {-1, true, false, 0u};
    uint64_t deadline = deadline_add(read_now_ms(spec->now_ms, spec->now_ctx, clk), spec->timeout_ms);
    err_capture[0] = '\0';
    memset(&err_tail, 0, sizeof err_tail);
    for (;;) {
        bool busy = drain_both(proc, &wctx.out_buf, &wctx.err_buf);
        if (pproc_poll_exit(proc, &wctx.info) == PPROC_OK) return finish_wait(proc, spec, &wctx);
        if (read_now_ms(spec->now_ms, spec->now_ctx, clk) >= deadline) {
            kill_and_reap(proc, clk);
            res.timed_out = true;
            return res;
        }
        if (!busy) (void)poll(NULL, 0, CHILDRUN_STEP_MS);
    }
}

childrun_result childrun_run(const childrun_spec *spec) {
    childrun_result res = {-1, false, false, 0};
    posix_clock_t clk;
    pproc_t proc;
    if (spec->out != NULL && spec->out_cap > 0u) spec->out[0] = '\0';
    if (!posix_clock_init_real(&clk)) return res;
    errno = 0;
    if (start_proc(&proc, spec->argv, false)) return wait_child(&proc, spec, &clk);
    if (spec->out != NULL && spec->out_cap > 0u) {
        (void)snprintf(spec->out, spec->out_cap, "does not start: %s", strerror(errno == 0 ? ENOENT : errno));
        res.len = strlen(spec->out);
    }
    return res;
}

static bool pump_read_side(pproc_t *src, childrun_pipe_buf *pipe_buf) {
    if (pipe_buf->src_eof || pipe_buf->end >= sizeof pipe_buf->data) return false;
    size_t got = 0;
    pproc_rc_t status = pproc_read(src, PPROC_STDOUT, (pproc_buffer_t){pipe_buf->data + pipe_buf->end, sizeof pipe_buf->data - pipe_buf->end}, &got);
    if (status == PPROC_OK && got == 0u) pipe_buf->src_eof = true;
    if (status != PPROC_OK || got == 0u) return false;
    pipe_buf->end += got;
    return true;
}

static bool pump_write_side(pproc_t *dst, childrun_pipe_buf *pipe_buf) {
    if (pipe_buf->dst_closed || pipe_buf->start >= pipe_buf->end) return false;
    size_t put = 0;
    pproc_rc_t status = pproc_write(dst, (pproc_piece_t){pipe_buf->data + pipe_buf->start, pipe_buf->end - pipe_buf->start}, &put);
    if (status == PPROC_ERR) {
        pipe_buf->dst_closed = true;
        pipe_buf->start = pipe_buf->end;
        pproc_drop_input(dst);
        return false;
    }
    if (status != PPROC_OK || put == 0u) return false;
    pipe_buf->start += put;
    if (pipe_buf->start == pipe_buf->end) {
        pipe_buf->start = 0u;
        pipe_buf->end = 0u;
    }
    return true;
}

static bool pump_dir(pproc_t *src, pproc_t *dst, childrun_pipe_buf *pipe_buf) {
    bool did_read = pump_read_side(src, pipe_buf);
    bool did_write = pump_write_side(dst, pipe_buf);
    if (pipe_buf->src_eof && pipe_buf->start == pipe_buf->end && !pipe_buf->dst_closed) {
        pipe_buf->dst_closed = true;
        pproc_drop_input(dst);
    }
    return did_read || did_write;
}

static bool pump_step(childrun_pump_ctx *ctx) {
    bool did = false;
    if (ctx->giver_up && ctx->taker_up) {
        bool first = pump_dir(&ctx->giver, &ctx->taker, &ctx->to_take);
        bool second = pump_dir(&ctx->taker, &ctx->giver, &ctx->to_give);
        did = first || second;
    } else if (ctx->taker_up) {
        pproc_drop_input(&ctx->taker);
    }
    if (ctx->giver_up && drain_stream(&ctx->giver, PPROC_STDERR, NULL)) did = true;
    if (ctx->taker_up && drain_stream(&ctx->taker, PPROC_STDERR, NULL)) did = true;
    return did;
}

static int32_t pump_loop(childrun_pump_ctx *ctx, childrun_pair *pair, posix_clock_t *clk) {
    pproc_exit_t info;
    uint64_t deadline = deadline_add(read_now_ms(pair->now_ms, pair->now_ctx, clk), pair->timeout_ms);
    for (;;) {
        if (pair->stop_sig != NULL && *pair->stop_sig != 0) return 128 + (int32_t)*pair->stop_sig;
        bool busy = pump_step(ctx);
        if (pproc_poll_exit(&ctx->taker, &info) == PPROC_OK) return info.signal_number != 0 ? 1 : info.status;
        if (read_now_ms(pair->now_ms, pair->now_ctx, clk) >= deadline) {
            pair->timed_out = true;
            return 1;
        }
        if (!busy) (void)poll(NULL, 0, 1);
    }
}

int32_t childrun_pump(childrun_pair *pair) {
    static childrun_pump_ctx ctx;
    posix_clock_t clk;
    memset(&ctx, 0, sizeof ctx);
    if (!posix_clock_init_real(&clk)) return 1;
    void (*saved)(int) = signal(SIGPIPE, SIG_IGN);
    ctx.giver_up = start_proc(&ctx.giver, pair->give_argv, true);
    ctx.taker_up = start_proc(&ctx.taker, pair->take_argv, true);
    int32_t code = ctx.taker_up ? pump_loop(&ctx, pair, &clk) : 1;
    if (ctx.giver_up) (void)drain_stream(&ctx.giver, PPROC_STDERR, NULL);
    if (ctx.taker_up) (void)drain_stream(&ctx.taker, PPROC_STDERR, NULL);
    if (ctx.taker_up) kill_and_reap(&ctx.taker, &clk);
    if (ctx.giver_up) kill_and_reap(&ctx.giver, &clk);
    if (saved != SIG_ERR) (void)signal(SIGPIPE, saved);
    return code;
}

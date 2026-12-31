#include "tools/quietpush/quietpush.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "lib/io/posix_clock/posix_clock.h"
extern int fseeko(FILE *stream, off_t offset, int whence);
extern int fsync(int descriptor);
extern int fileno(FILE *stream);
enum { QP_DIR_MODE = 0700, QP_UMASK = 0077, QP_ARGC = 3, QP_US_PER_S = 1000000, QP_GONE_MIN = 404, QP_GONE_ALT = 410 };
static int32_t fail_msg(const char *msg) { (void)fprintf(stderr, "quietpush: %s\n", msg); return QP_USAGE; }
static int32_t fail_sys(const char *what, int32_t err) { (void)fprintf(stderr, "quietpush: %s: %s\n", what, strerror(err)); return QP_USAGE; }
static int32_t err_or_io(void) { return errno != 0 ? errno : EIO; }
static bool fmt_ok(int32_t len, size_t cap) { return len > 0 && (size_t)len < cap; }
static bool join_path(char out[QP_PATH_BYTES], const char *base, const char *name) {
    return fmt_ok(snprintf(out, QP_PATH_BYTES, "%s/%s", base, name), QP_PATH_BYTES);
}
static bool phone_path(qp_state *state, const char *name) {
    return fmt_ok(snprintf(state->aux_buf, QP_PATH_BYTES, "%s/phones/%s", state->settings.home, name), QP_PATH_BYTES);
}
static bool expand_tilde(char field[QP_PATH_BYTES], const char *home_env, char scratch[QP_PATH_BYTES]) {
    if (home_env == NULL || field[0] != '~' || (field[1] != '/' && field[1] != '\0')) return true;
    int32_t len = snprintf(scratch, QP_PATH_BYTES, "%s%s", home_env, field + 1);
    if (!fmt_ok(len, QP_PATH_BYTES)) return false;
    memcpy(field, scratch, (size_t)len + 1); return true;
}
static bool mkdir_parents(const char *path, char work[QP_PATH_BYTES]) {
    size_t len = strlen(path), pos;
    if (len == 0 || len >= QP_PATH_BYTES) return false;
    memcpy(work, path, len + 1);
    for (pos = 1; pos <= len; pos += 1) {
        if (work[pos] != '/' && work[pos] != '\0') continue;
        char saved = work[pos]; work[pos] = '\0';
        if (mkdir(work, QP_DIR_MODE) != 0 && errno != EEXIST) return false;
        work[pos] = saved;
    }
    return true;
}
static int32_t close_checked(FILE *stream, bool good) {
    int32_t err = good ? 0 : err_or_io();
    if (fclose(stream) != 0 && err == 0) err = err_or_io();
    return err;
}
static int64_t read_file_all(const char *path, char *out, size_t cap) {
    struct stat info;
    if (stat(path, &info) != 0) return -(int64_t)errno;
    if (!S_ISREG(info.st_mode)) return S_ISDIR(info.st_mode) ? -EISDIR : -EINVAL;
    FILE *stream = fopen(path, "rb");
    if (stream == NULL) return -(int64_t)errno;
    size_t used = fread(out, 1, cap, stream);
    int32_t err = close_checked(stream, ferror(stream) == 0);
    return err != 0 ? -(int64_t)err : (used >= cap ? -EFBIG : (int64_t)used);
}
static int32_t read_number(qp_state *state, const char *name, int64_t *out) {
    if (!join_path(state->path_buf, state->settings.home, name)) return ENAMETOOLONG;
    int64_t len = read_file_all(state->path_buf, state->json_buf, QP_REASON_BYTES);
    return len < 0 ? (int32_t)-len : (qp_parse_number((core_str_t){state->json_buf, (size_t)len}, out) ? 0 : -1);
}
static int32_t write_replace(qp_state *state, const char *name, const char *data, size_t len) {
    if (!join_path(state->aux_buf, state->settings.home, name)) return ENAMETOOLONG;
    if (!fmt_ok(snprintf(state->path_buf, QP_PATH_BYTES, "%s.next", state->aux_buf), QP_PATH_BYTES)) return ENAMETOOLONG;
    errno = 0;
    FILE *stream = fopen(state->path_buf, "wb");
    bool ok_io = stream != NULL && fwrite(data, 1, len, stream) == len && fflush(stream) == 0 && fsync(fileno(stream)) == 0;
    int32_t err = stream == NULL ? err_or_io() : close_checked(stream, ok_io);
    if (err == 0 && rename(state->path_buf, state->aux_buf) != 0) err = err_or_io();
    if (err != 0) (void)unlink(state->path_buf);
    return err;
}
static int32_t write_over(int32_t descriptor, const char digits[QP_NUM_TEXT_BYTES + 2], bool *done) {
    struct stat info;
    errno = 0;
    *done = fstat(descriptor, &info) != 0 || (S_ISREG(info.st_mode) && info.st_size == QP_NUM_TEXT_BYTES);
    bool good = !*done || (write(descriptor, digits, QP_NUM_TEXT_BYTES) == QP_NUM_TEXT_BYTES && fsync(descriptor) == 0);
    int32_t err = good ? 0 : err_or_io();
    if (close(descriptor) != 0 && err == 0) err = err_or_io();
    return err;
}
static bool write_number(qp_state *state, const char *name, int64_t value) {
    char digits[QP_NUM_TEXT_BYTES + 2];
    if (snprintf(digits, sizeof digits, "%020lld", (long long)value) != QP_NUM_TEXT_BYTES ||
        !join_path(state->aux_buf, state->settings.home, name)) return fail_msg("state path is too long") == QP_DONE;
    int32_t descriptor = open(state->aux_buf, O_WRONLY | O_NONBLOCK);
    if (descriptor < 0 && errno != ENOENT) return fail_sys(name, err_or_io()) == QP_DONE;
    bool done = false;
    int32_t err = descriptor < 0 ? 0 : write_over(descriptor, digits, &done);
    if (err == 0 && !done) err = write_replace(state, name, digits, QP_NUM_TEXT_BYTES);
    return err == 0 || fail_sys(name, err) == QP_DONE;
}
static bool add_reason(qp_reason_list *list, const char *text) {
    uint32_t idx;
    for (idx = 0; idx < list->count; idx += 1) { if (strcmp(list->items[idx], text) == 0) return false; }
    if (list->count >= QP_MAX_REASONS) return false;
    size_t pos = list->count;
    while (pos > 0 && strcmp(list->items[pos - 1], text) > 0) { memcpy(list->items[pos], list->items[pos - 1], QP_REASON_BYTES); pos -= 1; }
    if (!fmt_ok(snprintf(list->items[pos], QP_REASON_BYTES, "%s", text), QP_REASON_BYTES)) (void)fail_msg("reason text is too long");
    else list->count += 1;
    return false;
}
static void save_status(qp_state *state, core_buf_t *buf) {
    if (core_buf_overflow(buf)) { (void)fail_msg("STATUS line is too long"); return; }
    int32_t werr = write_replace(state, "STATUS", buf->data, core_buf_len(buf));
    if (werr != 0) (void)fail_sys("cannot write STATUS", werr);
}
static bool write_status(qp_state *state, const qp_run_cfg *cfg, uint32_t reached) {
    char stamp[QP_STAMP_BYTES];
    core_buf_t buf;
    bool failed = reached == 0 && state->phone_count > 0;
    qp_format_stamp((int64_t)cfg->now_s, stamp); core_buf_start(&buf, state->status_buf, sizeof state->status_buf);
    int32_t hlen = snprintf(state->aux_buf, sizeof state->aux_buf, "%s at=%s phones=%u reached=%u",
                            reached > 0 ? "ok" : (failed ? "FAIL" : "nobody"), stamp, state->phone_count, reached);
    if (!fmt_ok(hlen, sizeof state->aux_buf)) return fail_msg("STATUS line is too long") == QP_DONE;
    core_buf_put_str(&buf, core_str_from_cstr(state->aux_buf));
    for (uint32_t idx = 0; idx < state->reasons.count; idx += 1) {
        core_buf_put_str(&buf, core_str_from_cstr(idx == 0 ? " " : "; "));
        core_buf_put_str(&buf, core_str_from_cstr(state->reasons.items[idx]));
    }
    core_buf_put_char(&buf, '\n'); save_status(state, &buf);
    if (failed) (void)fprintf(stderr, "quietpush: %s", buf.data);
    return reached > 0 || state->phone_count == 0;
}
static bool insert_phone(qp_state *state, const char *name) {
    uint32_t pos = state->phone_count;
    if (pos == QP_PHONES_MOST && strcmp(name, state->phones[pos - 1]) >= 0) return true;
    if (pos == QP_PHONES_MOST) pos -= 1;
    else state->phone_count += 1;
    while (pos > 0 && strcmp(state->phones[pos - 1], name) > 0) { memcpy(state->phones[pos], state->phones[pos - 1], QP_PATH_BYTES); pos -= 1; }
    if (fmt_ok(snprintf(state->phones[pos], QP_PATH_BYTES, "%s", name), QP_PATH_BYTES)) return true;
    return fail_msg("phone name is too long") == QP_DONE;
}
static bool collect_phones(qp_state *state) {
    state->phone_count = 0;
    if (!join_path(state->path_buf, state->settings.home, "phones")) return fail_msg("phones path is too long") == QP_DONE;
    DIR *dir = opendir(state->path_buf);
    if (dir == NULL) return fail_sys("cannot read phones", err_or_io()) == QP_DONE;
    errno = 0; bool good = true; struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        size_t len = strlen(entry->d_name);
        if (entry->d_name[0] != '.' && len >= 5 && strcmp(entry->d_name + len - 5, ".json") == 0) good = insert_phone(state, entry->d_name) && good;
    }
    int32_t err = errno; (void)closedir(dir);
    return err == 0 ? good : fail_sys("cannot read phones", err) == QP_DONE;
}
static bool make_jwt_body(qp_state *state, const qp_run_cfg *cfg, const qp_url *url, core_buf_t *tok) {
    core_buf_t claims, auth;
    core_buf_start(&claims, state->claims_buf, sizeof state->claims_buf);
    core_buf_start(tok, state->token_buf, sizeof state->token_buf); core_buf_start(&auth, state->auth_buf, sizeof state->auth_buf);
    core_buf_put_str(&auth, url->scheme); core_buf_put_str(&auth, core_str_from_cstr("://")); core_buf_put_str(&auth, url->netloc);
    if (!qp_build_claims(core_buf_str(&auth), core_str_from_cstr(state->settings.contact), (int64_t)cfg->now_s + QP_TOKEN_SECONDS, &claims)) return false;
    (void)qp_b64url_encode(core_str_from_cstr("{\"typ\":\"JWT\",\"alg\":\"ES256\"}"), tok);
    core_buf_put_char(tok, '.');
    (void)qp_b64url_encode(core_buf_str(&claims), tok);
    return !core_buf_overflow(tok);
}
static bool finish_auth(qp_state *state, const qp_run_cfg *cfg, const qp_url *url) {
    core_buf_t tok, auth;
    if (!join_path(state->path_buf, state->settings.home, "key.pem") || !make_jwt_body(state, cfg, url, &tok)) return false;
    int32_t der_len = qp_openssl_sign(state, cfg, core_str_from_cstr(state->path_buf), core_buf_str(&tok));
    if (der_len < 0 || !qp_der_to_raw((core_str_t){(const char *)state->der_buf, (size_t)der_len}, state->raw_sig)) return false;
    core_buf_put_char(&tok, '.');
    (void)qp_b64url_encode((core_str_t){(const char *)state->raw_sig, QP_SIG_BYTES}, &tok);
    int32_t pub_len = qp_openssl_pubkey(state, cfg, core_str_from_cstr(state->path_buf));
    if (pub_len < QP_POINT_BYTES || core_buf_overflow(&tok)) return false;
    core_buf_start(&auth, state->auth_buf, sizeof state->auth_buf);
    core_buf_put_str(&auth, core_str_from_cstr("Authorization: vapid t=")); core_buf_put_str(&auth, core_buf_str(&tok));
    core_buf_put_str(&auth, core_str_from_cstr(", k="));
    (void)qp_b64url_encode((core_str_t){(const char *)state->pub_buf + (pub_len - QP_POINT_BYTES), QP_POINT_BYTES}, &auth);
    return !core_buf_overflow(&auth);
}
static bool handle_code(qp_state *state, int32_t code, const char *full) {
    if (code >= 200 && code < 300) return true;
    if (code == -2) return add_reason(&state->reasons, "TimeoutExpired");
    if (code < 0) return add_reason(&state->reasons, "OSError");
    if (code == QP_GONE_MIN || code == QP_GONE_ALT) {
        size_t flen = strlen(full);
        int32_t glen = flen >= 5 ? snprintf(state->gone_buf, sizeof state->gone_buf, "%.*s.gone", (int32_t)(flen - 5), full) : -1;
        if (!fmt_ok(glen, sizeof state->gone_buf)) return fail_msg("phone path is too long") == QP_DONE;
        (void)rename(full, state->gone_buf);
        return add_reason(&state->reasons, "a phone does not listen any more");
    }
    int32_t elen = snprintf(state->err_buf, sizeof state->err_buf, "the push service answers %d", code);
    return add_reason(&state->reasons, fmt_ok(elen, sizeof state->err_buf) ? state->err_buf : "push service error");
}
static bool read_phone_url(qp_state *state, const char *name, qp_url *url, const char **why) {
    core_arena_t arena; core_str_t endpoint;
    if (!phone_path(state, name)) { *why = "phone path is too long"; return false; }
    int64_t len = read_file_all(state->aux_buf, state->json_buf, sizeof state->json_buf);
    if (len < 0) { *why = len == -EISDIR ? "IsADirectoryError" : "OSError"; return false; }
    (void)core_arena_init(&arena, state->arena_buf, sizeof state->arena_buf);
    *why = "a phone's file cannot be read";
    if (!qp_phone_endpoint((core_str_t){state->json_buf, (size_t)len}, &arena, &endpoint)) return false;
    *why = "a phone's file names no known push service";
    return qp_url_check(&state->settings, endpoint, url, state);
}
static bool send_one(qp_state *state, const qp_run_cfg *cfg, const char *name) {
    qp_url url;
    const char *why = NULL;
    if (!read_phone_url(state, name, &url, &why)) return add_reason(&state->reasons, why);
    if (!finish_auth(state, cfg, &url)) return add_reason(&state->reasons, "openssl cannot use the key");
    int32_t code = qp_curl_post(state, cfg, &url, core_str_from_cstr(state->auth_buf));
    if (!phone_path(state, name)) return fail_msg("phone path is too long") == QP_DONE;
    return handle_code(state, code, state->aux_buf);
}
static bool check_phones(qp_state *state) {
    qp_url url;
    if (!collect_phones(state)) return false;
    for (uint32_t idx = 0; idx < state->phone_count; idx += 1) {
        const char *why = NULL;
        if (!read_phone_url(state, state->phones[idx], &url, &why)) (void)fprintf(stderr, "quietpush: %s: %s\n", state->phones[idx], why);
    }
    return true;
}
static void judge_line(qp_scan_ctx *scan) {
    qp_state *state = scan->state;
    if (scan->line_over) {
        (void)fprintf(stderr, "quietpush: log line longer than %d bytes, counted as match\n", QP_LINE_BYTES);
        scan->matched = true;
    } else if (!scan->matched) {
        size_t cmp = (!scan->saw_cr && scan->line_len > 0 && state->line_buf[scan->line_len - 1] == '\r') ? scan->line_len - 1 : scan->line_len;
        if (qp_match_line(&state->settings.lines, (core_str_t){state->line_buf, cmp}, &state->match_mem)) scan->matched = true;
    }
    scan->line_len = 0; scan->line_over = false; scan->saw_cr = false; scan->last_nl = scan->pos;
}
static void feed_chunk(qp_scan_ctx *scan, size_t count) {
    size_t idx;
    qp_state *state = scan->state;
    for (idx = 0; idx < count; idx += 1) {
        char byte = state->log_chunk[idx];
        scan->pos += 1;
        if (byte == '\n') judge_line(scan);
        else if (scan->line_len < sizeof state->line_buf) state->line_buf[scan->line_len++] = byte;
        else if (!scan->line_over && !scan->saw_cr && byte == '\r') scan->saw_cr = true;
        else scan->line_over = true;
    }
}
static bool scan_log(qp_state *state, bool has_place, int64_t begin, qp_scan_ctx *scan) {
    struct stat info;
    if (stat(state->settings.file, &info) != 0) { scan->last_nl = 0; return errno == ENOENT; }
    if (!has_place) { scan->last_nl = (int64_t)info.st_size; return true; }
    FILE *stream = fopen(state->settings.file, "rb");
    if (stream == NULL) return false;
    int64_t pos = begin >= 0 && begin <= (int64_t)info.st_size ? begin : 0; errno = 0;
    bool ok_seek = fseeko(stream, (off_t)pos, SEEK_SET) == 0;
    *scan = (qp_scan_ctx){.state = state, .pos = pos, .last_nl = pos};
    size_t got = 0;
    while (ok_seek && (got = fread(state->log_chunk, 1, sizeof state->log_chunk, stream)) > 0) feed_chunk(scan, got);
    errno = close_checked(stream, ok_seek && ferror(stream) == 0);
    return errno == 0;
}
static bool send_all(qp_state *state, const qp_run_cfg *cfg) {
    uint32_t idx, reached = 0;
    state->reasons.count = 0;
    if (!collect_phones(state)) return false;
    for (idx = 0; idx < state->phone_count; idx += 1) { if (send_one(state, cfg, state->phones[idx])) reached += 1; }
    return write_status(state, cfg, reached);
}
static bool ensure_last(qp_state *state, int64_t *before) {
    int32_t outcome = read_number(state, "last", before);
    if (outcome == 0) return true;
    if (outcome == ENOENT) return write_number(state, "last", 0);
    if (outcome < 0) { (void)fail_msg("last is not a number, treating as 0"); *before = 0; return true; }
    return fail_sys("last", outcome) == QP_DONE;
}
static int32_t maybe_send(qp_state *state, const qp_run_cfg *cfg, int64_t before) {
    double gap = cfg->now_s - (double)before;
    if (gap >= 0.0 && gap < state->settings.least) return QP_DONE;
    if (!write_number(state, "last", (int64_t)cfg->now_s)) return QP_USAGE;
    if (send_all(state, cfg)) return -1;
    (void)write_number(state, "last", before);
    return QP_FAILED;
}
static int32_t follow_fail(qp_state *state, const qp_run_cfg *cfg, const char *msg, int32_t err) {
    char stamp[QP_STAMP_BYTES];
    qp_format_stamp((int64_t)cfg->now_s, stamp);
    core_buf_t buf;
    int32_t len = snprintf(state->err_buf, sizeof state->err_buf, "FAIL at=%s %s\n", stamp, msg);
    core_buf_start(&buf, state->status_buf, sizeof state->status_buf);
    core_buf_put_str(&buf, core_str_from_cstr(state->err_buf));
    if (fmt_ok(len, sizeof state->err_buf)) save_status(state, &buf);
    else (void)fail_msg("STATUS line is too long");
    return err != 0 ? fail_sys(msg, err) : fail_msg(msg);
}
static bool load_place(qp_state *state, const qp_run_cfg *cfg, int64_t *begin, bool *has_place) {
    int32_t place_rc = read_number(state, "place", begin);
    *has_place = place_rc == 0;
    if (place_rc == 0 || place_rc == ENOENT) return true;
    return follow_fail(state, cfg, place_rc > 0 ? "cannot read place" : "place is not a number", place_rc > 0 ? place_rc : 0) == QP_DONE;
}
static int32_t follow_cmd(qp_state *state, const qp_run_cfg *cfg) {
    int64_t begin = 0, before = 0;
    bool has_place = false;
    qp_scan_ctx scan = {.state = state};
    if (!state->settings.has_file) return follow_fail(state, cfg, "the settings need a line file", 0);
    if (!check_phones(state) || !load_place(state, cfg, &begin, &has_place) || !ensure_last(state, &before)) return QP_USAGE;
    if (!scan_log(state, has_place, begin, &scan)) return follow_fail(state, cfg, "cannot read log", errno);
    if (scan.matched) { int32_t outcome = maybe_send(state, cfg, before); if (outcome >= 0) return outcome; }
    return write_number(state, "place", scan.last_nl) ? QP_DONE : QP_USAGE;
}
static int32_t run_locked(qp_state *state, const qp_run_cfg *cfg) {
    if (!join_path(state->path_buf, state->settings.home, "lock")) return fail_msg("lock path is too long");
    if (!pflock_init_real(&state->lock)) return fail_msg("cannot init lock");
    ports_lock_t lock = pflock_port(&state->lock);
    ports_lock_err_t lock_err = lock.ops->acquire(lock.ctx, core_str_from_cstr(state->path_buf), 1);
    if (lock_err != PORTS_LOCK_OK) return lock_err == PORTS_LOCK_E_BUSY ? QP_LOCKED : fail_sys("cannot lock home", err_or_io());
    int32_t result = cfg->send_only ? (send_all(state, cfg) ? QP_DONE : QP_FAILED) : follow_cmd(state, cfg);
    (void)lock.ops->release(lock.ctx);
    return result;
}
int32_t qp_run(qp_state *state, const qp_run_cfg *cfg) {
    core_buf_t err; if (!qp_now_valid(cfg->now_s)) return fail_msg("invalid QUIETPUSH_NOW");
    int64_t len = read_file_all(cfg->settings_path, state->settings_buf, sizeof state->settings_buf);
    if (len < 0) return fail_sys("cannot read settings", (int32_t)-len);
    core_buf_start(&err, state->err_buf, sizeof state->err_buf);
    if (!qp_parse_settings((core_str_t){state->settings_buf, (size_t)len}, state, &err)) return fail_msg(core_buf_cstr(&err));
    if (!expand_tilde(state->settings.home, cfg->home_env, state->aux_buf) ||
        !expand_tilde(state->settings.file, cfg->home_env, state->aux_buf)) return fail_msg("path is too long");
    return mkdir_parents(state->settings.home, state->aux_buf) ? run_locked(state, cfg) : fail_sys("cannot create home", errno);
}
static bool load_now(double *now_s, int32_t *err_code) {
    posix_clock_t clock;
    const char *env_now = getenv("QUIETPUSH_NOW");
    if (env_now != NULL && env_now[0] != '\0') {
        if (qp_parse_float(core_str_from_cstr(env_now), now_s) && qp_now_valid(*now_s)) return true;
        *err_code = QP_USAGE; return fail_msg("invalid QUIETPUSH_NOW") == QP_DONE;
    }
    if (posix_clock_init_real(&clock)) { *now_s = (double)(posix_clock_utc_us(&clock) / QP_US_PER_S); return true; }
    *err_code = fail_msg("cannot read clock"); return false;
}
int32_t qp_main_run(int argc, char **argv, qp_state *state) {
    qp_run_cfg cfg; int32_t err_code = QP_USAGE; (void)umask(QP_UMASK);
    if (argc != QP_ARGC || (strcmp(argv[1], "follow") != 0 && strcmp(argv[1], "send") != 0)) {
        (void)fprintf(stderr, "usage: quietpush follow SETTINGS | send SETTINGS\n"); return QP_USAGE;
    }
    if (!load_now(&cfg.now_s, &err_code)) return err_code;
    qp_find_bin("openssl", "/usr/bin/openssl", state->openssl_bin);
    qp_find_bin("curl", "/usr/bin/curl", state->curl_bin);
    cfg = (qp_run_cfg){state->openssl_bin, state->curl_bin, argv[2], getenv("HOME"), cfg.now_s, strcmp(argv[1], "send") == 0};
    return qp_run(state, &cfg);
}

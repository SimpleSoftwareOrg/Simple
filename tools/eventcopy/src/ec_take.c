#include "tools/eventcopy/src/ec_internal.h"

#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "lib/io/posix_flock/posix_flock.h"
#include "lib/io/posix_fs/posix_fs.h"

typedef struct ec_take_ctx {
    uint64_t have;
    uint64_t new_size;
    uint64_t new_blobs;
    uint64_t there;
    uint64_t held;
    uint64_t odd;
    uint32_t aside;
    size_t ans_len;
    char old_good[64];
    char err[EC_ERR_ROOM];
    char sum_hex[EC_HEX_BYTES];
    ec_proof mine;
} ec_take_ctx;

static char json_in[EC_JSON_ROOM];
static char saved_ans[EC_JSON_ROOM];
static unsigned char io_buf[EC_CHUNK];
static ec_ask_msg home_ask;
static ec_take_ctx tctx;
static pflock take_lock;

bool ec_home_have(const char *home, uint64_t *have_out) {
    static char ev_path[EC_PATH_ROOM];
    static char wh_path[EC_PATH_ROOM];
    static char text[64];
    uint64_t size = 0;
    uint64_t whole = 0;
    size_t len = 0;
    *have_out = 0;
    if (!tk_join_path(home, "events.raw", ev_path, sizeof ev_path) || !tk_file_size(ev_path, &size)) return false;
    if (!tk_join_path(home, "whole", wh_path, sizeof wh_path) || !tk_read_text(wh_path, text, sizeof text, &len)) return true;
    while (len > 0u && tk_is_ws(text[len - 1u])) len--;
    text[len] = '\0';
    if (core_parse_u64(core_str_from_cstr(text), &whole)) *have_out = whole < size ? whole : size;
    return true;
}

static void clear_dir_files(const char *dir) {
    static char child[EC_PATH_ROOM];
    DIR *handle = opendir(dir);
    if (handle == NULL) return;
    struct dirent *entry;
    while ((entry = readdir(handle)) != NULL) {
        if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0 &&
            tk_join_path(dir, entry->d_name, child, sizeof child)) (void)unlink(child);
    }
    (void)closedir(handle);
}

static bool home_prepare(const char *home) {
    static char path[EC_PATH_ROOM];
    if (!tk_join_path(home, "blobs", path, sizeof path) || !tk_mkdir_p(path, 0700)) return false;
    if (!tk_join_path(home, "part", path, sizeof path) || !tk_mkdir_p(path, 0700)) return false;
    clear_dir_files(path);
    if (!tk_join_path(home, "events.raw", path, sizeof path)) return false;
    int32_t desc = open(path, O_WRONLY | O_CREAT, 0600);
    return desc >= 0 && close(desc) == 0;
}

static bool append_log(const char *home, const char *out, size_t len) {
    static char path[EC_PATH_ROOM];
    static char bef_path[EC_PATH_ROOM];
    uint64_t lsize = 0;
    if (!tk_join_path(home, "log", path, sizeof path) || !tk_join_path(home, "log.before", bef_path, sizeof bef_path)) return false;
    if (tk_file_size(path, &lsize) && lsize > EC_LOG_MOST && rename(path, bef_path) != 0) return false;
    int32_t desc = open(path, O_WRONLY | O_CREAT | O_APPEND, 0600);
    if (desc < 0) return false;
    bool wrote = tk_write_all(desc, out, len) && posix_fs_libc_fsync(desc) == 0;
    return close(desc) == 0 && wrote;
}

static bool home_say(const char *home, const char *line) {
    static char path[EC_PATH_ROOM];
    static char out[EC_LINE_ROOM];
    int32_t len = snprintf(out, sizeof out, "%s\n", line);
    if (len < 0 || (size_t)len >= sizeof out) return false;
    if (!append_log(home, out, (size_t)len) || !tk_join_path(home, "STATUS", path, sizeof path)) return false;
    return tk_replace_file(path, out, (size_t)len, true);
}

static uint32_t count_asides(const char *home) {
    uint32_t total = 0;
    DIR *handle = opendir(home);
    if (handle == NULL) return 0u;
    struct dirent *entry;
    while ((entry = readdir(handle)) != NULL) {
        if (strncmp(entry->d_name, "events.raw.aside-", 17u) == 0) total++;
    }
    (void)closedir(handle);
    return total;
}

static bool move_to_aside(const char *home, const char *compact, char *err) {
    static char ev_path[EC_PATH_ROOM];
    static char wh_path[EC_PATH_ROOM];
    static char aside[EC_PATH_ROOM];
    struct stat info;
    (void)tk_join_path(home, "events.raw", ev_path, sizeof ev_path);
    (void)tk_join_path(home, "whole", wh_path, sizeof wh_path);
    (void)snprintf(aside, sizeof aside, "%s/events.raw.aside-%s", home, compact);
    if (stat(aside, &info) == 0) {
        (void)snprintf(err, EC_ERR_ROOM, "the source holds another history for the second time in a second");
        return false;
    }
    if (rename(ev_path, aside) != 0 || !tk_replace_file(wh_path, "0", 1u, true)) return false;
    int32_t desc = open(ev_path, O_WRONLY | O_CREAT, 0600);
    return desc >= 0 && close(desc) == 0;
}

static bool set_aside(const ec_options *opts, const char *home, char *err) {
    char stamp[32];
    char compact[32];
    size_t out_pos = 0;
    if (count_asides(home) >= EC_ASIDE_MOST) {
        (void)snprintf(err, EC_ERR_ROOM, "the source holds another history, and %d old copies are kept already", EC_ASIDE_MOST);
        return false;
    }
    ec_now_stamp(opts, stamp);
    for (size_t idx = 0; stamp[idx] != '\0' && out_pos + 1u < sizeof compact; idx++) {
        if (stamp[idx] != ':') compact[out_pos++] = stamp[idx];
    }
    compact[out_pos] = '\0';
    return move_to_aside(home, compact, err);
}

static bool send_ask(const ec_options *opts, const char *home, uint64_t *have_out) {
    static char ev_path[EC_PATH_ROOM];
    static char bl_dir[EC_PATH_ROOM];
    uint8_t digest[SHA256_BYTES];
    (void)tk_join_path(home, "events.raw", ev_path, sizeof ev_path);
    (void)tk_join_path(home, "blobs", bl_dir, sizeof bl_dir);
    if (!ec_home_have(home, have_out) || !ec_hash_prefix(ev_path, *have_out, digest)) return false;
    home_ask.have = *have_out;
    ec_hex_of(digest, home_ask.sum);
    return ec_list_blobs(bl_dir, &home_ask.blobs, tctx.err) >= 0 &&
           ec_write_ask(ec_out_fd(opts), &home_ask, tctx.err);
}

static bool stream_to_file(int32_t in_fd, int32_t dst_fd, uint64_t count, sha256_steps *steps) {
    for (uint64_t left = count; left > 0u;) {
        size_t ask = left < EC_CHUNK ? (size_t)left : EC_CHUNK;
        if (!ec_read_stream(in_fd, io_buf, ask) || !tk_write_all(dst_fd, io_buf, ask)) return false;
        if (steps != NULL) sha256_steps_add(steps, io_buf, ask);
        left -= ask;
    }
    return true;
}

static bool verify_events_hash(const char *ev_path) {
    static char got_hex[EC_HEX_BYTES];
    uint8_t digest[SHA256_BYTES];
    if (!ec_hash_prefix(ev_path, tctx.new_size, digest)) return false;
    ec_hex_of(digest, got_hex);
    if (strcmp(got_hex, tctx.sum_hex) == 0) return true;
    int32_t fix = open(ev_path, O_RDWR);
    if (fix >= 0) {
        (void)posix_fs_sys_libc.ftruncate(NULL, fix, tctx.have);
        (void)close(fix);
    }
    (void)snprintf(tctx.err, sizeof tctx.err, "the copy differs from the source after new bytes came");
    return false;
}

static bool take_events(const ec_options *opts, const char *home) {
    static char ev_path[EC_PATH_ROOM];
    (void)tk_join_path(home, "events.raw", ev_path, sizeof ev_path);
    int32_t desc = open(ev_path, O_RDWR);
    if (desc < 0) return false;
    bool ready = posix_fs_sys_libc.ftruncate(NULL, desc, tctx.have) == 0 &&
                 lseek(desc, (off_t)tctx.have, SEEK_SET) == (off_t)tctx.have;
    uint64_t delta = tctx.new_size > tctx.have ? tctx.new_size - tctx.have : 0u;
    if (ready && !stream_to_file(ec_in_fd(opts), desc, delta, NULL)) {
        (void)posix_fs_sys_libc.ftruncate(NULL, desc, tctx.have);
        (void)close(desc);
        (void)snprintf(tctx.err, sizeof tctx.err, "the other side ended early");
        return false;
    }
    bool synced = ready && posix_fs_libc_fsync(desc) == 0;
    return close(desc) == 0 && synced && verify_events_hash(ev_path);
}

static bool finish_blob_file(const char *part, const char *dst, const char *name, sha256_steps *steps) {
    static char got_hex[EC_HEX_BYTES];
    uint8_t digest[SHA256_BYTES];
    if (!sha256_steps_end(steps, digest)) return false;
    ec_hex_of(digest, got_hex);
    if (strcmp(got_hex, name) != 0) {
        (void)snprintf(tctx.err, sizeof tctx.err, "a blob does not fit its name");
        return false;
    }
    return chmod(part, 0400) == 0 && rename(part, dst) == 0;
}

static bool take_one_blob(const ec_options *opts, const char *home, const char *name, uint64_t size) {
    static char part[EC_PATH_ROOM];
    static char dst[EC_PATH_ROOM];
    static sha256_steps steps;
    uint8_t raw_id[SHA256_BYTES];
    if (!ec_hex_to_bytes(name, raw_id)) {
        (void)snprintf(tctx.err, sizeof tctx.err, "a blob has a name that is none");
        return false;
    }
    (void)snprintf(part, sizeof part, "%s/part/%s", home, name);
    (void)snprintf(dst, sizeof dst, "%s/blobs/%s", home, name);
    int32_t desc = open(part, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (desc < 0) return false;
    sha256_steps_begin(&steps);
    bool got = stream_to_file(ec_in_fd(opts), desc, size, &steps);
    bool synced = got && posix_fs_libc_fsync(desc) == 0;
    if (close(desc) == 0 && synced) return finish_blob_file(part, dst, name, &steps);
    if (!got) (void)snprintf(tctx.err, sizeof tctx.err, "the other side ended early");
    return false;
}

static bool take_blob_entry(const ec_options *opts, const char *home, const json_value_t *root) {
    core_str_t bname;
    uint64_t bsize = 0;
    char name_buf[EC_HEX_BYTES];
    if (!json_get_str(json_obj_get(root, core_str_from_cstr("blob")), &bname) ||
        !json_get_u64(json_obj_get(root, core_str_from_cstr("size")), &bsize) || bname.len != EC_BLOB_LEN) return false;
    memcpy(name_buf, bname.ptr, EC_BLOB_LEN);
    name_buf[EC_BLOB_LEN] = '\0';
    if (!take_one_blob(opts, home, name_buf, bsize)) return false;
    tctx.new_blobs++;
    return true;
}

static bool take_blobs(const ec_options *opts, const char *home) {
    for (;;) {
        size_t len = 0;
        const json_value_t *root = NULL;
        bool is_end = false;
        if (!ec_read_line(ec_in_fd(opts), json_in, sizeof json_in, &len) || !ec_parse_json(json_in, len, &root)) {
            (void)snprintf(tctx.err, sizeof tctx.err, "the other side ended early");
            return false;
        }
        if (json_get_bool(json_obj_get(root, core_str_from_cstr("end")), &is_end) && is_end) {
            return json_get_u64(json_obj_get(root, core_str_from_cstr("there")), &tctx.there) &&
                   json_get_u64(json_obj_get(root, core_str_from_cstr("held")), &tctx.held) &&
                   json_get_u64(json_obj_get(root, core_str_from_cstr("odd")), &tctx.odd);
        }
        if (!take_blob_entry(opts, home, root)) return false;
    }
}

static const char *judge_proof(const ec_options *opts, const ec_proof *mine, const json_value_t *ans) {
    char my_prog[EC_HEX_BYTES];
    core_str_t their_prog = {NULL, 0};
    core_str_t their_dig = {NULL, 0};
    if (opts->prove == NULL || opts->prove[0] == '\0') return "none";
    if (!mine->valid) return "fails";
    const json_value_t *theirs = json_obj_get(ans, core_str_from_cstr("proof"));
    (void)ec_program_digest(opts->prove, my_prog);
    if (json_type(theirs) != JSON_OBJECT ||
        !json_get_str(json_obj_get(ans, core_str_from_cstr("program")), &their_prog) ||
        !core_str_eq(their_prog, core_str_from_cstr(my_prog))) return "alone";
    if (!json_get_str(json_obj_get(theirs, core_str_from_cstr("digest")), &their_dig)) return "differs";
    return core_str_eq(their_dig, core_str_from_cstr(mine->digest)) ? "same" : "differs";
}

static int32_t fail_take(const ec_options *opts, const char *home, const char *err) {
    static char line[EC_LINE_ROOM];
    char stamp[32];
    ec_now_stamp(opts, stamp);
    (void)snprintf(line, sizeof line, "FAIL at=%s good=%s %.400s", stamp, tctx.old_good, err);
    (void)home_say(home, line);
    if (!opts->quiet_stderr) (void)fprintf(stderr, "%s\n", line);
    if (!opts->custom_fds) {
        int32_t null_fd = open("/dev/null", O_WRONLY);
        if (null_fd >= 0) {
            (void)dup2(null_fd, STDOUT_FILENO);
            (void)close(null_fd);
        }
    }
    return EC_FAILED;
}

static bool ask_and_read(const ec_options *opts, const char *home, const json_value_t **root, core_str_t *word) {
    return send_ask(opts, home, &tctx.have) &&
           ec_read_line(ec_in_fd(opts), json_in, sizeof json_in, &tctx.ans_len) &&
           ec_parse_json(json_in, tctx.ans_len, root) &&
           json_get_str(json_obj_get(*root, core_str_from_cstr("answer")), word);
}

static bool accept_more_answer(const json_value_t *root) {
    core_str_t sum_str = {NULL, 0};
    if (!json_get_u64(json_obj_get(root, core_str_from_cstr("size")), &tctx.new_size) ||
        !json_get_str(json_obj_get(root, core_str_from_cstr("sum")), &sum_str) || sum_str.len >= EC_HEX_BYTES) {
        (void)snprintf(tctx.err, sizeof tctx.err, "the other side says something else");
        return false;
    }
    if (tctx.new_size < tctx.have) {
        (void)snprintf(tctx.err, sizeof tctx.err, "the source is shorter than what we have");
        return false;
    }
    memcpy(tctx.sum_hex, sum_str.ptr, sum_str.len);
    tctx.sum_hex[sum_str.len] = '\0';
    memcpy(saved_ans, json_in, tctx.ans_len + 1u);
    return true;
}

static bool negotiate_take(const ec_options *opts, const char *home) {
    const json_value_t *root = NULL;
    core_str_t word = {NULL, 0};
    core_str_t why = {NULL, 0};
    if (!ask_and_read(opts, home, &root, &word)) return false;
    if (core_str_eq(word, core_str_from_cstr("other"))) {
        if (!set_aside(opts, home, tctx.err) || !ask_and_read(opts, home, &root, &word)) return false;
        tctx.aside = 1u;
    }
    if (core_str_eq(word, core_str_from_cstr("more"))) return accept_more_answer(root);
    if (json_get_str(json_obj_get(root, core_str_from_cstr("why")), &why)) {
        size_t wlen = why.len < sizeof tctx.err - 1u ? why.len : sizeof tctx.err - 1u;
        memcpy(tctx.err, why.ptr, wlen);
        tctx.err[wlen] = '\0';
    } else {
        (void)snprintf(tctx.err, sizeof tctx.err, "the source gives nothing");
    }
    return false;
}

static void format_summary(const char *word, char summary[EC_LINE_ROOM]) {
    char rec_txt[32] = "-";
    char skip_txt[32] = "-";
    char dig16[17] = "-";
    uint64_t good_blobs = tctx.there >= tctx.held + tctx.odd ? tctx.there - tctx.held - tctx.odd : 0u;
    if (tctx.mine.valid) {
        (void)snprintf(rec_txt, sizeof rec_txt, "%llu", (unsigned long long)tctx.mine.records);
        (void)snprintf(skip_txt, sizeof skip_txt, "%llu", (unsigned long long)tctx.mine.skipped);
        (void)snprintf(dig16, sizeof dig16, "%.16s", tctx.mine.digest);
    }
    (void)snprintf(summary, EC_LINE_ROOM,
                   "events=%llu new=%llu blobs=%llu new_blobs=%llu held=%llu odd=%llu aside=%u proof=%s records=%s skipped=%s digest=%s",
                   (unsigned long long)tctx.new_size, (unsigned long long)(tctx.new_size - tctx.have),
                   (unsigned long long)good_blobs, (unsigned long long)tctx.new_blobs,
                   (unsigned long long)tctx.held, (unsigned long long)tctx.odd,
                   tctx.aside, word, rec_txt, skip_txt, dig16);
}

static bool save_whole(const char *home) {
    static char wh_path[EC_PATH_ROOM];
    char wh_txt[64];
    uint64_t whole_val = tctx.mine.valid && tctx.new_size >= tctx.mine.torn ? tctx.new_size - tctx.mine.torn : tctx.new_size;
    int32_t wlen = snprintf(wh_txt, sizeof wh_txt, "%llu", (unsigned long long)whole_val);
    (void)tk_join_path(home, "whole", wh_path, sizeof wh_path);
    return wlen >= 0 && (size_t)wlen < sizeof wh_txt && tk_replace_file(wh_path, wh_txt, (size_t)wlen, true);
}

static int32_t report_take(const ec_options *opts, const char *home, const char *word, const char *summary) {
    static char line[EC_LINE_ROOM];
    char stamp[32];
    if (strcmp(word, "fails") == 0 || strcmp(word, "differs") == 0) {
        (void)snprintf(tctx.err, sizeof tctx.err, "the copy does not prove itself: %.350s", summary);
        return fail_take(opts, home, tctx.err);
    }
    if (tctx.odd > 0u) {
        (void)snprintf(tctx.err, sizeof tctx.err, "blobs at the source cannot be read or do not fit their names: %.300s", summary);
        return fail_take(opts, home, tctx.err);
    }
    ec_now_stamp(opts, stamp);
    (void)snprintf(line, sizeof line, "ok good=%s %s", stamp, summary);
    if (!home_say(home, line)) {
        if (!opts->quiet_stderr) (void)fprintf(stderr, "eventcopy: cannot write status or log\n");
        return EC_FAILED;
    }
    if (!opts->quiet_stderr) (void)fprintf(stderr, "%s\n", line);
    return EC_DONE;
}

static int32_t finish_take(const ec_options *opts, const char *home) {
    static char summary[EC_LINE_ROOM];
    const json_value_t *saved_root = NULL;
    if (opts->prove != NULL && opts->prove[0] != '\0') (void)ec_run_prove(opts->prove, home, &tctx.mine);
    (void)ec_parse_json(saved_ans, tctx.ans_len, &saved_root);
    const char *word = judge_proof(opts, &tctx.mine, saved_root);
    if (strcmp(word, "fails") != 0 && !save_whole(home)) return fail_take(opts, home, "cannot save whole");
    format_summary(word, summary);
    return report_take(opts, home, word, summary);
}

static int32_t run_take_locked(const ec_options *opts, const char *home) {
    (void)ec_good_from_status(home, tctx.old_good);
    if (!home_prepare(home)) return fail_take(opts, home, "cannot prepare home");
    if (!negotiate_take(opts, home)) return fail_take(opts, home, tctx.err[0] != '\0' ? tctx.err : "the other side ended early");
    if (!take_events(opts, home)) return fail_take(opts, home, tctx.err[0] != '\0' ? tctx.err : "cannot write events");
    if (!take_blobs(opts, home)) return fail_take(opts, home, tctx.err[0] != '\0' ? tctx.err : "cannot write blobs");
    return finish_take(opts, home);
}

int32_t ec_cmd_take(ec_options *opts) {
    static char lock_path[EC_PATH_ROOM];
    ec_reset_reader();
    memset(&tctx, 0, sizeof tctx);
    if (!tk_mkdir_p(opts->folder, 0700) || !tk_join_path(opts->folder, "lock", lock_path, sizeof lock_path) ||
        !pflock_init_real(&take_lock)) return EC_FAILED;
    ports_lock_t lock = pflock_port(&take_lock);
    ports_lock_err_t locked = lock.ops->acquire(lock.ctx, core_str_from_cstr(lock_path), 1u);
    if (locked == PORTS_LOCK_E_BUSY) {
        if (!opts->quiet_stderr) (void)fprintf(stderr, "eventcopy: another run works here\n");
        return EC_LOCKED;
    }
    if (locked != PORTS_LOCK_OK) return EC_FAILED;
    void (*saved)(int) = signal(SIGPIPE, SIG_IGN);
    int32_t code = run_take_locked(opts, opts->folder);
    if (saved != SIG_ERR) (void)signal(SIGPIPE, saved);
    (void)lock.ops->release(lock.ctx);
    return code;
}

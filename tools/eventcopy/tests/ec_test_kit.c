#include "tools/eventcopy/tests/ec_test_kit.h"

#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern int32_t pipe(int32_t fds[2]);
extern pid_t fork(void);

char eck_room[EC_PATH_ROOM];
char eck_src[EC_PATH_ROOM];
char eck_home[EC_PATH_ROOM];
char eck_prove[EC_PATH_ROOM];
char eck_scan[EC_PATH_ROOM];
char eck_buf[EC_LINE_ROOM];

static uint64_t room_seq;

static const char PROVE_SCRIPT[] =
    "#!/bin/sh\n"
    "ev=\"$1/events.raw\"\n"
    "whole=\"$1/.prove_whole\"\n"
    "sz=$(wc -c < \"$ev\")\n"
    "if [ \"$sz\" -gt 0 ] && [ \"$(tail -c 1 \"$ev\" | od -An -tx1 | tr -d ' \\n')\" != \"0a\" ]; then\n"
    "  ln=$(wc -l < \"$ev\")\n"
    "  if [ \"$ln\" -gt 0 ]; then head -n \"$ln\" \"$ev\" > \"$whole\"; else : > \"$whole\"; fi\n"
    "else\n"
    "  cp \"$ev\" \"$whole\"\n"
    "fi\n"
    "ws=$(wc -c < \"$whole\")\n"
    "if grep -q broken \"$whole\"; then rm -f \"$whole\"; exit 1; fi\n"
    "rec=$(wc -l < \"$whole\")\n"
    "torn=$((sz - ws))\n"
    "dig=$(sha256sum \"$whole\" | cut -d' ' -f1)\n"
    "rm -f \"$whole\"\n"
    "printf 'records=%s torn=%s skipped=0 digest=%s\\n' \"$rec\" \"$torn\" \"$dig\"\n";

static const char SCAN_SCRIPT[] =
    "#!/bin/sh\n"
    "grep -q secret-word \"$1\" && exit 1\n"
    "exit 0\n";

void eck_put_bytes(const char *path, const char *data, size_t len) {
    int32_t desc = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (desc < 0) return;
    (void)tk_write_all(desc, data, len);
    (void)close(desc);
}

void eck_put_text(const char *path, const char *text) {
    eck_put_bytes(path, text, strlen(text));
}

void eck_put_script(const char *path, const char *text) {
    eck_put_text(path, text);
    (void)chmod(path, 0755);
}

static bool make_unique_room(const char *tag) {
    const char *base = getenv("TMPDIR");
    if (base == NULL || base[0] == '\0') base = "/tmp";
    for (uint32_t idx = 0; idx < 32u; idx++) {
        (void)snprintf(eck_room, sizeof eck_room, "%s/eck-%s-%ld-%llu",
                       base, tag, (long)getpid(), (unsigned long long)(++room_seq));
        if (mkdir(eck_room, 0700) == 0) return true;
    }
    return false;
}

bool eck_setup(const char *tag) {
    static char blobs_dir[EC_PATH_ROOM];
    if (!make_unique_room(tag)) return false;
    (void)tk_join_path(eck_room, "source", eck_src, sizeof eck_src);
    (void)tk_join_path(eck_room, "home", eck_home, sizeof eck_home);
    (void)tk_join_path(eck_src, "blobs", blobs_dir, sizeof blobs_dir);
    if (!tk_mkdir_p(blobs_dir, 0700) || !tk_mkdir_p(eck_home, 0700)) return false;
    (void)tk_join_path(eck_room, "prove", eck_prove, sizeof eck_prove);
    (void)tk_join_path(eck_room, "scan", eck_scan, sizeof eck_scan);
    eck_put_script(eck_prove, PROVE_SCRIPT);
    eck_put_script(eck_scan, SCAN_SCRIPT);
    eck_put_events("one\ntwo\n", 8u);
    return true;
}

void eck_put_events(const char *data, size_t len) {
    static char ev_path[EC_PATH_ROOM];
    (void)tk_join_path(eck_src, "events.raw", ev_path, sizeof ev_path);
    eck_put_bytes(ev_path, data, len);
}

bool eck_add_named_blob(const char *name, const char *data, size_t len) {
    static char bl_path[EC_PATH_ROOM];
    (void)snprintf(bl_path, sizeof bl_path, "%s/blobs/%s", eck_src, name);
    eck_put_bytes(bl_path, data, len);
    return true;
}

bool eck_add_blob(const char *data, size_t len, char hex_out[EC_HEX_BYTES]) {
    uint8_t digest[SHA256_BYTES];
    if (!sha256_of((const unsigned char *)data, len, digest)) return false;
    ec_hex_of(digest, hex_out);
    return eck_add_named_blob(hex_out, data, len);
}

void eck_init_opts(ec_options *opts, const char *folder, bool with_scan) {
    memset(opts, 0, sizeof *opts);
    opts->folder = folder;
    opts->prove = eck_prove;
    opts->most_age_s = EC_AGE_DEFAULT;
    opts->now_s = ECK_NOW_S;
    opts->has_now = true;
    opts->quiet_stderr = true;
    if (with_scan) {
        opts->scans[0] = eck_scan;
        opts->scan_count = 1u;
    }
}

int32_t eck_run_pair(ec_options *give_opts, ec_options *take_opts) {
    int32_t to_take[2];
    int32_t to_give[2];
    if (pipe(to_take) != 0 || pipe(to_give) != 0) return EC_USAGE;
    pid_t child = fork();
    if (child == 0) {
        (void)close(to_take[0]);
        (void)close(to_give[1]);
        give_opts->custom_fds = true;
        give_opts->in_fd = to_give[0];
        give_opts->out_fd = to_take[1];
        int32_t give_rc = ec_cmd_give(give_opts);
        (void)close(to_give[0]);
        (void)close(to_take[1]);
        _exit(give_rc);
    }
    (void)close(to_take[1]);
    (void)close(to_give[0]);
    take_opts->custom_fds = true;
    take_opts->in_fd = to_take[0];
    take_opts->out_fd = to_give[1];
    int32_t take_rc = ec_cmd_take(take_opts);
    (void)close(to_take[0]);
    (void)close(to_give[1]);
    (void)waitpid(child, NULL, 0);
    return take_rc;
}

int32_t eck_copy(bool with_scan) {
    static ec_options give_opts;
    static ec_options take_opts;
    eck_init_opts(&give_opts, eck_src, with_scan);
    eck_init_opts(&take_opts, eck_home, false);
    return eck_run_pair(&give_opts, &take_opts);
}

int32_t eck_run_raw_take(const char *msg, size_t len) {
    int32_t to_take[2];
    int32_t to_give[2];
    static ec_options take_opts;
    if (pipe(to_take) != 0 || pipe(to_give) != 0) return EC_USAGE;
    if (len > 0u && !tk_write_all(to_take[1], msg, len)) return EC_USAGE;
    (void)close(to_take[1]);
    eck_init_opts(&take_opts, eck_home, false);
    take_opts.custom_fds = true;
    take_opts.in_fd = to_take[0];
    take_opts.out_fd = to_give[1];
    int32_t code = ec_cmd_take(&take_opts);
    (void)close(to_take[0]);
    (void)close(to_give[0]);
    (void)close(to_give[1]);
    return code;
}

bool eck_read_status(char *out, size_t cap) {
    static char path[EC_PATH_ROOM];
    size_t len = 0;
    (void)tk_join_path(eck_home, "STATUS", path, sizeof path);
    return tk_read_text(path, out, cap, &len);
}

bool eck_read_copied(char *out, size_t cap, size_t *len_out) {
    static char path[EC_PATH_ROOM];
    (void)tk_join_path(eck_home, "events.raw", path, sizeof path);
    return tk_read_text(path, out, cap, len_out);
}

uint32_t eck_count_prefix(const char *dir, const char *prefix) {
    uint32_t total = 0;
    size_t plen = strlen(prefix);
    DIR *handle = opendir(dir);
    if (handle == NULL) return 0;
    struct dirent *entry;
    while ((entry = readdir(handle)) != NULL) {
        if (strncmp(entry->d_name, prefix, plen) == 0) total++;
    }
    (void)closedir(handle);
    return total;
}

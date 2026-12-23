#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "tools/deskproxy/src/deskproxy_internal.h"

enum { FILES_PATH = 1024, FILES_WRITERS = 8, FILES_LINES = 50, FILES_LINE = 46 };

static char files_folder[FILES_PATH];
static char files_path[FILES_PATH + 16];
static char files_bytes[65536];
static deskproxy_hosts files_hosts;
static const deskproxy_record files_record = {{"shop.example", 12u}, 443u, DESKPROXY_ALLOWED};

static bool files_begin(void) {
    const char *base = getenv("TMPDIR");
    int length = snprintf(files_folder, sizeof files_folder, "%s/deskproxy_files_%d", base != NULL ? base : "/tmp", (int)getpid());
    if (length < 0 || (size_t)length >= sizeof files_folder || mkdir(files_folder, 0700) != 0) {
        return false;
    }
    return snprintf(files_path, sizeof files_path, "%s/file", files_folder) > 0;
}

static void files_end(void) {
    (void)unlink(files_path);
    (void)rmdir(files_folder);
}

static bool files_write(const char *bytes, size_t length) {
    FILE *stream = fopen(files_path, "wb");
    if (stream == NULL) {
        return false;
    }
    bool written = fwrite(bytes, 1u, length, stream) == length;
    return fclose(stream) == 0 && written;
}

static bool files_make_long(int32_t length) {
    FILE *stream = fopen(files_path, "wb");
    if (stream == NULL) {
        return false;
    }
    bool written = fseek(stream, length - 1L, SEEK_SET) == 0 && fputc('\n', stream) == '\n';
    return fclose(stream) == 0 && written;
}

static size_t files_read(void) {
    FILE *stream = fopen(files_path, "rb");
    if (stream == NULL) {
        return 0u;
    }
    size_t length = fread(files_bytes, 1u, sizeof files_bytes - 1u, stream);
    files_bytes[length] = '\0';
    return fclose(stream) == 0 ? length : 0u;
}

static int64_t files_size(void) {
    struct stat info;
    return stat(files_path, &info) == 0 ? (int64_t)info.st_size : -1;
}

static void files_hosts_load(ctest_t *test) {
    CHECK(test, files_begin());
    CHECK(test, files_write("shop.example\n*.shop.example\n", 28u));
    CHECK(test, deskproxy_hosts_load(files_path, &files_hosts));
    CHECK_EQ_U64(test, files_hosts.count, 2u);
    CHECK(test, files_write("shop.example\nBAD\n", 17u));
    CHECK(test, !deskproxy_hosts_load(files_path, &files_hosts));
    CHECK_EQ_U64(test, files_hosts.count, 0u);
    files_end();
}

static void files_hosts_missing(ctest_t *test) {
    CHECK(test, files_begin());
    files_hosts.count = 1u;
    CHECK(test, !deskproxy_hosts_load(files_path, &files_hosts));
    CHECK_EQ_U64(test, files_hosts.count, 0u);
    files_hosts.count = 1u;
    CHECK(test, !deskproxy_hosts_load(files_folder, &files_hosts));
    CHECK_EQ_U64(test, files_hosts.count, 0u);
    files_end();
}

static void files_hosts_too_big(ctest_t *test) {
    CHECK(test, files_begin());
    memset(files_bytes, 'a', sizeof files_bytes);
    memcpy(files_bytes, "shop.example\n", 13u);
    CHECK(test, files_write(files_bytes, 33537u));
    CHECK(test, !deskproxy_hosts_load(files_path, &files_hosts));
    CHECK_EQ_U64(test, files_hosts.count, 0u);
    files_end();
}

static void files_log_line(ctest_t *test) {
    CHECK(test, files_begin());
    deskproxy_log_append(files_path, &files_record);
    deskproxy_log_append(files_path, &files_record);
    CHECK_EQ_U64(test, files_read(), 2u * (size_t)FILES_LINE);
    CHECK(test, strncmp(files_bytes, "20", 2u) == 0);
    CHECK(test, strstr(files_bytes, "Z shop.example 443 allowed\n20") != NULL);
    files_end();
}

static void files_log_limit(ctest_t *test) {
    CHECK(test, files_begin());
    CHECK(test, files_make_long(10485760 - 46));
    deskproxy_log_append(files_path, &files_record);
    CHECK_EQ_I64(test, files_size(), 10485760);
    deskproxy_log_append(files_path, &files_record);
    CHECK_EQ_I64(test, files_size(), 10485760);
    files_end();
}

static void files_log_room_for_allowed(ctest_t *test) {
    static const deskproxy_record refused = {{"shop.example", 12u}, 443u, DESKPROXY_NOT_LISTED};
    CHECK(test, files_begin());
    CHECK(test, files_make_long(8388608 - 57));
    deskproxy_log_append(files_path, &refused);
    CHECK_EQ_I64(test, files_size(), 8388608);
    deskproxy_log_append(files_path, &refused);
    CHECK_EQ_I64(test, files_size(), 8388608);
    deskproxy_log_append(files_path, &files_record);
    CHECK_EQ_I64(test, files_size(), 8388608 + 46);
    files_end();
}

static void files_log_unwritable(ctest_t *test) {
    CHECK(test, files_begin());
    deskproxy_log_append(files_folder, &files_record);
    CHECK_EQ_I64(test, files_size(), -1);
    files_end();
}

static bool files_write_lines(void) {
    for (uint32_t index = 0; index < FILES_LINES; index++) {
        deskproxy_log_append(files_path, &files_record);
    }
    return true;
}

static uint32_t files_whole_lines(size_t length) {
    static const char ending[] = "Z shop.example 443 allowed\n";
    size_t each = FILES_LINE;
    uint32_t whole = 0;
    for (size_t start = 0; start + each <= length; start += each) {
        const char *tail = files_bytes + start + each - (sizeof ending - 1u);
        whole += strncmp(tail, ending, sizeof ending - 1u) == 0 ? 1u : 0u;
    }
    return whole;
}

static void files_log_many_writers(ctest_t *test) {
    pid_t writers[FILES_WRITERS];
    CHECK(test, files_begin());
    for (size_t index = 0; index < FILES_WRITERS; index++) {
        writers[index] = fork();
        if (writers[index] == 0) {
            _exit(files_write_lines() ? 0 : 1);
        }
        CHECK(test, writers[index] > 0);
    }
    for (size_t index = 0; index < FILES_WRITERS; index++) {
        CHECK_EQ_I64(test, waitpid(writers[index], NULL, 0), writers[index]);
    }
    CHECK_EQ_U64(test, files_whole_lines(files_read()), 400u);
    CHECK_EQ_I64(test, files_size(), 400 * 46);
    files_end();
}

CTEST_SUITE("deskproxy_files", {"hosts_load", files_hosts_load}, {"hosts_missing", files_hosts_missing},
            {"hosts_too_big", files_hosts_too_big}, {"log_line", files_log_line}, {"log_limit", files_log_limit},
            {"log_room_for_allowed", files_log_room_for_allowed},
            {"log_unwritable", files_log_unwritable}, {"log_many_writers", files_log_many_writers})

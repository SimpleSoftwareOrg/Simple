#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "apps/factory/said/said_run.h"
#include "ctest/ctest.h"
#include "lib/fmt/said/said.h"
#include "lib/fmt/sha256/sha256.h"

extern char *mkdtemp(char *template_name);

enum { PATH_BYTES = 352, DIR_BYTES = 256 };

static const char fake[] = "fake-model-key-0123456789>?";
static const char half_one[] = "{\"type\":\"text\",\"part\":{\"text\":\"The key is fake-model";
static const char half_two[] = "-key-0123456789>? here\"}}\n";
static const char clean[] = "{\"type\":\"text\",\"part\":{\"text\":\"All is done.\"}}\n";
static const char changed[] = "{\"type\":\"text\",\"part\":{\"text\":\"All is dune.\"}}\n";
static const char rest_of_a_row[] = "the rest of a row that began earlier\"}}\n";

static char dir[DIR_BYTES];
static char key_path[PATH_BYTES];
static char list_path[PATH_BYTES];
static char one_path[PATH_BYTES];
static char two_path[PATH_BYTES];
static char room[SAID_BYTES_MAX + 1];
static char list[SAID_LIST_MAX];
static uint32_t chunks;
static core_buf_t into;

static void join(char *path, const char *name) {
    core_buf_t text;
    (void)core_buf_init(&text, path, PATH_BYTES);
    core_buf_put_str(&text, core_str_from_cstr(dir));
    core_buf_put_char(&text, '/');
    core_buf_put_str(&text, core_str_from_cstr(name));
}

static bool put_file(const char *path, const void *bytes, size_t len) {
    FILE *file = fopen(path, "wb");
    bool written;
    if (file == NULL) return false;
    written = fwrite(bytes, 1, len, file) == len;
    return fclose(file) == 0 && written;
}

static bool put_list(uint8_t whole) {
    const said_list_head head = {.mark = said_list_mark, .chunks = chunks & UINT16_MAX, .whole = whole, .ended = 1};
    memcpy(list, &head, sizeof head);
    return put_file(list_path, list, SAID_LIST_HEAD + (size_t)chunks * SAID_HASH_BYTES);
}

static bool put_chunk(char *path, const char *bytes, size_t len) {
    static const char digits[] = "0123456789abcdef";
    char *hash = list + SAID_LIST_HEAD + (size_t)chunks * SAID_HASH_BYTES;
    uint8_t real[SAID_HASH_BYTES];
    char name[SAID_HASH_BYTES * 2 + 1] = {0};
    if (!sha256_of(bytes, len, real)) return false;
    memcpy(hash, real, sizeof real);
    for (size_t index = 0; index < sizeof real; index++) {
        name[index * 2u] = digits[real[index] >> 4u];
        name[index * 2u + 1u] = digits[real[index] & 15u];
    }
    chunks++;
    join(path, name);
    return put_file(path, bytes, len);
}

static bool open_store(void) {
    const char *base = getenv("TMPDIR");
    (void)snprintf(dir, sizeof dir, "%s/said.XXXXXX", base != NULL ? base : "/tmp");
    if (mkdtemp(dir) == NULL) return false;
    join(key_path, "key");
    join(list_path, "list");
    chunks = 0;
    return put_file(key_path, fake, sizeof fake - 1u);
}

static void close_store(void) {
    (void)unlink(key_path);
    (void)unlink(list_path);
    (void)unlink(one_path);
    (void)unlink(two_path);
    (void)rmdir(dir);
}

static bool run(void) {
    const said_paths paths = {.key_file = key_path, .store = dir, .list = list_path};
    (void)core_buf_init(&into, room, sizeof room);
    return said_run(&paths, &into);
}

static void t_a_message_is_read_from_the_store(ctest_t *test) {
    said_text said;
    CHECK(test, open_store() && put_chunk(one_path, clean, sizeof clean - 1u) && put_chunk(two_path, "", 0) && put_list(1));
    CHECK(test, run() && said_open(core_buf_str(&into), &said));
    CHECK(test, core_str_eq(said.message, core_str_from_cstr("All is done.")));
    close_store();
}

static void t_a_key_over_two_stored_chunks_is_hidden(ctest_t *test) {
    said_text said;
    CHECK(test, open_store() && put_chunk(one_path, half_one, sizeof half_one - 1u));
    CHECK(test, put_chunk(two_path, half_two, sizeof half_two - 1u) && put_list(1));
    CHECK(test, run() && said_open(core_buf_str(&into), &said));
    CHECK(test, said.facts.message == SAID_MESSAGE_HIDDEN && core_buf_len(&into) == sizeof said.facts);
    close_store();
}

static void check_nothing(ctest_t *test) {
    CHECK(test, !run());
    CHECK_EQ_U64(test, core_buf_len(&into), 0u);
}

static void t_nothing_is_written_when_the_check_cannot_run(ctest_t *test) {
    CHECK(test, open_store() && put_chunk(one_path, clean, sizeof clean - 1u) && put_chunk(two_path, "", 0) && put_list(1));
    CHECK(test, put_file(key_path, "short", 5));
    check_nothing(test);
    (void)unlink(key_path);
    check_nothing(test);
    CHECK(test, put_file(key_path, fake, sizeof fake - 1u) && run());
    (void)unlink(two_path);
    check_nothing(test);
    CHECK(test, put_file(two_path, "", 0) && put_file(list_path, "no list", 7));
    check_nothing(test);
    close_store();
}

static void t_a_damaged_chunk_is_refused(ctest_t *test) {
    CHECK(test, open_store() && put_chunk(one_path, clean, sizeof clean - 1u) && put_chunk(two_path, "", 0) && put_list(1));
    CHECK(test, run());
    CHECK(test, put_file(one_path, changed, sizeof changed - 1u));
    check_nothing(test);
    close_store();
}

static bool put_long_start(void) {
    for (uint32_t index = 0; index < SAID_CHUNKS_MAX - 1u; index++) {
        if (!put_chunk(one_path, rest_of_a_row, sizeof rest_of_a_row - 1u)) return false;
    }
    return true;
}

static void t_a_long_run_still_shows_its_last_message(ctest_t *test) {
    said_text said;
    CHECK(test, open_store());
    CHECK(test, put_long_start());
    CHECK(test, put_chunk(two_path, clean, sizeof clean - 1u) && put_list(0));
    CHECK(test, run() && said_open(core_buf_str(&into), &said));
    CHECK(test, said.facts.message == SAID_MESSAGE && said.facts.whole == 0u);
    CHECK(test, core_str_eq(said.message, core_str_from_cstr("All is done.")));
    close_store();
}

CTEST_SUITE("said_run", {"a_message_is_read_from_the_store", t_a_message_is_read_from_the_store},
            {"a_key_over_two_stored_chunks_is_hidden", t_a_key_over_two_stored_chunks_is_hidden},
            {"nothing_is_written_when_the_check_cannot_run", t_nothing_is_written_when_the_check_cannot_run},
            {"a_damaged_chunk_is_refused", t_a_damaged_chunk_is_refused},
            {"a_long_run_still_shows_its_last_message", t_a_long_run_still_shows_its_last_message})

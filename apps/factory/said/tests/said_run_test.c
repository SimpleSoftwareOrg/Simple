#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "apps/factory/said/said_run.h"
#include "ctest/ctest.h"
#include "lib/fmt/said/said.h"

extern char *mkdtemp(char *template_name);

enum { PATH_BYTES = 160, DIR_BYTES = 32 };

static const char fake[] = "fake-model-key-0123456789>?";
static const char half_one[] = "{\"type\":\"text\",\"part\":{\"text\":\"The key is fake-model";
static const char half_two[] = "-key-0123456789>? here\"}}\n";
static const char clean[] = "{\"type\":\"text\",\"part\":{\"text\":\"All is done.\"}}\n";
static const char name_one[] = "1111111111111111111111111111111111111111111111111111111111111111";
static const char name_two[] = "2222222222222222222222222222222222222222222222222222222222222222";

static char dir[DIR_BYTES];
static char key_path[PATH_BYTES];
static char list_path[PATH_BYTES];
static char one_path[PATH_BYTES];
static char two_path[PATH_BYTES];
static char room[SAID_BYTES_MAX + 1];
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

static bool put_list(void) {
    static char list[SAID_LIST_HEAD + 2 * SAID_HASH_BYTES];
    const said_list_head head = {.mark = said_list_mark, .chunks = 2, .whole = 1, .ended = 1};
    memcpy(list, &head, sizeof head);
    memset(list + sizeof head, 0x11, SAID_HASH_BYTES);
    memset(list + sizeof head + SAID_HASH_BYTES, 0x22, SAID_HASH_BYTES);
    return put_file(list_path, list, sizeof list);
}

static bool open_store(void) {
    static const char pattern[] = "/tmp/said.XXXXXX";
    memcpy(dir, pattern, sizeof pattern);
    if (mkdtemp(dir) == NULL) return false;
    join(key_path, "key");
    join(list_path, "list");
    join(one_path, name_one);
    join(two_path, name_two);
    return put_file(key_path, fake, sizeof fake - 1u) && put_list();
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
    CHECK(test, open_store() && put_file(one_path, clean, sizeof clean - 1u) && put_file(two_path, "", 0));
    CHECK(test, run() && said_open(core_buf_str(&into), &said));
    CHECK(test, core_str_eq(said.message, core_str_from_cstr("All is done.")));
    close_store();
}

static void t_a_key_over_two_stored_chunks_is_hidden(ctest_t *test) {
    said_text said;
    CHECK(test, open_store() && put_file(one_path, half_one, sizeof half_one - 1u) && put_file(two_path, half_two, sizeof half_two - 1u));
    CHECK(test, run() && said_open(core_buf_str(&into), &said));
    CHECK(test, said.facts.message == SAID_MESSAGE_HIDDEN && core_buf_len(&into) == sizeof said.facts);
    close_store();
}

static void check_nothing(ctest_t *test) {
    CHECK(test, !run());
    CHECK_EQ_U64(test, core_buf_len(&into), 0u);
}

static void t_nothing_is_written_when_the_check_cannot_run(ctest_t *test) {
    CHECK(test, open_store() && put_file(one_path, clean, sizeof clean - 1u) && put_file(two_path, "", 0));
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

CTEST_SUITE("said_run", {"a_message_is_read_from_the_store", t_a_message_is_read_from_the_store},
            {"a_key_over_two_stored_chunks_is_hidden", t_a_key_over_two_stored_chunks_is_hidden},
            {"nothing_is_written_when_the_check_cannot_run", t_nothing_is_written_when_the_check_cannot_run})

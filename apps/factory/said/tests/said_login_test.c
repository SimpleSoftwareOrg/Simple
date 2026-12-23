#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "apps/factory/said/said_run.h"
#include "apps/factory/said/said_work.h"
#include "apps/factory/scan/scan_login.h"
#include "ctest/ctest.h"
#include "lib/fmt/said/said.h"
#include "lib/fmt/sha256/sha256.h"

extern char *mkdtemp(char *template_name);

enum { SAID_TEST_DIR = 32, SAID_TEST_PATH = 160, SAID_TEST_LONG = 13000 };

static const char said_login_json[] =
    "{\"access_token\":\"fake-access-tok-0123456789ABCDEF\","
    "\"refresh_token\":\"fake-refresh-tk-fedcba9876543210\","
    "\"id_token\":\"eyJhbGciOiJub25lIn0.fake-id-payload-0123456789.sig01\"}";
static const char said_id_head[] = "eyJhbGciOiJub25lIn0";
static const char said_part_one[] = "{\"type\":\"text\",\"part\":{\"text\":\"leak fake-access-";
static const char said_part_two[] = "tok-0123456789ABCDEF\"}}\n";
static const char said_clean_msg[] = "{\"type\":\"text\",\"part\":{\"text\":\"eyJhbGciOiJub25lIn0 only\"}}\n";

static char said_dir[SAID_TEST_DIR];
static char said_login_path[SAID_TEST_PATH];
static char said_list_path[SAID_TEST_PATH];
static char said_chunk_one[SAID_TEST_PATH];
static char said_chunk_two[SAID_TEST_PATH];
static char said_list_buf[SAID_LIST_MAX];
static char said_out_buf[SAID_BYTES_MAX + 1];
static char said_long_buf[SAID_TEST_LONG];
static char said_line_buf[512];
static uint32_t said_chunk_count;
static core_buf_t said_out_core;
static scan_login_room said_login_buf;
static scan_tokens said_token_set;
static said_work said_unit_work;
static said_text said_parsed;

static void said_join_path(char *dst, const char *name) {
    (void)snprintf(dst, SAID_TEST_PATH, "%s/%s", said_dir, name);
}

static bool said_write_bytes(const char *path, const void *bytes, size_t len) {
    FILE *file = fopen(path, "wb");
    bool written;
    if (file == NULL) return false;
    written = fwrite(bytes, 1, len, file) == len;
    return fclose(file) == 0 && written;
}

static bool said_write_list(void) {
    const said_list_head head = {.mark = said_list_mark, .chunks = said_chunk_count & UINT16_MAX, .whole = 1, .ended = 1};
    memcpy(said_list_buf, &head, sizeof head);
    return said_write_bytes(said_list_path, said_list_buf, SAID_LIST_HEAD + (size_t)said_chunk_count * SAID_HASH_BYTES);
}

static bool said_write_chunk(char *path, const char *bytes, size_t len) {
    static const char hex[] = "0123456789abcdef";
    char *hash = said_list_buf + SAID_LIST_HEAD + (size_t)said_chunk_count * SAID_HASH_BYTES;
    uint8_t digest[SAID_HASH_BYTES];
    char name[SAID_HASH_BYTES * 2 + 1] = {0};
    if (!sha256_of(bytes, len, digest)) return false;
    memcpy(hash, digest, sizeof digest);
    for (size_t idx = 0; idx < sizeof digest; idx++) {
        name[idx * 2u] = hex[digest[idx] >> 4u];
        name[idx * 2u + 1u] = hex[digest[idx] & 15u];
    }
    said_chunk_count++;
    said_join_path(path, name);
    return said_write_bytes(path, bytes, len);
}

static bool said_open_dir(void) {
    (void)snprintf(said_dir, sizeof said_dir, "%s", "/tmp/said-agy-XXXXXX");
    if (mkdtemp(said_dir) == NULL) return false;
    said_join_path(said_login_path, "login.json");
    said_join_path(said_list_path, "list");
    said_chunk_count = 0;
    return said_write_bytes(said_login_path, said_login_json, sizeof said_login_json - 1u);
}

static void said_close_dir(void) {
    (void)unlink(said_login_path);
    (void)unlink(said_list_path);
    (void)unlink(said_chunk_one);
    (void)unlink(said_chunk_two);
    (void)rmdir(said_dir);
}

static bool said_run_login(void) {
    const said_paths paths = {.key_file = said_login_path, .store = said_dir, .list = said_list_path, .agy_login = true};
    (void)core_buf_init(&said_out_core, said_out_buf, sizeof said_out_buf);
    return said_run(&paths, &said_out_core);
}

static void said_unit_begin(ctest_t *test) {
    const said_list_head head = {.mark = said_list_mark, .whole = 1, .ended = 1};
    CHECK(test, scan_login_take((const unsigned char *)said_login_json, sizeof said_login_json - 1u, &said_login_buf, &said_token_set));
    said_begin_tokens(&said_unit_work, &said_token_set, &head);
}

static bool said_unit_finish(void) {
    (void)core_buf_init(&said_out_core, said_out_buf, sizeof said_out_buf);
    return said_finish(&said_unit_work, &said_out_core) && said_open(core_buf_str(&said_out_core), &said_parsed);
}

static void said_feed_msg(const char *body) {
    size_t len = (size_t)snprintf(said_line_buf, sizeof said_line_buf, "{\"type\":\"text\",\"part\":{\"text\":\"%s\"}}\n", body);
    said_feed(&said_unit_work, said_line_buf, len);
}

static void said_feed_cmd(const char *cmd) {
    size_t len = (size_t)snprintf(said_line_buf, sizeof said_line_buf,
                                  "{\"type\":\"tool_use\",\"part\":{\"tool\":\"shell\",\"state\":{\"input\":{\"command\":\"%s\"}}}}\n", cmd);
    said_feed(&said_unit_work, said_line_buf, len);
}

static void t_said_login_each_token_and_renewed_hides_message(ctest_t *test) {
    static const char *const secrets[] = {
        "fake-access-tok-0123456789ABCDEF",
        "fake-refresh-tk-fedcba9876543210",
        "fake-id-payload-0123456789.sig01",
        "ya29.AbCdEfGhIjKlMnOp",
        "1//0AbCdEfGhIjKlMnOpQrStUvWx"
    };
    for (size_t idx = 0; idx < sizeof secrets / sizeof secrets[0]; idx++) {
        said_unit_begin(test);
        said_feed_msg(secrets[idx]);
        CHECK(test, said_unit_finish());
        CHECK_EQ_U64(test, said_parsed.facts.message, SAID_MESSAGE_HIDDEN);
        CHECK_EQ_U64(test, said_parsed.message.len, 0u);
    }
    said_unit_begin(test);
    said_feed_msg(said_id_head);
    CHECK(test, said_unit_finish());
    CHECK_EQ_U64(test, said_parsed.facts.message, SAID_MESSAGE);
}

static void t_said_login_hidden_commands_and_count(ctest_t *test) {
    static const char *const cmds[] = {
        "echo ok",
        "curl fake-access-tok-0123456789ABCDEF",
        "curl fake-refresh-tk-fedcba9876543210",
        "curl fake-id-payload-0123456789.sig01",
        "curl ya29.AbCdEfGhIjKlMnOp",
        "curl 1//0AbCdEfGhIjKlMnOpQrStUvWx",
        "echo eyJhbGciOiJub25lIn0"
    };
    uint32_t hidden_count = 0;
    said_command command;
    core_str_t text;
    said_unit_begin(test);
    for (size_t idx = 0; idx < sizeof cmds / sizeof cmds[0]; idx++) said_feed_cmd(cmds[idx]);
    CHECK(test, said_unit_finish());
    CHECK_EQ_U64(test, said_parsed.facts.commands, 7u);
    while (said_next(&said_parsed, &command, &text)) {
        if (command.hidden == 1u) {
            hidden_count++;
            CHECK_EQ_U64(test, text.len, 0u);
        }
    }
    CHECK_EQ_U64(test, hidden_count, 5u);
}

static void t_said_login_past_clip_and_across_chunks(ctest_t *test) {
    static const char start[] =
        "{\"event\":\"step_update\",\"step_update\":{\"step_index\":1,\"state\":\"ACTIVE\",\"step_type\":\"agent_response\",\"text_delta\":\"";
    said_unit_begin(test);
    memset(said_long_buf, 'a', SAID_TEST_LONG);
    said_feed(&said_unit_work, start, sizeof start - 1u);
    said_feed(&said_unit_work, said_long_buf, SAID_TEST_LONG);
    said_feed(&said_unit_work, "ya29.AbCdEfGhIjKlMnOp\"}}\n", 25u);
    CHECK(test, said_unit_finish());
    CHECK_EQ_U64(test, said_parsed.facts.message, SAID_MESSAGE_HIDDEN);
    CHECK(test, said_open_dir() && said_write_chunk(said_chunk_one, said_part_one, sizeof said_part_one - 1u));
    CHECK(test, said_write_chunk(said_chunk_two, said_part_two, sizeof said_part_two - 1u) && said_write_list());
    CHECK(test, said_run_login() && said_open(core_buf_str(&said_out_core), &said_parsed));
    CHECK_EQ_U64(test, said_parsed.facts.message, SAID_MESSAGE_HIDDEN);
    said_close_dir();
}

static bool said_run_refused(void) {
    return !said_run_login() && core_buf_len(&said_out_core) == 0u;
}

static void t_said_login_store_clean_and_bad_login(ctest_t *test) {
    CHECK(test, said_open_dir());
    CHECK(test, said_write_chunk(said_chunk_one, said_clean_msg, sizeof said_clean_msg - 1u));
    CHECK(test, said_write_chunk(said_chunk_two, "", 0u));
    CHECK(test, said_write_list());
    CHECK(test, said_run_login());
    CHECK(test, said_open(core_buf_str(&said_out_core), &said_parsed));
    CHECK_EQ_U64(test, said_parsed.facts.message, SAID_MESSAGE);
    CHECK(test, said_write_bytes(said_login_path, "{\"access_token\":\"fake-access-tok-0123456789ABCDEF\"}", 51u));
    CHECK(test, said_run_refused());
    (void)unlink(said_login_path);
    CHECK(test, said_run_refused());
    said_close_dir();
}

CTEST_SUITE("said_login", {"said_login_each_token_and_renewed_hides_message", t_said_login_each_token_and_renewed_hides_message},
            {"said_login_hidden_commands_and_count", t_said_login_hidden_commands_and_count},
            {"said_login_past_clip_and_across_chunks", t_said_login_past_clip_and_across_chunks},
            {"said_login_store_clean_and_bad_login", t_said_login_store_clean_and_bad_login})

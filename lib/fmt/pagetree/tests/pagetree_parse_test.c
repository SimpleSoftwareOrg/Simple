#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/pagetree/pagetree.h"

enum {
    PAGETREE_TEST_BIG_CAP = 1048577 + 16
};

static pagetree_reader pagetree_parse_reader;
static pagetree_doc pagetree_parse_doc;
static char pagetree_parse_big_buf[PAGETREE_TEST_BIG_CAP];

static core_str_t pagetree_parse_str(const char *text) {
    return core_str_from_cstr(text);
}

static pagetree_code pagetree_parse_run(const char *text) {
    return pagetree_parse(&pagetree_parse_reader, &pagetree_parse_doc, pagetree_parse_str(text));
}

static size_t pagetree_parse_append_str(char *buf, size_t pos, const char *text) {
    size_t len = strlen(text);
    memcpy(buf + pos, text, len);
    return pos + len;
}

static size_t pagetree_parse_append_fill(char *buf, size_t pos, char ch_val, size_t count) {
    memset(buf + pos, (unsigned char)ch_val, count);
    return pos + count;
}

static void pagetree_parse_build_padded_line(char *buf, size_t total_len, const char *base, size_t *out_len) {
    size_t base_len = strlen(base);
    size_t pad = total_len - base_len;
    size_t pos = pagetree_parse_append_str(buf, 0u, base);
    pos = pagetree_parse_append_fill(buf, pos, ' ', pad);
    *out_len = pos;
}

static void pagetree_parse_check_unusable(ctest_t *test) {
    uint32_t ask_val = 999u;
    uint32_t count_val = 999u;
    CHECK(test, !pagetree_ask(&pagetree_parse_doc, &ask_val));
    CHECK(test, !pagetree_item_count(&pagetree_parse_doc, &count_val));
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_parse_doc, NULL, NULL).status, 4);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_parse_doc, PAGETREE_ROLE_BUTTON, pagetree_parse_str("Go")).status, 4);
    CHECK_EQ_I64(test, pagetree_text_equal(&pagetree_parse_doc, 0u, pagetree_parse_str("x")).status, 3);
    CHECK(test, !pagetree_host_is(&pagetree_parse_doc, pagetree_parse_str("form.test.example")));
    CHECK(test, !pagetree_path_starts(&pagetree_parse_doc, pagetree_parse_str("/")));
}

static void pagetree_test_valid_sample_and_ask(ctest_t *test) {
    const char *sample =
        "{\"page\":2,\"ask\":7,\"url\":\"https://form.test.example/new\",\"items\":3}\n"
        "{\"role\":\"entry\",\"name\":\"Title\",\"box\":[94,121,655,30],\"focused\":true,\"editable\":true,\"text\":\"Hello\"}\n"
        "{\"role\":\"password\",\"name\":\"Password\",\"box\":[94,160,655,30]}\n"
        "{\"role\":\"button\",\"name\":\"Publish\",\"box\":[157,477,85,36],\"enabled\":true}\n"
        "{\"end\":3}\n";
    CHECK_EQ_I64(test, pagetree_parse_run(sample), 0);
    uint32_t ask_val = 0u;
    uint32_t count_val = 0u;
    CHECK(test, pagetree_ask(&pagetree_parse_doc, &ask_val));
    CHECK_EQ_U64(test, ask_val, 7u);
    CHECK(test, pagetree_item_count(&pagetree_parse_doc, &count_val));
    CHECK_EQ_U64(test, count_val, 3u);
    pagetree_item_info info;
    CHECK(test, pagetree_item_info_get(&pagetree_parse_doc, 0u, &info));
    CHECK_EQ_I64(test, info.role, 0);
    CHECK_EQ_U64(test, info.present_flags, 3u);
    CHECK_EQ_U64(test, info.flags, 3u);
    CHECK(test, info.has_text);
    CHECK_EQ_U64(test, info.text_len, 5u);
    CHECK(test, pagetree_item_info_get(&pagetree_parse_doc, 2u, &info));
    CHECK_EQ_I64(test, info.role, 2);
    CHECK_EQ_U64(test, info.present_flags, 4u);
    CHECK_EQ_U64(test, info.flags, 4u);
    CHECK(test, !info.has_text);
}

static void pagetree_test_ask_bounds(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_parse_run("{\"page\":2,\"ask\":0,\"url\":\"https://a.test.example/\",\"items\":0}\n{\"end\":0}\n"), 0);
    uint32_t ask_val = 5u;
    CHECK(test, pagetree_ask(&pagetree_parse_doc, &ask_val));
    CHECK_EQ_U64(test, ask_val, 0u);
    CHECK_EQ_I64(test, pagetree_parse_run("{\"page\":2,\"ask\":4294967295,\"url\":\"https://a.test.example/\",\"items\":0}\n{\"end\":0}\n"), 0);
    CHECK(test, pagetree_ask(&pagetree_parse_doc, &ask_val));
    CHECK_EQ_U64(test, ask_val, 4294967295u);
    CHECK_EQ_I64(test, pagetree_parse_run("{\"page\":2,\"ask\":4294967296,\"url\":\"https://a.test.example/\",\"items\":0}\n{\"end\":0}\n"), 10);
    pagetree_parse_check_unusable(test);
}

static void pagetree_test_all_roles_accepted_and_bad_role_refused(ctest_t *test) {
    const char *roles[15] = {
        "entry", "password", "button", "link", "check", "radio", "combo",
        "option", "heading", "text", "image", "frame", "alert", "other", "dialog"
    };
    size_t pos = pagetree_parse_append_str(
        pagetree_parse_big_buf, 0u, "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":15}\n");
    for (size_t index = 0u; index < 15u; index++) {
        pos = pagetree_parse_append_str(pagetree_parse_big_buf, pos, "{\"role\":\"");
        pos = pagetree_parse_append_str(pagetree_parse_big_buf, pos, roles[index]);
        pos = pagetree_parse_append_str(pagetree_parse_big_buf, pos, "\",\"name\":\"n\",\"box\":[0,0,10,10]}\n");
    }
    pos = pagetree_parse_append_str(pagetree_parse_big_buf, pos, "{\"end\":15}\n");
    CHECK_EQ_I64(test, pagetree_parse(&pagetree_parse_reader, &pagetree_parse_doc, (core_str_t){pagetree_parse_big_buf, pos}), 0);
    for (uint32_t index = 0u; index < 15u; index++) {
        pagetree_item_info info;
        CHECK(test, pagetree_item_info_get(&pagetree_parse_doc, index, &info));
        CHECK_EQ_I64(test, info.role, (int64_t)index);
    }
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"widget\",\"name\":\"n\",\"box\":[0,0,10,10]}\n"
        "{\"end\":1}\n"), 24);
}

static void pagetree_test_line_limit_exact_and_over(ctest_t *test) {
    size_t line_len = 0u;
    CHECK_EQ_I64(test, pagetree_begin(&pagetree_parse_reader, &pagetree_parse_doc), 0);
    pagetree_parse_build_padded_line(
        pagetree_parse_big_buf, 65536u, "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":0}", &line_len);
    CHECK_EQ_U64(test, line_len, 65536u);
    CHECK_EQ_I64(test, pagetree_feed_line(&pagetree_parse_reader, &pagetree_parse_doc, (core_str_t){pagetree_parse_big_buf, line_len}), 0);
    CHECK_EQ_I64(test, pagetree_feed_line(&pagetree_parse_reader, &pagetree_parse_doc, pagetree_parse_str("{\"end\":0}")), 0);
    CHECK_EQ_I64(test, pagetree_finish(&pagetree_parse_reader, &pagetree_parse_doc), 0);
    CHECK_EQ_I64(test, pagetree_begin(&pagetree_parse_reader, &pagetree_parse_doc), 0);
    pagetree_parse_build_padded_line(
        pagetree_parse_big_buf, 65537u, "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":0}", &line_len);
    CHECK_EQ_U64(test, line_len, 65537u);
    CHECK_EQ_I64(test, pagetree_feed_line(&pagetree_parse_reader, &pagetree_parse_doc, (core_str_t){pagetree_parse_big_buf, line_len}), 3);
    pagetree_parse_check_unusable(test);
}

static void pagetree_test_total_limit_over_stream(ctest_t *test) {
    const char *hdr = "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":15}";
    const char *item = "{\"role\":\"text\",\"name\":\"a\",\"box\":[0,0,10,10]}";
    size_t line_len = 0u;
    CHECK_EQ_I64(test, pagetree_begin(&pagetree_parse_reader, &pagetree_parse_doc), 0);
    pagetree_parse_build_padded_line(pagetree_parse_big_buf, 65536u, hdr, &line_len);
    CHECK_EQ_I64(test, pagetree_feed_line(&pagetree_parse_reader, &pagetree_parse_doc,
        (core_str_t){pagetree_parse_big_buf, line_len}), 0);
    pagetree_parse_build_padded_line(pagetree_parse_big_buf, 65536u, item, &line_len);
    for (uint32_t idx = 0u; idx < 15u; idx++) {
        CHECK_EQ_I64(test, pagetree_feed_line(&pagetree_parse_reader, &pagetree_parse_doc,
            (core_str_t){pagetree_parse_big_buf, line_len}), 0);
    }
    CHECK_EQ_I64(test, pagetree_feed_line(&pagetree_parse_reader, &pagetree_parse_doc,
        pagetree_parse_str("{\"end\":15}")), 4);
}

static void pagetree_test_total_limit_exact_stream(ctest_t *test) {
    const char *hdr = "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":14}";
    const char *item = "{\"role\":\"text\",\"name\":\"a\",\"box\":[0,0,10,10]}";
    const char *end = "{\"end\":14}";
    size_t line_len = 0u;
    CHECK_EQ_I64(test, pagetree_begin(&pagetree_parse_reader, &pagetree_parse_doc), 0);
    pagetree_parse_build_padded_line(pagetree_parse_big_buf, 65536u, hdr, &line_len);
    CHECK_EQ_I64(test, pagetree_feed_line(&pagetree_parse_reader, &pagetree_parse_doc,
        (core_str_t){pagetree_parse_big_buf, line_len}), 0);
    pagetree_parse_build_padded_line(pagetree_parse_big_buf, 65536u, item, &line_len);
    for (uint32_t idx = 0u; idx < 14u; idx++) {
        CHECK_EQ_I64(test, pagetree_feed_line(&pagetree_parse_reader, &pagetree_parse_doc,
            (core_str_t){pagetree_parse_big_buf, line_len}), 0);
    }
    pagetree_parse_build_padded_line(pagetree_parse_big_buf, 65536u, end, &line_len);
    CHECK_EQ_I64(test, pagetree_feed_line(&pagetree_parse_reader, &pagetree_parse_doc,
        (core_str_t){pagetree_parse_big_buf, line_len}), 0);
    CHECK_EQ_I64(test, pagetree_finish(&pagetree_parse_reader, &pagetree_parse_doc), 0);
}

static size_t pagetree_parse_build_total_buf(size_t extra_bytes) {
    const char *hdr = "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":14}";
    const char *item = "{\"role\":\"text\",\"name\":\"a\",\"box\":[0,0,10,10]}";
    const char *end = "{\"end\":14}";
    size_t pos = pagetree_parse_append_str(pagetree_parse_big_buf, 0u, hdr);
    pos = pagetree_parse_append_fill(pagetree_parse_big_buf, pos, ' ', 65535u - strlen(hdr));
    pagetree_parse_big_buf[pos] = '\n';
    pos++;
    for (uint32_t idx = 0u; idx < 14u; idx++) {
        size_t start = pos;
        pos = pagetree_parse_append_str(pagetree_parse_big_buf, pos, item);
        pos = pagetree_parse_append_fill(pagetree_parse_big_buf, pos, ' ', 65535u - (pos - start));
        pagetree_parse_big_buf[pos] = '\n';
        pos++;
    }
    size_t used = pos + strlen(end) + 1u;
    size_t pad = 1048576u - used + extra_bytes;
    pos = pagetree_parse_append_str(pagetree_parse_big_buf, pos, end);
    pos = pagetree_parse_append_fill(pagetree_parse_big_buf, pos, ' ', pad);
    pagetree_parse_big_buf[pos] = '\n';
    return pos + 1u;
}

static void pagetree_test_total_limit_exact_and_over_buffer(ctest_t *test) {
    size_t len = pagetree_parse_build_total_buf(0u);
    CHECK_EQ_U64(test, len, 1048576u);
    CHECK_EQ_I64(test, pagetree_parse(&pagetree_parse_reader, &pagetree_parse_doc, (core_str_t){pagetree_parse_big_buf, len}), 0);
    len = pagetree_parse_build_total_buf(1u);
    CHECK_EQ_U64(test, len, 1048577u);
    CHECK_EQ_I64(test, pagetree_parse(&pagetree_parse_reader, &pagetree_parse_doc, (core_str_t){pagetree_parse_big_buf, len}), 4);
    pagetree_parse_check_unusable(test);
}

static size_t pagetree_parse_build_items(uint32_t header_items, uint32_t actual_items, uint32_t end_items) {
    size_t pos = pagetree_parse_append_str(pagetree_parse_big_buf, 0u, "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":");
    pos = pagetree_parse_append_str(pagetree_parse_big_buf, pos, header_items == 2000u ? "2000}\n" : "2001}\n");
    for (uint32_t idx = 0u; idx < actual_items; idx++) {
        pos = pagetree_parse_append_str(pagetree_parse_big_buf, pos, "{\"role\":\"other\",\"name\":\"a\",\"box\":[0,0,10,10]}\n");
    }
    pos = pagetree_parse_append_str(pagetree_parse_big_buf, pos, "{\"end\":");
    pos = pagetree_parse_append_str(pagetree_parse_big_buf, pos, end_items == 2000u ? "2000}\n" : "2001}\n");
    return pos;
}

static void pagetree_test_items_limit_2000_and_2001(ctest_t *test) {
    size_t len = pagetree_parse_build_items(2000u, 2000u, 2000u);
    CHECK_EQ_I64(test, pagetree_parse(&pagetree_parse_reader, &pagetree_parse_doc, (core_str_t){pagetree_parse_big_buf, len}), 0);
    uint32_t count_val = 0u;
    CHECK(test, pagetree_item_count(&pagetree_parse_doc, &count_val));
    CHECK_EQ_U64(test, count_val, 2000u);
    len = pagetree_parse_build_items(2001u, 2001u, 2001u);
    CHECK_EQ_I64(test, pagetree_parse(&pagetree_parse_reader, &pagetree_parse_doc, (core_str_t){pagetree_parse_big_buf, len}), 22);
    len = pagetree_parse_build_items(2000u, 2001u, 2000u);
    CHECK_EQ_I64(test, pagetree_parse(&pagetree_parse_reader, &pagetree_parse_doc, (core_str_t){pagetree_parse_big_buf, len}), 21);
}

static size_t pagetree_parse_build_text_items(size_t last_len) {
    size_t pos = pagetree_parse_append_str(pagetree_parse_big_buf, 0u, "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":5}\n");
    for (uint32_t idx = 0u; idx < 4u; idx++) {
        pos = pagetree_parse_append_str(pagetree_parse_big_buf, pos, "{\"role\":\"entry\",\"name\":\"f\",\"box\":[0,0,10,10],\"text\":\"");
        pos = pagetree_parse_append_fill(pagetree_parse_big_buf, pos, 'a', 65000u);
        pos = pagetree_parse_append_str(pagetree_parse_big_buf, pos, "\"}\n");
    }
    pos = pagetree_parse_append_str(pagetree_parse_big_buf, pos, "{\"role\":\"entry\",\"name\":\"g\",\"box\":[0,0,10,10],\"text\":\"");
    pos = pagetree_parse_append_fill(pagetree_parse_big_buf, pos, 'b', last_len);
    pos = pagetree_parse_append_str(pagetree_parse_big_buf, pos, "\"}\n{\"end\":5}\n");
    return pos;
}

static void pagetree_test_text_limit_262144_and_262145(ctest_t *test) {
    size_t len = pagetree_parse_build_text_items(2144u);
    CHECK_EQ_I64(test, pagetree_parse(&pagetree_parse_reader, &pagetree_parse_doc, (core_str_t){pagetree_parse_big_buf, len}), 0);
    CHECK_EQ_U64(test, pagetree_parse_doc.text_used, 262144u);
    len = pagetree_parse_build_text_items(2145u);
    CHECK_EQ_I64(test, pagetree_parse(&pagetree_parse_reader, &pagetree_parse_doc, (core_str_t){pagetree_parse_big_buf, len}), 23);
    pagetree_parse_check_unusable(test);
}

static size_t pagetree_parse_build_named_item(size_t name_len, size_t *name_offset_out) {
    size_t pos = pagetree_parse_append_str(
        pagetree_parse_big_buf, 0u,
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"");
    *name_offset_out = pos;
    pos = pagetree_parse_append_fill(pagetree_parse_big_buf, pos, 'k', name_len);
    pos = pagetree_parse_append_str(pagetree_parse_big_buf, pos, "\",\"box\":[0,0,10,10]}\n{\"end\":1}\n");
    return pos;
}

static void pagetree_test_name_limit_256_and_257(ctest_t *test) {
    size_t name_off = 0u;
    size_t pos = pagetree_parse_build_named_item(256u, &name_off);
    CHECK_EQ_I64(test, pagetree_parse(&pagetree_parse_reader, &pagetree_parse_doc,
        (core_str_t){pagetree_parse_big_buf, pos}), 0);
    pagetree_item_info info;
    CHECK(test, pagetree_item_info_get(&pagetree_parse_doc, 0u, &info));
    CHECK_EQ_U64(test, info.name_len, 256u);
    CHECK_EQ_U64(test, info.name_flags, 0u);
    pos = pagetree_parse_build_named_item(257u, &name_off);
    CHECK_EQ_I64(test, pagetree_parse(&pagetree_parse_reader, &pagetree_parse_doc,
        (core_str_t){pagetree_parse_big_buf, pos}), 0);
    CHECK(test, pagetree_item_info_get(&pagetree_parse_doc, 0u, &info));
    CHECK_EQ_U64(test, info.name_len, 0u);
    CHECK_EQ_U64(test, info.name_flags, 1u);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_parse_doc, PAGETREE_ROLE_BUTTON,
        (core_str_t){pagetree_parse_big_buf + name_off, 257u}).status, 0);
}

static void pagetree_test_framing_and_cut_refusals(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_parse_run(""), 2);
    CHECK_EQ_I64(test, pagetree_parse_run("{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":0}\n{\"end\":0}"), 5);
    CHECK_EQ_I64(test, pagetree_parse_run("{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":0}\r\n{\"end\":0}\n"), 6);
    CHECK_EQ_I64(test, pagetree_parse_run("{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":0}\n"), 19);
    CHECK_EQ_I64(test, pagetree_parse_run("{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":0}\n{\"end\":0}\n{\"end\":0}\n"), 20);
    CHECK_EQ_I64(test, pagetree_parse_run("{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":0}\n{\"cut\":true}\n"), 28);
    pagetree_parse_check_unusable(test);
    CHECK_EQ_I64(test, pagetree_parse_run("{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":0}\n{\"cut\":false}\n"), 27);
    CHECK_EQ_I64(test, pagetree_begin(&pagetree_parse_reader, &pagetree_parse_doc), 0);
    CHECK_EQ_I64(test, pagetree_finish(&pagetree_parse_reader, &pagetree_parse_doc), 18);
    CHECK_EQ_I64(test, pagetree_parse_run("{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":0}\n{\"end\":0} {}\n"), 7);
    CHECK_EQ_I64(test, pagetree_parse_run("[]\n"), 11);
}

static void pagetree_test_structure_counts_and_second_page(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":1,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":0}\n{\"end\":0}\n"), 16);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":3,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":0}\n{\"end\":0}\n"), 16);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":0,\"extra\":1}\n{\"end\":0}\n"), 12);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":0,\"ask\":2}\n{\"end\":0}\n"), 13);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\"}\n{\"end\":0}\n"), 14);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"page\":2,\"ask\":2,\"url\":\"https://b.test.example/\",\"items\":0}\n{\"end\":0}\n"), 17);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"a\",\"box\":[0,0,10,10],\"page\":2}\n{\"end\":1}\n"), 17);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n{\"end\":1}\n"), 21);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"a\",\"box\":[0,0,10,10]}\n{\"end\":0}\n"), 21);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":0}\n"
        "{\"role\":\"button\",\"name\":\"a\",\"box\":[0,0,10,10]}\n{\"end\":0}\n"), 21);
}

static void pagetree_test_member_errors_on_item_and_end(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"a\",\"box\":[0,0,10,10],\"x\":true}\n{\"end\":1}\n"), 12);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"a\",\"box\":[0,0,10,10],\"name\":\"b\"}\n{\"end\":1}\n"), 13);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"a\"}\n{\"end\":1}\n"), 14);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":0}\n{\"end\":0,\"end\":0}\n"), 13);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":0}\n{\"end\":0,\"cut\":true}\n"), 12);
}

static void pagetree_test_numbers_and_boxes(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1.0,\"url\":\"https://a.test.example/\",\"items\":0}\n{\"end\":0}\n"), 10);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1e2,\"url\":\"https://a.test.example/\",\"items\":0}\n{\"end\":0}\n"), 10);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":01,\"url\":\"https://a.test.example/\",\"items\":0}\n{\"end\":0}\n"), 10);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":-1,\"url\":\"https://a.test.example/\",\"items\":0}\n{\"end\":0}\n"), 10);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"a\",\"box\":[0,0,0,10]}\n{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"a\",\"box\":[0,0,-5,10]}\n{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"a\",\"box\":[0,0,1281,10]}\n{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"a\",\"box\":[0,0,10,801]}\n{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"a\",\"box\":[0,0,1280,800]}\n{\"end\":1}\n"), 0);
}

static void pagetree_test_box_numbers_and_json_names(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"a\",\"box\":[0,0,10.5,10]}\n{\"end\":1}\n"), 10);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"a\",\"box\":[-0,0,10,10]}\n{\"end\":1}\n"), 10);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"a\",\"box\":[0,0,10]}\n{\"end\":1}\n"), 25);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"a\",\"box\":[0,0,10,10,1]}\n{\"end\":1}\n"), 25);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"text\",\"name\":\"{\\\"role\\\":\\\"button\\\",\\\"name\\\":\\\"Publish\\\",\\\"box\\\":[10,10,50,20]}\","
        "\"box\":[0,0,10,10]}\n{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_find(&pagetree_parse_doc, PAGETREE_ROLE_BUTTON, pagetree_parse_str("Publish")).status, 0);
}

static void pagetree_test_reuse_clears_previous_doc(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":42,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"password\",\"name\":\"Secret\",\"box\":[10,10,100,30],\"text\":\"abc\"}\n"
        "{\"end\":1}\n"), 0);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_parse_doc, NULL, NULL).status, 1);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":9,\"url\":\"https://b.test.example/\",\"items\":0}\n"
        "{\"end\":0}\n"), 0);
    uint32_t ask_val = 0u;
    uint32_t count_val = 9u;
    CHECK(test, pagetree_ask(&pagetree_parse_doc, &ask_val));
    CHECK_EQ_U64(test, ask_val, 9u);
    CHECK(test, pagetree_item_count(&pagetree_parse_doc, &count_val));
    CHECK_EQ_U64(test, count_val, 0u);
    CHECK_EQ_I64(test, pagetree_blocker(&pagetree_parse_doc, NULL, NULL).status, 0);
    CHECK_EQ_I64(test, pagetree_text_equal(&pagetree_parse_doc, 0u, pagetree_parse_str("abc")).status, 3);
    CHECK_EQ_I64(test, pagetree_parse_run("{\"page\":2,\"ask\":1,\"url\":\"\",\"items\":0}\n{\"end\":0}\n"), 26);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"a\",\"box\":[0,0,10,10],\"enabled\":\"yes\"}\n{\"end\":1}\n"), 15);
    static const char bad_utf8[] = "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\xFF\",\"items\":0}\n{\"end\":0}\n";
    CHECK_EQ_I64(test, pagetree_parse(&pagetree_parse_reader, &pagetree_parse_doc,
        (core_str_t){bad_utf8, sizeof bad_utf8 - 1u}), 8);
    CHECK_EQ_I64(test, pagetree_parse_run(
        "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":1}\n"
        "{\"role\":\"button\",\"name\":\"a\",\"box\":[[0]]}\n{\"end\":1}\n"), 9);
}

static void pagetree_test_null_and_sticky_errors(ctest_t *test) {
    CHECK_EQ_I64(test, pagetree_begin(NULL, &pagetree_parse_doc), 1);
    CHECK_EQ_I64(test, pagetree_begin(&pagetree_parse_reader, NULL), 1);
    CHECK_EQ_I64(test, pagetree_feed_line(NULL, &pagetree_parse_doc, pagetree_parse_str("{}")), 1);
    CHECK_EQ_I64(test, pagetree_finish(NULL, &pagetree_parse_doc), 1);
    CHECK_EQ_I64(test, pagetree_begin(&pagetree_parse_reader, &pagetree_parse_doc), 0);
    CHECK_EQ_I64(test, pagetree_feed_line(&pagetree_parse_reader, &pagetree_parse_doc, pagetree_parse_str("")), 2);
    CHECK_EQ_I64(test, pagetree_feed_line(&pagetree_parse_reader, &pagetree_parse_doc,
        pagetree_parse_str("{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":0}")), 2);
    CHECK_EQ_I64(test, pagetree_finish(&pagetree_parse_reader, &pagetree_parse_doc), 2);
    CHECK_EQ_I64(test, pagetree_begin(&pagetree_parse_reader, &pagetree_parse_doc), 0);
    CHECK_EQ_I64(test, pagetree_feed_line(&pagetree_parse_reader, &pagetree_parse_doc,
        pagetree_parse_str("{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":0}\n")), 6);
}

CTEST_SUITE("pagetree_parse",
    {"valid_sample_and_ask", pagetree_test_valid_sample_and_ask},
    {"ask_bounds", pagetree_test_ask_bounds},
    {"all_roles_accepted_and_bad_role_refused", pagetree_test_all_roles_accepted_and_bad_role_refused},
    {"line_limit_exact_and_over", pagetree_test_line_limit_exact_and_over},
    {"total_limit_exact_stream", pagetree_test_total_limit_exact_stream},
    {"total_limit_over_stream", pagetree_test_total_limit_over_stream},
    {"total_limit_exact_and_over_buffer", pagetree_test_total_limit_exact_and_over_buffer},
    {"items_limit_2000_and_2001", pagetree_test_items_limit_2000_and_2001},
    {"text_limit_262144_and_262145", pagetree_test_text_limit_262144_and_262145},
    {"name_limit_256_and_257", pagetree_test_name_limit_256_and_257},
    {"framing_and_cut_refusals", pagetree_test_framing_and_cut_refusals},
    {"structure_counts_and_second_page", pagetree_test_structure_counts_and_second_page},
    {"member_errors_on_item_and_end", pagetree_test_member_errors_on_item_and_end},
    {"numbers_and_boxes", pagetree_test_numbers_and_boxes},
    {"box_numbers_and_json_names", pagetree_test_box_numbers_and_json_names},
    {"reuse_clears_previous_doc", pagetree_test_reuse_clears_previous_doc},
    {"null_and_sticky_errors", pagetree_test_null_and_sticky_errors})

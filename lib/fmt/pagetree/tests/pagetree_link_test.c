#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/pagetree/pagetree.h"

enum { PTLINK_ROOM = 524288, PTLINK_LINE = 4096 };

typedef struct ptlink_case {
    const char *to;
    int64_t want;
} ptlink_case;

static pagetree_reader ptlink_reader;
static pagetree_doc ptlink_doc;
static char ptlink_page[PTLINK_ROOM];
static size_t ptlink_used;

static void ptlink_add(const char *part) {
    size_t len = strlen(part);
    memcpy(ptlink_page + ptlink_used, part, len);
    ptlink_used += len;
}

static void ptlink_fill(char byte, size_t count) {
    memset(ptlink_page + ptlink_used, byte, count);
    ptlink_used += count;
}

static void ptlink_begin(const char *items) {
    ptlink_used = 0u;
    ptlink_add("{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":");
    ptlink_add(items);
    ptlink_add("}\n");
}

static int64_t ptlink_end(const char *items) {
    ptlink_add("{\"end\":");
    ptlink_add(items);
    ptlink_add("}\n");
    core_str_t page = {ptlink_page, ptlink_used};
    return pagetree_parse(&ptlink_reader, &ptlink_doc, page);
}

static void ptlink_item(const char *role, const char *to) {
    ptlink_add("{\"role\":\"");
    ptlink_add(role);
    ptlink_add("\",\"name\":\"Clubs\",\"box\":[1,2,3,4],\"to\":\"");
    ptlink_add(to);
    ptlink_add("\"}\n");
}

static int64_t ptlink_one(const char *role, const char *to) {
    ptlink_begin("1");
    ptlink_item(role, to);
    return ptlink_end("1");
}

static int64_t ptlink_leads(uint32_t index, const char *host, const char *path) {
    pagetree_host_list hosts = {1u, {core_str_from_cstr(host)}};
    return pagetree_link_leads(&ptlink_doc, index, &hosts, core_str_from_cstr(path));
}

static void ptlink_test_addresses_taken(ctest_t *test) {
    static const char *const taken[] = {"https://a.test.example", "https://a.test.example/", "http://a.test.example/x",
                                        "https://form.example/a/b:c;d=e&f%20g", "http://plain.example/", "https://x/..",
                                        "https://a/@name", "https://a.example/@u/b@c"};
    for (size_t index = 0u; index < sizeof taken / sizeof taken[0]; index++) {
        CHECK_EQ_I64(test, ptlink_one("link", taken[index]), PAGETREE_OK);
        pagetree_item_info info = {0};
        CHECK(test, pagetree_item_info_get(&ptlink_doc, 0u, &info));
        CHECK(test, info.has_to);
        CHECK_EQ_U64(test, info.to_len, strlen(taken[index]));
    }
}

static void ptlink_test_addresses_refused(ctest_t *test) {
    static const char *const refused[] = {
        "", "https://", "ftp://a.example/", "javascript:alert(1)", "mailto:a@a.example", "//a.example/", "HTTPS://a.example/",
        "https:/a.example/", "https://A.example/", "https://a.example:443/", "https://a.example:8/", "https://u@a.example/",
        "https://u:p@a.example/", "https://a@b/", "https://a@b", "https://a?x=@b", "https://a\\\\@b", "https://a.example/?q",
        "https://a.example?q", "https://a.example/#f",
        "https://a.example#f", "https://a.example/a\\\\b", "https://a.example\\\\@b.example/", "https://a.example/a b",
        "https://a.example/\\u0001", "https://a.example/\\u007f", "https://a.example/\\u00e9", "https://a..example/",
        "https://a.example./", "https://-a.example/", "https://[::1]/", "https://a%2eexample/"};
    for (size_t index = 0u; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK_EQ_I64(test, ptlink_one("link", refused[index]), PAGETREE_E_BAD_LINK);
        CHECK_EQ_U64(test, ptlink_doc.item_count, 0u);
        CHECK_EQ_U64(test, ptlink_doc.text_used, 0u);
    }
}

static int64_t ptlink_sized(size_t labels, size_t last, size_t path) {
    ptlink_begin("1");
    ptlink_add("{\"role\":\"link\",\"name\":\"n\",\"box\":[1,2,3,4],\"to\":\"https://");
    for (size_t index = 0u; index < labels; index++) {
        ptlink_fill('a', 63u);
        ptlink_add(".");
    }
    ptlink_fill('b', last);
    if (path > 0u) {
        ptlink_add("/");
        ptlink_fill('c', path - 1u);
    }
    ptlink_add("\"}\n");
    return ptlink_end("1");
}

static void ptlink_test_host_and_path_limits(ctest_t *test) {
    CHECK_EQ_I64(test, ptlink_sized(3u, 61u, 0u), PAGETREE_OK);
    CHECK_EQ_I64(test, ptlink_sized(3u, 62u, 0u), PAGETREE_E_BAD_LINK);
    CHECK_EQ_I64(test, ptlink_sized(0u, 3u, PAGETREE_LINK_PATH_MAX), PAGETREE_OK);
    CHECK_EQ_I64(test, ptlink_sized(0u, 3u, PAGETREE_LINK_PATH_MAX + 1u), PAGETREE_E_BAD_LINK);
    CHECK_EQ_I64(test, ptlink_sized(3u, 61u, PAGETREE_LINK_PATH_MAX), PAGETREE_OK);
}

static void ptlink_test_only_on_a_link_and_once(ctest_t *test) {
    CHECK_EQ_I64(test, ptlink_one("button", "https://a.test.example/"), PAGETREE_E_BAD_LINK);
    CHECK_EQ_I64(test, ptlink_one("frame", "https://a.test.example/"), PAGETREE_E_BAD_LINK);
    ptlink_begin("1");
    ptlink_add("{\"to\":\"https://a.test.example/\",\"name\":\"n\",\"box\":[1,2,3,4],\"role\":\"link\"}\n");
    CHECK_EQ_I64(test, ptlink_end("1"), PAGETREE_OK);
    ptlink_begin("1");
    ptlink_add("{\"role\":\"link\",\"name\":\"n\",\"box\":[1,2,3,4],\"to\":\"https://x/\",\"to\":\"https://x/\"}\n");
    CHECK_EQ_I64(test, ptlink_end("1"), PAGETREE_E_DUP_MEMBER);
    ptlink_begin("1");
    ptlink_add("{\"role\":\"link\",\"name\":\"n\",\"box\":[1,2,3,4],\"to\":7}\n");
    CHECK_EQ_I64(test, ptlink_end("1"), PAGETREE_E_BAD_TYPE);
}

static void ptlink_long_links(size_t count, size_t last_path) {
    for (size_t index = 0u; index < count; index++) {
        ptlink_add("{\"role\":\"link\",\"name\":\"n\",\"box\":[1,2,3,4],\"to\":\"https://abc.example/");
        ptlink_fill('c', index + 1u == count ? last_path : 1999u);
        ptlink_add("\"}\n");
    }
}

static void ptlink_test_addresses_share_the_text_room(ctest_t *test) {
    size_t each = strlen("https://abc.example/") + 1999u;
    size_t whole = PAGETREE_TEXT_MAX / each;
    size_t rest = PAGETREE_TEXT_MAX - whole * each - strlen("https://abc.example/");
    CHECK_EQ_U64(test, whole, 129u);
    ptlink_begin("130");
    ptlink_long_links(130u, rest);
    CHECK_EQ_I64(test, ptlink_end("130"), PAGETREE_OK);
    CHECK_EQ_U64(test, ptlink_doc.text_used, PAGETREE_TEXT_MAX);
    ptlink_begin("130");
    ptlink_long_links(130u, rest + 1u);
    CHECK_EQ_I64(test, ptlink_end("130"), PAGETREE_E_TEXT_LIMIT);
}

static void ptlink_test_where_a_link_leads(ctest_t *test) {
    CHECK_EQ_I64(test, ptlink_one("link", "https://a.test.example/biz/shop"), PAGETREE_OK);
    CHECK_EQ_I64(test, ptlink_leads(0u, "a.test.example", "/biz/"), PAGETREE_LINK_YES);
    CHECK_EQ_I64(test, ptlink_leads(0u, "a.test.example", "/biz/shop"), PAGETREE_LINK_YES);
    CHECK_EQ_I64(test, ptlink_leads(0u, "b.test.example", "/biz/"), PAGETREE_LINK_OTHER_HOST);
    CHECK_EQ_I64(test, ptlink_leads(0u, "test.example", "/biz/"), PAGETREE_LINK_OTHER_HOST);
    CHECK_EQ_I64(test, ptlink_leads(0u, "a.test.example", "/biz"), PAGETREE_LINK_OTHER_PATH);
    CHECK_EQ_I64(test, ptlink_leads(0u, "a.test.example", "/admin/"), PAGETREE_LINK_OTHER_PATH);
    CHECK_EQ_I64(test, ptlink_leads(0u, "a.test.example", ""), PAGETREE_LINK_OTHER_PATH);
    CHECK_EQ_I64(test, ptlink_leads(0u, "a.test.example", "/biz/?x"), PAGETREE_LINK_OTHER_PATH);
    CHECK_EQ_I64(test, ptlink_leads(1u, "a.test.example", "/biz/"), PAGETREE_LINK_NO_ADDRESS);
}

static void ptlink_test_addresses_never_followed(ctest_t *test) {
    static const ptlink_case cases[] = {
        {"http://a.test.example/biz/", PAGETREE_LINK_YES},
        {"http://form.example/biz/", PAGETREE_LINK_NO_ADDRESS},
        {"https://form.example/biz/", PAGETREE_LINK_YES},
        {"https://form.example/biz/../x", PAGETREE_LINK_NO_ADDRESS},
        {"https://form.example/biz/%2e%2e/x", PAGETREE_LINK_NO_ADDRESS},
        {"https://form.example/biz/a%2fb", PAGETREE_LINK_NO_ADDRESS},
        {"https://form.example/biz/%zz", PAGETREE_LINK_NO_ADDRESS}};
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK_EQ_I64(test, ptlink_one("link", cases[index].to), PAGETREE_OK);
        const char *host = strstr(cases[index].to, "form.example") != NULL ? "form.example" : "a.test.example";
        CHECK_EQ_I64(test, ptlink_leads(0u, host, "/biz/"), cases[index].want);
    }
}

static void ptlink_test_two_equal_names_and_an_old_answer(ctest_t *test) {
    ptlink_begin("3");
    ptlink_item("link", "https://a.test.example/one");
    ptlink_item("link", "https://a.test.example/two");
    ptlink_add("{\"role\":\"link\",\"name\":\"Clubs\",\"box\":[1,2,3,4]}\n");
    CHECK_EQ_I64(test, ptlink_end("3"), PAGETREE_OK);
    CHECK_EQ_I64(test, ptlink_leads(0u, "a.test.example", "/one"), PAGETREE_LINK_YES);
    CHECK_EQ_I64(test, ptlink_leads(1u, "a.test.example", "/one"), PAGETREE_LINK_OTHER_PATH);
    CHECK_EQ_I64(test, ptlink_leads(1u, "a.test.example", "/two"), PAGETREE_LINK_YES);
    CHECK_EQ_I64(test, ptlink_leads(2u, "a.test.example", "/one"), PAGETREE_LINK_NO_ADDRESS);
    pagetree_item_info info = {0};
    CHECK(test, pagetree_item_info_get(&ptlink_doc, 2u, &info));
    CHECK(test, !info.has_to);
    CHECK_EQ_U64(test, info.to_len, 0u);
}

static void ptlink_test_no_hosts_and_no_document(ctest_t *test) {
    CHECK_EQ_I64(test, ptlink_one("link", "https://a.test.example/"), PAGETREE_OK);
    pagetree_host_list hosts = {9u, {core_str_from_cstr("a.test.example")}};
    core_str_t path = core_str_from_cstr("/");
    CHECK_EQ_I64(test, pagetree_link_leads(&ptlink_doc, 0u, NULL, path), PAGETREE_LINK_OTHER_HOST);
    CHECK_EQ_I64(test, pagetree_link_leads(&ptlink_doc, 0u, &hosts, path), PAGETREE_LINK_OTHER_HOST);
    CHECK_EQ_I64(test, pagetree_link_leads(NULL, 0u, &hosts, path), PAGETREE_LINK_NO_ADDRESS);
    CHECK_EQ_I64(test, ptlink_one("button", "https://a.test.example/"), PAGETREE_E_BAD_LINK);
    CHECK_EQ_I64(test, pagetree_link_leads(&ptlink_doc, 0u, &hosts, path), PAGETREE_LINK_NO_ADDRESS);
}

CTEST_SUITE("pagetree_link",
            {"addresses_taken", ptlink_test_addresses_taken},
            {"addresses_refused", ptlink_test_addresses_refused},
            {"host_and_path_limits", ptlink_test_host_and_path_limits},
            {"only_on_a_link_and_once", ptlink_test_only_on_a_link_and_once},
            {"addresses_share_the_text_room", ptlink_test_addresses_share_the_text_room},
            {"where_a_link_leads", ptlink_test_where_a_link_leads},
            {"addresses_never_followed", ptlink_test_addresses_never_followed},
            {"two_equal_names_and_an_old_answer", ptlink_test_two_equal_names_and_an_old_answer},
            {"no_hosts_and_no_document", ptlink_test_no_hosts_and_no_document})

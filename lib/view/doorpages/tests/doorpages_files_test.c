#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/view/doorpages/doorpages.h"

static const char *const expected_addresses[DOORPAGES_FILES] = {
    "/door",
    "/door/add",
    "/door/act/",
    "/door/waiting",
    "/door/invite",
    "/door/door.js",
    "/door/door.css",
};

static const char *const expected_types[DOORPAGES_FILES] = {
    "text/html; charset=utf-8",
    "text/html; charset=utf-8",
    "text/html; charset=utf-8",
    "text/html; charset=utf-8",
    "text/html; charset=utf-8",
    "text/javascript; charset=utf-8",
    "text/css; charset=utf-8",
};

static const char *const forbidden_words[] = {
    "http:",
    "https:",
    "<iframe",
    " style=",
    "<style",
    " onclick",
    "innerHTML",
    "outerHTML",
    "insertAdjacentHTML",
    "document.write",
    "eval(",
};

static const char expected_headers[] =
    "Content-Security-Policy: default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'\r\n"
    "Content-Security-Policy: form-action 'none'; frame-ancestors 'none'; base-uri 'none'\r\n"
    "Content-Security-Policy: require-trusted-types-for 'script'; trusted-types 'none'\r\n"
    "Permissions-Policy: publickey-credentials-get=(self), publickey-credentials-create=(self)\r\n"
    "Cache-Control: no-store\r\n"
    "Referrer-Policy: no-referrer\r\n"
    "X-Content-Type-Options: nosniff\r\n"
    "Cross-Origin-Resource-Policy: same-origin\r\n";

static void check_zeroed_file(ctest_t *test, const doorpages_file *file) {
    CHECK(test, file->address == NULL);
    CHECK(test, file->type == NULL);
    CHECK(test, file->bytes == NULL);
    CHECK(test, file->len == 0);
    CHECK(test, !file->number_behind);
}

static void t_each_address_has_its_file(ctest_t *test) {
    doorpages_file file = {0};
    for (uint32_t index = 0; index < DOORPAGES_FILES; index++) {
        CHECK(test, doorpages_at(index, &file));
        CHECK_EQ_STR(test, file.address, expected_addresses[index]);
        CHECK_EQ_STR(test, file.type, expected_types[index]);
        CHECK(test, file.bytes != NULL);
        CHECK(test, file.len > 0);
        CHECK(test, file.number_behind == (index == 2));
    }
    CHECK(test, !doorpages_at(DOORPAGES_FILES, &file));
    check_zeroed_file(test, &file);
    CHECK(test, !doorpages_at(0, NULL));
}

static void t_no_file_names_an_outside_address(ctest_t *test) {
    doorpages_file file = {0};
    size_t forbidden_count = sizeof forbidden_words / sizeof forbidden_words[0];
    for (uint32_t index = 0; index < DOORPAGES_FILES; index++) {
        CHECK(test, doorpages_at(index, &file));
        core_str_t text = {.ptr = (const char *)file.bytes, .len = file.len};
        for (size_t word = 0; word < forbidden_count; word++) {
            CHECK_EQ_U64(test, core_str_find(text, core_str_from_cstr(forbidden_words[word])), CORE_NPOS);
        }
    }
}

static void t_the_headers_close_the_page(ctest_t *test) {
    CHECK_EQ_STR(test, doorpages_headers, expected_headers);
}

CTEST_SUITE("doorpages_files",
            {"each_address_has_its_file", t_each_address_has_its_file},
            {"no_file_names_an_outside_address", t_no_file_names_an_outside_address},
            {"the_headers_close_the_page", t_the_headers_close_the_page})

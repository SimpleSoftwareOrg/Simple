#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/credfile/credfile.h"
#include "lib/fmt/keybook/keybook.h"

enum { LINES_BYTES = 640, HOST_PROBE = 8 };

static char lines[LINES_BYTES];
static credfile parsed;
static char why_bytes[256];

static bool load(size_t len) {
    core_buf_t why;
    if (!core_buf_init(&why, why_bytes, sizeof why_bytes)) {
        return false;
    }
    return credfile_parse(&parsed, (core_str_t){lines, len}, &why) == CREDFILE_OK;
}

static size_t append(size_t at_offset, const char *text) {
    size_t len = strlen(text);
    memcpy(lines + at_offset, text, len);
    return at_offset + len;
}

static bool credfile_takes_name(const char *name) {
    size_t len = append(append(0, name), "=x\n");
    return load(len) && credfile_value(&parsed, core_str_from_cstr(name)).len == 1;
}

static bool credfile_takes_host(const char *host) {
    size_t len = append(append(append(0, "PROBE=x\nPROBE_HOSTS="), host), "\n");
    if (!load(len)) {
        return false;
    }
    credfile_hosts found = credfile_hosts_of(&parsed, core_str_from_cstr("PROBE"));
    return found.count == 1 && core_str_eq(found.host[0], core_str_from_cstr(host));
}

static bool keybook_takes(const char *name, const char *host) {
    keybook_rule rule = {1, 1, 3, 0, name, {host}, "", "", ""};
    return keybook_rules_ok(&rule, 1);
}

static void same_for(ctest_t *test, const char *text) {
    CHECK_EQ_I64(test, keybook_takes(text, "a.example"), credfile_takes_name(text));
    CHECK_EQ_I64(test, keybook_takes("PROBE", text), credfile_takes_host(text));
}

static void t_every_byte_in_every_place_is_judged_as_credfile_does(ctest_t *test) {
    static const char *const shapes[] = {"?", "?A", "A?", "A?A", "a?", "?a", "a?a"};
    char text[HOST_PROBE];
    for (size_t shape = 0; shape < sizeof shapes / sizeof shapes[0]; shape++) {
        for (uint32_t byte = 1; byte < 256; byte++) {
            memcpy(text, shapes[shape], strlen(shapes[shape]) + 1u);
            *strchr(text, '?') = (char)byte;
            same_for(test, text);
        }
    }
}

static void t_the_host_suffix_and_lengths_are_judged_as_credfile_does(ctest_t *test) {
    static const char *const names[] = {"HOSTS", "_HOSTS", "XHOSTS", "A_HOSTS", "A_HOSTS_X", "A__HOSTS", "A_TAKEN_HOSTS"};
    static char text[300];
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        same_for(test, names[index]);
    }
    for (size_t len = 62; len <= 66; len++) {
        memset(text, 'A', len);
        text[len] = '\0';
        CHECK_EQ_I64(test, keybook_takes(text, "a.example"), credfile_takes_name(text));
    }
    for (size_t len = 251; len <= 256; len++) {
        memset(text, 'a', len);
        text[len] = '\0';
        CHECK_EQ_I64(test, keybook_takes("PROBE", text), credfile_takes_host(text));
    }
}

CTEST_SUITE("keybook_credfile",
    {"every_byte_in_every_place_is_judged_as_credfile_does", t_every_byte_in_every_place_is_judged_as_credfile_does},
    {"the_host_suffix_and_lengths_are_judged_as_credfile_does", t_the_host_suffix_and_lengths_are_judged_as_credfile_does})

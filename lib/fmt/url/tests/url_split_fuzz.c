#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/fmt/url/url.h"

enum {
    URL_SPLIT_FUZZ_SCHEME_LENGTH = 8,
    URL_SPLIT_FUZZ_DEFAULT_PORT = 443,
    URL_SPLIT_FUZZ_PORT_MIN = 1,
    URL_SPLIT_FUZZ_PORT_MAX = 65535,
    URL_SPLIT_FUZZ_PORT_DIGITS_MAX = 5
};

static const char *const url_split_fuzz_seeds[] = {
    "https://example.test/a?b=c#frag",
    "HTTPS://Example.TEST:8443/x",
    "https://127.0.0.1:1/",
    "http://example.test/",
    "https://name@example.test/",
    "https://example.test?x=@y"
};

static bool url_split_fuzz_seeded;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void url_split_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool url_split_fuzz_inside(core_str_t part, core_str_t whole) {
    size_t offset;
    if (part.ptr == NULL || whole.ptr == NULL) {
        return false;
    }
    if (part.ptr < whole.ptr || part.ptr > whole.ptr + whole.len) {
        return false;
    }
    offset = (size_t)(part.ptr - whole.ptr);
    return offset <= whole.len && part.len <= whole.len - offset;
}

static bool url_split_fuzz_digit(unsigned char byte, uint32_t *digit) {
    if (byte < '0' || byte > '9') {
        return false;
    }
    *digit = (uint32_t)(byte - (unsigned char)'0');
    return true;
}

static bool url_split_fuzz_port_shape(core_str_t text) {
    if (text.len == 0 || text.len > URL_SPLIT_FUZZ_PORT_DIGITS_MAX) {
        return false;
    }
    return text.ptr[0] != '0';
}

static bool url_split_fuzz_digits(core_str_t text, uint32_t *value) {
    uint32_t number = 0;
    uint32_t digit = 0;
    size_t index;
    if (!url_split_fuzz_port_shape(text)) {
        return false;
    }
    for (index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        bool parsed = url_split_fuzz_digit(byte, &digit);
        if (!parsed) {
            return false;
        }
        number = number * 10U + digit;
    }
    *value = number;
    return true;
}

static void url_split_fuzz_check_bytes(core_str_t input) {
    size_t index;
    for (index = 0; index < input.len; index++) {
        url_split_fuzz_require(!http_url_byte_bad((unsigned char)input.ptr[index]));
    }
}

static void url_split_fuzz_check_layout(core_str_t input, const http_url_t *parsed) {
    size_t target_end;
    url_split_fuzz_require(input.len >= URL_SPLIT_FUZZ_SCHEME_LENGTH);
    url_split_fuzz_require(url_split_fuzz_inside(parsed->host, input));
    url_split_fuzz_require(url_split_fuzz_inside(parsed->target, input));
    url_split_fuzz_require(parsed->host.len > 0);
    url_split_fuzz_require(parsed->target.len > 0);
    url_split_fuzz_require(parsed->host.ptr == input.ptr + URL_SPLIT_FUZZ_SCHEME_LENGTH);
    url_split_fuzz_require(parsed->host.ptr + parsed->host.len <= parsed->target.ptr);
    url_split_fuzz_require(parsed->target.ptr[0] == '/');
    url_split_fuzz_require(parsed->port >= URL_SPLIT_FUZZ_PORT_MIN);
    url_split_fuzz_require(parsed->port <= URL_SPLIT_FUZZ_PORT_MAX);
    url_split_fuzz_require(memchr(parsed->target.ptr, '#', parsed->target.len) == NULL);
    target_end = (size_t)(parsed->target.ptr - input.ptr) + parsed->target.len;
    url_split_fuzz_require(target_end <= input.len);
    if (target_end < input.len) {
        url_split_fuzz_require(input.ptr[target_end] == '#');
    }
}

static void url_split_fuzz_check_port_text(core_str_t authority, const http_url_t *parsed) {
    core_str_t port_text;
    uint32_t value = 0;
    bool parsed_port;
    if (authority.len == parsed->host.len) {
        url_split_fuzz_require(parsed->port == URL_SPLIT_FUZZ_DEFAULT_PORT);
        return;
    }
    url_split_fuzz_require(authority.len > parsed->host.len);
    url_split_fuzz_require(authority.ptr[parsed->host.len] == ':');
    port_text.ptr = authority.ptr + parsed->host.len + 1;
    port_text.len = authority.len - parsed->host.len - 1;
    parsed_port = url_split_fuzz_digits(port_text, &value);
    url_split_fuzz_require(parsed_port);
    url_split_fuzz_require(value == (uint32_t)parsed->port);
}

static void url_split_fuzz_check_authority(core_str_t input, const http_url_t *parsed) {
    core_str_t authority;
    core_str_t parsed_host;
    uint16_t parsed_port = 0;
    http_status_t status;
    authority.ptr = input.ptr + URL_SPLIT_FUZZ_SCHEME_LENGTH;
    authority.len = (size_t)(parsed->target.ptr - authority.ptr);
    status = http_authority_parse(authority, &parsed_host, &parsed_port);
    url_split_fuzz_require(status == HTTP_OK);
    url_split_fuzz_require(http_host_valid(parsed_host));
    url_split_fuzz_require(core_str_eq(parsed_host, parsed->host));
    url_split_fuzz_require(parsed_port == parsed->port);
    url_split_fuzz_require(parsed_port >= URL_SPLIT_FUZZ_PORT_MIN);
    url_split_fuzz_require(parsed_port <= URL_SPLIT_FUZZ_PORT_MAX);
    url_split_fuzz_check_port_text(authority, parsed);
}

static void url_split_fuzz_check_split(core_str_t input) {
    http_url_t parsed;
    http_status_t status;
    status = http_url_split(input, &parsed);
    if (status == HTTP_E_SCHEME || status == HTTP_E_URL) {
        return;
    }
    url_split_fuzz_require(status == HTTP_OK);
    url_split_fuzz_check_layout(input, &parsed);
    url_split_fuzz_check_authority(input, &parsed);
    url_split_fuzz_check_bytes(input);
}

static void url_split_fuzz_check_opens(core_str_t input) {
    http_url_t parsed;
    bool split = http_url_split(input, &parsed) == HTTP_OK;
    size_t index = URL_SPLIT_FUZZ_SCHEME_LENGTH;
    if (!http_url_opens(input)) {
        url_split_fuzz_require(!split || memcmp(input.ptr, "https", 5) != 0);
        return;
    }
    url_split_fuzz_check_bytes(input);
    url_split_fuzz_require(input.len > URL_SPLIT_FUZZ_SCHEME_LENGTH && memcmp(input.ptr, "https://", URL_SPLIT_FUZZ_SCHEME_LENGTH) == 0);
    while (index < input.len && strchr("/?#", input.ptr[index]) == NULL) {
        url_split_fuzz_require(strchr("@%\\", input.ptr[index]) == NULL);
        index++;
    }
}

static void url_split_fuzz_check_seeds(void) {
    size_t index;
    for (index = 0; index < sizeof url_split_fuzz_seeds / sizeof url_split_fuzz_seeds[0]; index++) {
        core_str_t seed = core_str_from_cstr(url_split_fuzz_seeds[index]);
        url_split_fuzz_check_split(seed);
        url_split_fuzz_check_opens(seed);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t input;
    if (!url_split_fuzz_seeded) {
        url_split_fuzz_check_seeds();
        url_split_fuzz_seeded = true;
    }
    url_split_fuzz_require(data != NULL || size == 0);
    input.ptr = (const char *)data;
    input.len = size;
    url_split_fuzz_check_split(input);
    url_split_fuzz_check_opens(input);
    return 0;
}

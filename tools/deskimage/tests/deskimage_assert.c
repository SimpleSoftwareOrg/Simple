#include <stdio.h>
#include <string.h>

#include "tools/deskimage/tests/deskimage_assert.h"

typedef struct deskimage_assert_text_cursor {
    const char *text;
    size_t total;
    size_t cursor;
    const char *line;
    size_t length;
} deskimage_assert_text_cursor;

static bool deskimage_assert_line_equals(const char *line, size_t length, const char *expected) {
    size_t expected_length = strlen(expected);
    return length == expected_length && memcmp(line, expected, length) == 0;
}

static bool deskimage_assert_next_line(deskimage_assert_text_cursor *position) {
    if (position->cursor >= position->total) {
        return false;
    }
    size_t start = position->cursor;
    size_t end = start;
    while (end < position->total && position->text[end] != '\n') {
        end++;
    }
    if (end >= position->total) {
        return false;
    }
    position->line = position->text + start;
    position->length = end - start;
    position->cursor = end + 1u;
    return true;
}

static bool deskimage_assert_line_starts(const char *line, size_t length, const char *prefix) {
    size_t prefix_length = strlen(prefix);
    return length >= prefix_length && memcmp(line, prefix, prefix_length) == 0;
}

static bool deskimage_assert_braces(const char *text) {
    int32_t depth = 0;
    for (size_t index = 0; text[index] != '\0'; index++) {
        if (text[index] == '{') {
            depth++;
        } else if (text[index] == '}') {
            depth--;
            if (depth < 0) {
                return false;
            }
        }
    }
    return depth == 0;
}

static bool deskimage_assert_has_lines(const char *text, const char *const *lines, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (strstr(text, lines[index]) == NULL) {
            return false;
        }
    }
    return true;
}

static bool deskimage_assert_before(const char *text, const char *first, const char *second) {
    const char *first_at = strstr(text, first);
    const char *second_at = strstr(text, second);
    return first_at != NULL && second_at != NULL && first_at < second_at;
}

static bool deskimage_assert_nft_order(const char *text) {
    if (!deskimage_assert_before(text, "counter refused_count {", "counter name refused_count drop")) {
        return false;
    }
    if (!deskimage_assert_before(text, "set allowed_ipv4 {", "daddr @allowed_ipv4")) {
        return false;
    }
    if (!deskimage_assert_before(text, "set private_ipv4 {", "daddr @private_ipv4")) {
        return false;
    }
    return deskimage_assert_before(text, "set private_ipv6 {", "daddr @private_ipv6");
}

static bool deskimage_assert_nft_resolver_line(ctest_t *test, const char *text, const char *resolver_text,
                                               const char *protocol) {
    char line[256];
    const char *family = strchr(resolver_text, ':') != NULL ? "ip6" : "ip";
    int written = snprintf(line, sizeof line, "%s daddr %s %s dport 53 accept", family, resolver_text,
                           protocol);
    CHECK(test, written > 0 && (size_t)written < sizeof line);
    return strstr(text, line) != NULL;
}

void deskimage_assert_nftables(ctest_t *test, const char *text, const char *resolver_text) {
    static const char *const required[] = {
        "table inet desk_guest {", "    counter refused_count {", "    set allowed_ipv4 {",
        "    set allowed_ipv6 {", "    set private_ipv4 {", "    set private_ipv6 {",
        "    chain guest_input {", "    chain guest_forward {", "    chain guest_output {",
        "            0.0.0.0/8,", "            10.0.0.0/8,", "            100.64.0.0/10,",
        "            127.0.0.0/8,", "            169.254.0.0/16,", "            172.16.0.0/12,",
        "            192.168.0.0/16,", "            224.0.0.0/4,", "            240.0.0.0/4,",
        "            ::/128,", "            ::1/128,", "            ::ffff:0:0/96,",
        "            fc00::/7,", "            fe80::/10,", "            ff00::/8,"
    };
    CHECK(test, strncmp(text, "# deskimage: nftables\n", 22) == 0);
    CHECK(test, deskimage_assert_braces(text));
    CHECK(test, deskimage_assert_has_lines(text, required, 24u));
    CHECK(test, deskimage_assert_nft_order(text));
    CHECK(test, deskimage_assert_nft_resolver_line(test, text, resolver_text, "udp"));
    CHECK(test, deskimage_assert_nft_resolver_line(test, text, resolver_text, "tcp"));
}

static bool deskimage_assert_dns_fixed(const char *line, size_t length) {
    static const char *const exact[] = {
        "port=53", "bind-interfaces", "except-interface=lo", "no-resolv", "no-hosts",
        "domain-needed", "bogus-priv"
    };
    for (uint32_t index = 0; index < 7u; index++) {
        if (deskimage_assert_line_equals(line, length, exact[index])) {
            return true;
        }
    }
    if (deskimage_assert_line_starts(line, length, "interface=") ||
        deskimage_assert_line_starts(line, length, "no-dhcp-interface=")) {
        return length > 10u;
    }
    if (deskimage_assert_line_starts(line, length, "listen-address=")) {
        return length > 15u;
    }
    return false;
}

static bool deskimage_assert_dns_server(const char *line, size_t length, const char *hostname,
                                        const char *upstream) {
    size_t host_length = strlen(hostname);
    size_t upstream_length = strlen(upstream);
    if (length != 8u + host_length + 1u + upstream_length) {
        return false;
    }
    if (memcmp(line, "server=/", 8u) != 0 || memcmp(line + 8u, hostname, host_length) != 0 ||
        line[8u + host_length] != '/') {
        return false;
    }
    return memcmp(line + 9u + host_length, upstream, upstream_length) == 0;
}

static bool deskimage_assert_dns_nftset(const char *line, size_t length, const char *hostname) {
    const char *suffix = "/4#inet#desk_guest#allowed_ipv4,6#inet#desk_guest#allowed_ipv6";
    size_t host_length = strlen(hostname);
    size_t suffix_length = strlen(suffix);
    if (length != 8u + host_length + suffix_length) {
        return false;
    }
    if (memcmp(line, "nftset=/", 8u) != 0 || memcmp(line + 8u, hostname, host_length) != 0) {
        return false;
    }
    return memcmp(line + 8u + host_length, suffix, suffix_length) == 0;
}

static bool deskimage_assert_dns_host_rules(deskimage_assert_text_cursor *position,
                                            const deskimage_assert_hosts *hosts, const char *upstream_text) {
    for (uint32_t index = 0; index < hosts->count; index++) {
        if (!deskimage_assert_dns_server(position->line, position->length, hosts->names[index], upstream_text)) {
            return false;
        }
        if (!deskimage_assert_next_line(position)) {
            return false;
        }
        if (!deskimage_assert_dns_nftset(position->line, position->length, hosts->names[index])) {
            return false;
        }
        if (!deskimage_assert_next_line(position)) {
            return false;
        }
    }
    return deskimage_assert_line_equals(position->line, position->length, "local=/#/");
}

void deskimage_assert_dnsmasq(ctest_t *test, const char *text, const deskimage_assert_hosts *hosts,
                              const char *upstream_text) {
    deskimage_assert_text_cursor position = {text, strlen(text), 0, NULL, 0};
    CHECK(test, deskimage_assert_next_line(&position));
    CHECK(test, deskimage_assert_line_equals(position.line, position.length, "# deskimage: dnsmasq"));
    while (deskimage_assert_next_line(&position)) {
        if (deskimage_assert_line_starts(position.line, position.length, "server=/") ||
            deskimage_assert_line_starts(position.line, position.length, "nftset=/") ||
            deskimage_assert_line_equals(position.line, position.length, "local=/#/")) {
            break;
        }
        CHECK(test, deskimage_assert_dns_fixed(position.line, position.length));
    }
    CHECK(test, deskimage_assert_dns_host_rules(&position, hosts, upstream_text));
    CHECK(test, !deskimage_assert_next_line(&position));
}

void deskimage_assert_counter(ctest_t *test, const char *text) {
    static const char *const required[] = {
        "# deskimage: counter", "# desk-net-counter", "# desk-net-counter.service",
        "# desk-net-counter.timer", "User=root", "OnUnitActiveSec=60s",
        "Unit=desk-net-counter.service", "WantedBy=timers.target",
        "ExecStart=/usr/local/libexec/desk-net-counter", "#!/bin/sh\n", "set -eu\n",
        "install -d -m 0755", "nft list counter inet desk_guest refused_count", "sed -n",
        "chmod 0644", "mv -f"
    };
    CHECK(test, strncmp(text, "# deskimage: counter\n", 21) == 0);
    CHECK(test, deskimage_assert_has_lines(text, required, 16u));
    CHECK(test, strstr(text, "nft -j") == NULL);
    CHECK(test, strstr(text, "jq") == NULL);
    CHECK(test, strstr(text, "server=/") == NULL);
    CHECK(test, strstr(text, "nftset=/") == NULL);
    deskimage_test_slice counter = {text, strlen(text)};
    deskimage_test_slice script;
    deskimage_test_slice units;
    CHECK(test, deskimage_test_split_counter(counter, &script, &units));
    CHECK(test, script.len > 0u && units.len > 0u);
}

bool deskimage_assert_contains(const char *text, const char *needle) {
    return strstr(text, needle) != NULL;
}

uint32_t deskimage_assert_count(const char *text, const char *needle) {
    uint32_t count = 0;
    size_t needle_length = strlen(needle);
    if (needle_length == 0u) {
        return 0u;
    }
    const char *cursor = text;
    while ((cursor = strstr(cursor, needle)) != NULL) {
        count++;
        cursor += needle_length;
    }
    return count;
}

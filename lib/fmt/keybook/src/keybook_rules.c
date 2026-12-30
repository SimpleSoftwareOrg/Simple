#include <string.h>

#include "lib/base/core/str.h"
#include "lib/fmt/keybook/src/keybook_internal.h"

enum { KEYBOOK_HOST_MOST = 253 };

static const char keybook_hosts_suffix[] = "_HOSTS";

static bool keybook_name_byte(unsigned char byte) { return (byte >= 'A' && byte <= 'Z') || (byte >= '0' && byte <= '9') || byte == '_'; }

static bool keybook_name_first(unsigned char byte) { return byte >= 'A' && byte <= 'Z'; }

static bool keybook_names_hosts(core_str_t name) {
    size_t suffix = sizeof keybook_hosts_suffix - 1u;
    return name.len > suffix && memcmp(name.ptr + name.len - suffix, keybook_hosts_suffix, suffix) == 0;
}

bool keybook_name_ok(core_str_t name) {
    if (name.ptr == NULL || name.len == 0 || name.len > KEYBOOK_NAME_MAX || !keybook_name_first((unsigned char)name.ptr[0])) {
        return false;
    }
    for (size_t index = 1; index < name.len; index++) {
        if (!keybook_name_byte((unsigned char)name.ptr[index])) {
            return false;
        }
    }
    return !keybook_names_hosts(name);
}

static bool keybook_host_edge(unsigned char byte) { return byte != '.' && byte != '-'; }

static bool keybook_host_byte(unsigned char byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == '.' || byte == '-';
}

static bool keybook_host_ok(const char *host) {
    core_str_t asked = core_str_from_cstr(host);
    if (asked.len == 0 || asked.len > KEYBOOK_HOST_MOST) {
        return false;
    }
    for (size_t index = 0; index < asked.len; index++) {
        if (!keybook_host_byte((unsigned char)asked.ptr[index])) {
            return false;
        }
    }
    return keybook_host_edge((unsigned char)asked.ptr[0]) && keybook_host_edge((unsigned char)asked.ptr[asked.len - 1u]);
}

static bool keybook_hosts_ok(const keybook_rule *rule) {
    if (rule->host_count > KEYBOOK_HOSTS) {
        return false;
    }
    for (uint32_t index = 0; index < rule->host_count; index++) {
        if (rule->hosts[index] == NULL || !keybook_host_ok(rule->hosts[index])) {
            return false;
        }
        for (uint32_t before = 0; before < index; before++) {
            if (core_str_same(rule->hosts[before], rule->hosts[index])) {
                return false;
            }
        }
    }
    return true;
}

static bool keybook_text_ok(const char *text) { return text != NULL && strlen(text) <= KEYBOOK_TEXT_MAX; }

static bool keybook_choices_ok(const keybook_rule *rule) {
    bool number_ok = rule->number >= 1u && rule->number <= KEYBOOK_KEYS;
    bool form_ok = rule->form >= KEYBOOK_FORM_BOT_TOKEN && rule->form <= KEYBOOK_FORM_SHORT_SECRET;
    return number_ok && form_ok && rule->account <= KEYBOOK_ACCOUNT_STAFF;
}

static bool keybook_texts_ok(const keybook_rule *rule) {
    return keybook_text_ok(rule->service) && keybook_text_ok(rule->title) && keybook_text_ok(rule->hint);
}

static bool keybook_rule_ok(const keybook_rule *rule) {
    return keybook_choices_ok(rule) && rule->name != NULL && keybook_name_ok(core_str_from_cstr(rule->name)) &&
           keybook_hosts_ok(rule) && keybook_texts_ok(rule);
}

static bool keybook_rule_new(const keybook_rule *rules, size_t index) {
    for (size_t before = 0; before < index; before++) {
        if (rules[before].number == rules[index].number || core_str_same(rules[before].name, rules[index].name)) {
            return false;
        }
    }
    return true;
}

bool keybook_rules_ok(const keybook_rule *rules, size_t count) {
    if (rules == NULL || count > KEYBOOK_KEYS) {
        return false;
    }
    for (size_t index = 0; index < count; index++) {
        if (!keybook_rule_ok(&rules[index]) || !keybook_rule_new(rules, index)) {
            return false;
        }
    }
    return true;
}

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/drv/keyserve/src/keyserve_internal.h"
#include "lib/fmt/jw/jw.h"

enum { KEYSERVE_SHOWN_FINGERPRINT = 4 };

static const char *const KEYSERVE_FORMS[] = {[KEYBOOK_FORM_BOT_TOKEN] = "bot_token",
                                             [KEYBOOK_FORM_NUMBER] = "number",
                                             [KEYBOOK_FORM_LONG_KEY] = "long_key",
                                             [KEYBOOK_FORM_SHORT_SECRET] = "short_secret"};

static const char *const KEYSERVE_ACCOUNTS[] = {[KEYBOOK_ACCOUNT_NONE] = "none",
                                                [KEYBOOK_ACCOUNT_TEST] = "test",
                                                [KEYBOOK_ACCOUNT_LIVE] = "live",
                                                [KEYBOOK_ACCOUNT_STAFF] = "staff"};

static void keyserve_put_text(json_writer_t *json, const char *name, const char *text) {
    json_w_key(json, core_str_from_cstr(name));
    json_w_string(json, core_str_from_cstr(text));
}

static void keyserve_put_flag(json_writer_t *json, const char *name, bool flag) {
    json_w_key(json, core_str_from_cstr(name));
    json_w_bool(json, flag);
}

static void keyserve_put_count(json_writer_t *json, const char *name, uint64_t count) {
    json_w_key(json, core_str_from_cstr(name));
    json_w_u64(json, count);
}

static void keyserve_put_rule(json_writer_t *json, const keybook_rule *rule) {
    keyserve_put_count(json, "number", rule->number);
    keyserve_put_text(json, "service", rule->service);
    keyserve_put_text(json, "title", rule->title);
    keyserve_put_text(json, "hint", rule->hint);
    keyserve_put_text(json, "account", KEYSERVE_ACCOUNTS[rule->account]);
    keyserve_put_text(json, "form", KEYSERVE_FORMS[rule->form]);
}

static void keyserve_put_fingerprint(json_writer_t *json, const keybook_fact *facts) {
    char shown[KEYSERVE_SHOWN_FINGERPRINT * 2 + 1] = {0};
    if (facts->set) core_hex_write(shown, facts->fingerprint, KEYSERVE_SHOWN_FINGERPRINT);
    keyserve_put_text(json, "fingerprint", shown);
}

static bool keyserve_put_row(const keyserve *driver, const keyserve_slot *slot, const keybook_rule *rule, json_writer_t *json) {
    keybook_fact facts;
    secrets_key_rc looked = secrets_key_facts(driver->config.store, rule->number, &facts);
    if (looked != SECRETS_KEY_OK && looked != SECRETS_KEY_E_ABSENT) return false;
    json_w_begin_object(json);
    keyserve_put_rule(json, rule);
    keyserve_put_flag(json, "set", facts.set);
    keyserve_put_flag(json, "removed", looked == SECRETS_KEY_OK && !facts.set);
    keyserve_put_flag(json, "you", facts.source == KEYBOOK_SOURCE_PERSON && facts.person == slot->person);
    keyserve_put_count(json, "at", facts.seconds);
    keyserve_put_count(json, "change", facts.change);
    keyserve_put_fingerprint(json, &facts);
    keyserve_put_flag(json, "has_previous", facts.has_previous);
    if (keyserve_changes_a_key(slot->address.route)) keyserve_put_flag(json, "logged", slot->logged);
    json_w_end_object(json);
    return true;
}

bool keyserve_row_write(const keyserve *driver, const keyserve_slot *slot, core_buf_t *text) {
    const keybook_rule *rule = keyserve_rule(driver, slot->address.number);
    json_writer_t json;
    if (rule == NULL || !json_w_init(&json, text)) return false;
    return keyserve_put_row(driver, slot, rule, &json) && json_w_done(&json);
}

bool keyserve_list_write(const keyserve *driver, const keyserve_slot *slot, core_buf_t *text) {
    json_writer_t json;
    if (!json_w_init(&json, text)) return false;
    json_w_begin_object(&json);
    keyserve_put_text(&json, "email", slot->email);
    json_w_key(&json, core_str_from_cstr("run"));
    json_w_string(&json, (core_str_t){.ptr = driver->run, .len = sizeof driver->run});
    json_w_key(&json, core_str_from_cstr("keys"));
    json_w_begin_array(&json);
    for (size_t index = 0; index < driver->config.rule_count; index++) {
        if (!keyserve_put_row(driver, slot, &driver->config.rules[index], &json)) return false;
    }
    json_w_end_array(&json);
    json_w_end_object(&json);
    return json_w_done(&json);
}

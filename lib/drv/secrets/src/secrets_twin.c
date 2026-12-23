#include "lib/drv/secrets/src/secrets_internal.h"

static core_str_t secrets_bot(const secrets *store, const keybook *book, const keybook_rule *rule) {
    core_str_t name = core_str_from_cstr(rule->name);
    core_str_t value = keybook_holds(book, name) ? keybook_value(book, name) : credfile_value(&store->index, name);
    size_t len = 0;
    if (rule->form != KEYBOOK_FORM_BOT_TOKEN) {
        return secrets_none();
    }
    while (len < value.len && value.ptr[len] != ':') {
        len++;
    }
    return (core_str_t){.ptr = value.ptr, .len = len};
}

typedef struct secrets_rules {
    const keybook_rule *rule;
    size_t count;
} secrets_rules;

static secrets_rules secrets_known_rules(const secrets *store) {
    const secrets_keys_config *config = &store->keys.config;
    if (config->rule_count > 0) {
        return (secrets_rules){.rule = config->rules, .count = config->rule_count};
    }
    return (secrets_rules){.rule = store->apart, .count = store->apart_count};
}

static uint32_t secrets_rank(const keybook_rule *rule) {
    if (rule->account == KEYBOOK_ACCOUNT_LIVE) {
        return 3;
    }
    if (rule->account == KEYBOOK_ACCOUNT_TEST) {
        return 2;
    }
    return rule->account == KEYBOOK_ACCOUNT_STAFF ? 1 : 0;
}

static bool secrets_meets(const secrets *store, const keybook *book, const keybook_rule *rule, uint32_t above) {
    const secrets_rules rules = secrets_known_rules(store);
    core_str_t bot = secrets_bot(store, book, rule);
    for (size_t index = 0; bot.len > 0 && index < rules.count; index++) {
        const keybook_rule *other = &rules.rule[index];
        if (other->account == rule->account || secrets_rank(other) <= above) {
            continue;
        }
        if (core_str_eq(bot, secrets_bot(store, book, other))) {
            return true;
        }
    }
    return false;
}

bool secrets_twin(const secrets *store, const keybook *book, const keybook_rule *rule) {
    return secrets_meets(store, book, rule, 0);
}

bool secrets_withheld(const secrets *store, core_str_t name) {
    const secrets_rules rules = secrets_known_rules(store);
    for (size_t index = 0; index < rules.count; index++) {
        const keybook_rule *rule = &rules.rule[index];
        if (core_str_eq(core_str_from_cstr(rule->name), name)) {
            return secrets_meets(store, &store->keys.book, rule, secrets_rank(rule));
        }
    }
    return false;
}

void secrets_keys_apart(secrets *store, const keybook_rule *rules, size_t count) {
    if (store == NULL) {
        return;
    }
    store->apart = keybook_rules_ok(rules, count) ? rules : NULL;
    store->apart_count = store->apart == NULL ? 0 : count;
}

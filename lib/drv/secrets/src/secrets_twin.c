#include "lib/drv/secrets/src/secrets_internal.h"

static core_str_t secrets_bot_in(const keybook_rule *rule, core_str_t value) {
    size_t len = 0;
    if (rule->form != KEYBOOK_FORM_BOT_TOKEN) {
        return secrets_none();
    }
    while (len < value.len && value.ptr[len] != ':') {
        len++;
    }
    return (core_str_t){.ptr = value.ptr, .len = len};
}

static core_str_t secrets_bot(const secrets *store, const keybook *book, const keybook_rule *rule) {
    core_str_t name = core_str_from_cstr(rule->name);
    return secrets_bot_in(rule, keybook_holds(book, name) ? keybook_value(book, name) : credfile_value(&store->index, name));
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

typedef enum secrets_order { RANK_NONE, RANK_STAFF, RANK_TEST, RANK_LIVE } secrets_order;

static secrets_order secrets_rank(const keybook_rule *rule) {
    if (rule->account == KEYBOOK_ACCOUNT_LIVE) {
        return RANK_LIVE;
    }
    if (rule->account == KEYBOOK_ACCOUNT_TEST) {
        return RANK_TEST;
    }
    return rule->account == KEYBOOK_ACCOUNT_STAFF ? RANK_STAFF : RANK_NONE;
}

typedef struct secrets_claim {
    const keybook_rule *rule;
    core_str_t bot;
    secrets_order above;
} secrets_claim;

static bool secrets_comes_first(const secrets_claim *claim, const keybook_rule *other) {
    return other->account != claim->rule->account && secrets_rank(other) > claim->above;
}

static bool secrets_meets(const secrets *store, const keybook *book, const secrets_claim *claim) {
    const secrets_rules rules = secrets_known_rules(store);
    for (size_t index = 0; claim->bot.len > 0 && index < rules.count; index++) {
        const keybook_rule *other = &rules.rule[index];
        if (secrets_comes_first(claim, other) && core_str_eq(claim->bot, secrets_bot(store, book, other))) {
            return true;
        }
    }
    return false;
}

bool secrets_twin(const secrets *store, const keybook *book, const keybook_rule *rule) {
    const secrets_claim claim = {.rule = rule, .bot = secrets_bot(store, book, rule), .above = RANK_NONE};
    return secrets_meets(store, book, &claim);
}

static const keybook_rule *secrets_rule_named(const secrets *store, core_str_t name) {
    const secrets_rules rules = secrets_known_rules(store);
    for (size_t index = 0; index < rules.count; index++) {
        if (core_str_eq(core_str_from_cstr(rules.rule[index].name), name)) {
            return &rules.rule[index];
        }
    }
    return NULL;
}

bool secrets_withheld(const secrets *store, core_str_t name) {
    const keybook_rule *rule = secrets_rule_named(store, name);
    secrets_claim claim;
    if (rule == NULL) {
        return false;
    }
    claim = (secrets_claim){.rule = rule, .bot = secrets_bot(store, &store->keys.book, rule), .above = secrets_rank(rule)};
    return secrets_meets(store, &store->keys.book, &claim);
}

const keybook_rule *secrets_bot_beside(const secrets *store, core_str_t name, uint16_t position) {
    const keybook_rule *rule = store == NULL ? NULL : secrets_rule_named(store, name);
    const secrets_rules rules = rule == NULL ? (secrets_rules){.rule = NULL, .count = 0} : secrets_known_rules(store);
    const secrets_claim claim = {.rule = rule, .bot = secrets_none(), .above = rule == NULL ? 0 : secrets_rank(rule)};
    uint32_t left = position;
    for (size_t index = 0; index < rules.count && rule->form == KEYBOOK_FORM_BOT_TOKEN; index++) {
        const keybook_rule *other = &rules.rule[index];
        if (other->form != KEYBOOK_FORM_BOT_TOKEN || !secrets_comes_first(&claim, other)) {
            continue;
        }
        if (left == 0) {
            return other;
        }
        left--;
    }
    return NULL;
}

bool secrets_bot_yields(const secrets *store, const secrets_held *key, const secrets_held *beside) {
    const keybook_rule *rule = store == NULL ? NULL : secrets_rule_named(store, key->name);
    const keybook_rule *other = rule == NULL ? NULL : secrets_rule_named(store, beside->name);
    secrets_claim claim;
    if (rule == NULL) {
        return false;
    }
    claim = (secrets_claim){.rule = rule, .bot = secrets_bot_in(rule, key->value), .above = secrets_rank(rule)};
    if (secrets_meets(store, &store->keys.book, &claim)) {
        return true;
    }
    return other != NULL && claim.bot.len > 0 && secrets_comes_first(&claim, other) &&
           core_str_eq(claim.bot, secrets_bot_in(other, beside->value));
}

void secrets_keys_apart(secrets *store, const keybook_rule *rules, size_t count) {
    if (store == NULL) {
        return;
    }
    store->apart = keybook_rules_ok(rules, count) ? rules : NULL;
    store->apart_count = store->apart == NULL ? 0 : count;
}

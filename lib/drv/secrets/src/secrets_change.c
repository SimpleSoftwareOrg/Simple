#include <string.h>

#include "lib/drv/secrets/src/secrets_internal.h"

enum { SECRETS_BOOK_MODE = 0600 };

typedef struct secrets_step {
    const keybook_rule *rule;
    const secrets_change *change;
    const secrets_gate *gate;
    keybook_fact *facts;
} secrets_step;

static const keybook_rule *secrets_rule_numbered(const secrets_keys *keys, uint32_t number) {
    for (size_t index = 0; index < keys->config.rule_count; index++) {
        if (keys->config.rules[index].number == number) {
            return &keys->config.rules[index];
        }
    }
    return NULL;
}

static bool secrets_change_brings(const secrets_change *change) {
    return change->kind == SECRETS_KEY_SET || change->kind == SECRETS_KEY_RENEW;
}

static bool secrets_change_ok(const secrets *store, const secrets_change *change) {
    if (store->keys.state == SECRETS_BOOK_CLOSED || change == NULL || !secrets_view_ok(change->value)) {
        return false;
    }
    if (change->kind == SECRETS_KEY_BACK || change->kind == SECRETS_KEY_REMOVE) {
        return change->value.len == 0;
    }
    return secrets_change_brings(change) && (change->value.len == 0 || secrets_outside(store, change->value));
}

static bool secrets_key_answers(const secrets *store, core_str_t name) {
    if (keybook_holds(&store->keys.book, name)) {
        return keybook_value(&store->keys.book, name).len > 0;
    }
    return credfile_value(&store->index, name).len > 0;
}

static secrets_key_rc secrets_change_refusal(secrets *store, const keybook_rule *rule, const secrets_change *change) {
    if (rule == NULL) {
        return SECRETS_KEY_E_RULE;
    }
    if (secrets_change_brings(change) && !keybook_form_ok(rule, change->value)) {
        return SECRETS_KEY_E_FORM;
    }
    if (store->keys.state == SECRETS_BOOK_UNSURE) {
        return SECRETS_KEY_E_FILE;
    }
    if (store->keys.state != SECRETS_BOOK_READY && secrets_book_read(store) != NULL) {
        return SECRETS_KEY_E_FILE;
    }
    if (change->kind == SECRETS_KEY_RENEW && !secrets_key_answers(store, core_str_from_cstr(rule->name))) {
        return SECRETS_KEY_E_ABSENT;
    }
    return SECRETS_KEY_OK;
}

static secrets_key_rc secrets_book_result(keybook_rc result) {
    switch (result) {
    case KEYBOOK_OK:
        return SECRETS_KEY_OK;
    case KEYBOOK_SAME:
        return SECRETS_KEY_E_SAME;
    case KEYBOOK_ABSENT:
    case KEYBOOK_NO_PREVIOUS:
        return SECRETS_KEY_E_ABSENT;
    case KEYBOOK_FULL:
    case KEYBOOK_SPENT:
        return SECRETS_KEY_E_FULL;
    default:
        return SECRETS_KEY_E_FILE;
    }
}

static bool secrets_draft_write(secrets_keys *keys) {
    const ports_kfs_t *dir = &keys->config.dir;
    size_t len = 0;
    ports_kfs_err_t written = PORTS_KFS_E_ARG;
    if (keybook_write(&keys->draft, keys->file, sizeof keys->file, &len) == KEYBOOK_OK) {
        written = dir->ops->replace(dir->ctx, keys->config.file, (ports_bytes_t){keys->file, len}, SECRETS_BOOK_MODE);
    }
    secrets_wipe(keys->file, sizeof keys->file);
    return written == PORTS_KFS_OK;
}

bool secrets_keys_keep(secrets *store) {
    bool kept;
    if (store == NULL || store->keys.state != SECRETS_BOOK_READY) {
        return false;
    }
    memcpy(&store->keys.draft, &store->keys.book, sizeof store->keys.draft);
    kept = secrets_draft_write(&store->keys);
    keybook_wipe(&store->keys.draft);
    return kept;
}

static secrets_key_rc secrets_draft_make(secrets_keys *keys, const secrets_step *step) {
    keybook_rc result;
    memcpy(&keys->draft, &keys->book, sizeof keys->draft);
    result = secrets_change_apply(&keys->draft, step->rule, step->change);
    if (result == KEYBOOK_OK) {
        result = keybook_facts(&keys->draft, core_str_from_cstr(step->rule->name), step->facts);
    }
    return secrets_book_result(result);
}

static secrets_key_rc secrets_change_commit(secrets *store, const secrets_step *step) {
    secrets_keys *keys = &store->keys;
    secrets_key_rc made = secrets_draft_make(keys, step);
    if (made != SECRETS_KEY_OK) {
        return made;
    }
    if (step->change->kind != SECRETS_KEY_REMOVE && secrets_twin(store, &keys->draft, step->rule)) {
        return SECRETS_KEY_E_TWIN;
    }
    if (step->gate != NULL && !step->gate->passes(step->gate->context, step->facts)) {
        return SECRETS_KEY_E_GATE;
    }
    if (!secrets_draft_write(keys)) {
        return secrets_book_settle(store, step->rule, step->change);
    }
    memcpy(&keys->book, &keys->draft, sizeof keys->book);
    return SECRETS_KEY_OK;
}

static void secrets_change_end(secrets *store, const secrets_step *step, secrets_key_rc result) {
    keybook_wipe(&store->keys.draft);
    if (result == SECRETS_KEY_OK || result == SECRETS_KEY_E_UNSURE) {
        secrets_drop_taken(store, step->rule);
    }
    if (result != SECRETS_KEY_OK) {
        memset(step->facts, 0, sizeof *step->facts);
    }
}

secrets_key_rc secrets_key_change_if(secrets *store, const secrets_change *change, const secrets_gate *gate, keybook_fact *facts) {
    secrets_step step = {.rule = NULL, .change = change, .gate = gate, .facts = facts};
    secrets_key_rc result;
    if (store == NULL || facts == NULL || !secrets_change_ok(store, change) || (gate != NULL && gate->passes == NULL)) {
        return SECRETS_KEY_E_ARG;
    }
    memset(facts, 0, sizeof *facts);
    step.rule = secrets_rule_numbered(&store->keys, change->number);
    result = secrets_change_refusal(store, step.rule, change);
    if (result != SECRETS_KEY_OK) {
        return result;
    }
    result = secrets_change_commit(store, &step);
    secrets_change_end(store, &step, result);
    return result;
}

secrets_key_rc secrets_key_change(secrets *store, const secrets_change *change, keybook_fact *facts) {
    return secrets_key_change_if(store, change, NULL, facts);
}

secrets_key_rc secrets_key_facts(const secrets *store, uint32_t number, keybook_fact *facts) {
    const keybook_rule *rule;
    if (store == NULL || facts == NULL || store->keys.state == SECRETS_BOOK_CLOSED) {
        return SECRETS_KEY_E_ARG;
    }
    memset(facts, 0, sizeof *facts);
    rule = secrets_rule_numbered(&store->keys, number);
    if (rule == NULL) {
        return SECRETS_KEY_E_RULE;
    }
    if (store->keys.state != SECRETS_BOOK_READY) {
        return SECRETS_KEY_E_FILE;
    }
    return secrets_book_result(keybook_facts(&store->keys.book, core_str_from_cstr(rule->name), facts));
}

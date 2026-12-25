#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/askbook/askbook.h"
#include "lib/ds/askbook/src/askbook_internal.h"

typedef askbook_rc (*fact_rule)(askbook *book, const askbook_fact *fact);

static const fact_rule rules[] = {
    [ASKBOOK_ASKED] = askbook_enter,
    [ASKBOOK_ANSWERED] = askbook_hear,
    [ASKBOOK_OVERRULED] = askbook_overrule,
    [ASKBOOK_TAKEN_BACK] = askbook_take_back,
    [ASKBOOK_SILENT] = askbook_end_by_silence,
    [ASKBOOK_DECIDED] = askbook_decide,
    [ASKBOOK_NEWER_PAPER] = askbook_renew_paper,
    [ASKBOOK_WITHDRAWN] = askbook_withdraw,
    [ASKBOOK_ITEM_CLOSED] = askbook_close_item,
    [ASKBOOK_VERSION_STOPPED] = askbook_stop_version,
    [ASKBOOK_REPLIED] = askbook_hear_reply,
};

askbook_rc askbook_apply(askbook *book, const askbook_fact *fact) {
    uint32_t kind = (uint32_t)fact->kind;
    if (kind == ASKBOOK_NO_FACT || kind >= sizeof rules / sizeof rules[0]) return ASKBOOK_UNKNOWN_FACT;
    return rules[kind](book, fact);
}

bool askbook_same_key(const askbook_key *left, const askbook_key *right) {
    return left->seq == right->seq && left->cluster == right->cluster && left->epoch == right->epoch;
}

bool askbook_is_key(const askbook_key *key) {
    return key->seq != 0 || key->cluster != 0 || key->epoch != 0;
}

bool askbook_is_paper(const askbook_paper *paper) {
    uint32_t bits = 0;
    for (uint32_t index = 0; index < ASKBOOK_HASH_BYTES; index++) bits |= paper->hash[index];
    return bits != 0 && paper->length != 0;
}

static uint32_t index_of(const askbook *book, const askbook_key *ask) {
    uint32_t index = 0;
    while (index < book->count && !askbook_same_key(&book->asks[index].question.ask, ask)) index++;
    return index;
}

const askbook_ask *askbook_find(const askbook *book, const askbook_key *ask) {
    uint32_t index = index_of(book, ask);
    return index == book->count ? NULL : &book->asks[index];
}

askbook_ask *askbook_row(askbook *book, const askbook_key *ask) {
    uint32_t index = index_of(book, ask);
    return index == book->count ? NULL : &book->asks[index];
}

const askbook_ask *askbook_due(const askbook *book, uint64_t time_s) {
    for (uint32_t index = 0; index < book->count; index++) {
        const askbook_ask *ask = &book->asks[index];
        if (askbook_is_open(ask) && !askbook_waits(&ask->question) && askbook_is_due(ask, time_s)) return ask;
    }
    return NULL;
}

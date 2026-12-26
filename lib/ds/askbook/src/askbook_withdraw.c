#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/askbook/askbook.h"
#include "lib/ds/askbook/src/askbook_internal.h"

typedef bool (*about)(const askbook_question *question, const askbook_fact *fact);

static void end(askbook *book, askbook_ask *ask, uint64_t time_s) {
    askbook_settlement settlement = {.time_s = time_s, .how = ASKBOOK_BY_WITHDRAWAL};
    askbook_settle(book, ask, &settlement);
}

askbook_rc askbook_withdraw(askbook *book, const askbook_fact *fact) {
    askbook_ask *ask = askbook_row(book, &fact->ask);
    if (ask == NULL) return ASKBOOK_NO_SUCH_ASK;
    if (!askbook_is_open(ask)) return ASKBOOK_ALREADY_SETTLED;
    if (ask->question.asker != fact->asker) return ASKBOOK_MAY_NOT;
    end(book, ask, fact->time_s);
    return ASKBOOK_APPLIED;
}

static askbook_rc withdraw_all(askbook *book, const askbook_fact *fact, about belongs) {
    uint32_t before = book->open;
    for (uint32_t index = 0; index < book->count; index++) {
        askbook_ask *ask = &book->asks[index];
        if (askbook_is_open(ask) && belongs(&ask->question, fact)) end(book, ask, fact->time_s);
    }
    return book->open == before ? ASKBOOK_NOTHING_OPEN : ASKBOOK_APPLIED;
}

static bool is_of_item(const askbook_question *question, const askbook_fact *fact) {
    return askbook_is_key(&question->item) && askbook_same_key(&question->item, &fact->item);
}

askbook_rc askbook_close_item(askbook *book, const askbook_fact *fact) {
    return withdraw_all(book, fact, is_of_item);
}

static bool approves(askbook_kind kind) {
    return kind == ASKBOOK_LIVE_ONLY_FOR_YOU || kind == ASKBOOK_APPROVE || kind == ASKBOOK_VERSION_FOR_ALL;
}

static bool is_of_version(const askbook_question *question, const askbook_fact *fact) {
    return approves(question->kind) && memcmp(question->paper.hash, fact->paper.hash, sizeof fact->paper.hash) == 0;
}

askbook_rc askbook_stop_version(askbook *book, const askbook_fact *fact) {
    return withdraw_all(book, fact, is_of_version);
}

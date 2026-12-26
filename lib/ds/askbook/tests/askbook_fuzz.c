#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/askbook/askbook.h"

enum { RECORD = 5, FACTS = 256, ASKS = 32, KINDS = 14, FACT_KINDS = 12, PEOPLE = 3, ITEMS = 4, EDGES = 4, STEP = 8 };
enum { HALF = 128, FULL_FROM = 240, FILLED = 1100, KEPT_OPEN = 485, OWNER_BIT = 128, TEAM_BIT = 64, OPEN_BIT = 128, FAULTS = 9 };

static askbook g_book;
static askbook g_before;
static askbook g_again;
static askbook_fact g_facts[FACTS];
static askbook_fact g_fact;
static uint32_t g_accepted;
static askbook g_start;
static askbook g_full;
static const askbook *g_first;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t mostly(uint32_t detail, uint32_t most) {
    return detail == 0 ? 0 : detail % most + 1u;
}

static uint64_t asker_of(uint32_t detail) {
    uint32_t asker = mostly(detail, 2);
    return asker == 2 ? FAULTS : asker;
}

static askbook_paper paper_of(uint32_t detail) {
    askbook_paper paper = {.length = mostly(detail, 2)};
    paper.hash[paper.length] = paper.length == 0 ? 0 : 1;
    return paper;
}

static uint64_t time_of(uint8_t high, uint8_t low) {
    static const uint32_t edges[EDGES] = {0, 1, ASKBOOK_MINUTE_S / 2, ASKBOOK_MINUTE_S - 1};
    if (high == UINT8_MAX) return UINT64_MAX - low;
    return UINT64_C(0) + high / EDGES * ASKBOOK_MINUTE_S + edges[low % EDGES];
}

static void add_details(askbook_question *question, uint32_t detail) {
    question->project = mostly(detail, PEOPLE);
    question->why = (askbook_why)mostly(detail, ASKBOOK_TOO_LITTLE_USE + 1);
    question->place = (askbook_place)mostly(detail, ASKBOOK_ON_A_COPY + 1);
    question->reach = (askbook_reach)mostly(detail, ASKBOOK_ALL_USERS + 1);
    question->choices = detail % (ASKBOOK_CHOICES + 2);
    question->recommended = question->choices == 0 ? 0 : detail / STEP % (question->choices + 1);
    question->minutes = detail == UINT8_MAX ? UINT32_MAX : mostly(detail, 2);
}

static askbook_question question_of(const uint8_t *record) {
    askbook_question question = {.kind = (askbook_kind)(record[2] % KINDS), .person = mostly(record[3], PEOPLE)};
    question.ask.seq = record[1] % ASKS;
    question.item.seq = record[1] / ASKS % ITEMS;
    question.asker = asker_of(record[3]);
    question.paper = paper_of(record[4]);
    question.undo = record[3] >= HALF ? ASKBOOK_LASTS : ASKBOOK_CAN_BE_UNDONE;
    question.from = record[2] >= HALF ? ASKBOOK_FROM_OTHERS : ASKBOOK_FROM_AGENT;
    add_details(&question, record[4]);
    return question;
}

static void see_the_paper(askbook_fact *fact, uint8_t detail) {
    const askbook_ask *ask = askbook_find(&g_book, &fact->ask);
    askbook_paper paper = detail >= HALF || ask == NULL ? paper_of(detail) : ask->question.paper;
    memcpy(fact->seen, paper.hash, sizeof fact->seen);
}

static void read_fact(askbook_fact *fact, const uint8_t *record) {
    memset(fact, 0, sizeof *fact);
    fact->kind = (askbook_fact_kind)(record[0] % FACT_KINDS);
    fact->person = mostly(record[2], PEOPLE);
    fact->question = question_of(record);
    fact->ask.seq = record[1] % ASKS;
    fact->item.seq = record[1] % ITEMS;
    fact->asker = asker_of(record[2]);
    fact->time_s = time_of(record[3], record[4]);
    fact->paper = paper_of(record[3]);
    fact->answer = (askbook_answer)(record[2] / PEOPLE % (ASKBOOK_LATER + 2));
    fact->choice = record[4] % (ASKBOOK_CHOICES + 2);
    fact->owner = (record[0] & OWNER_BIT) != 0;
    fact->team = (record[0] & TEAM_BIT) != 0;
    fact->step_open = (record[2] & OPEN_BIT) != 0;
    see_the_paper(fact, record[4]);
}

static bool needs_a_person(const askbook_question *question) {
    static const bool may_go_on[KINDS] = {
        [ASKBOOK_CONFIRM_EXAMPLES] = true, [ASKBOOK_LOOK_AT_MOCKUPS] = true, [ASKBOOK_CHOOSE] = true,
        [ASKBOOK_START_THIS] = true, [ASKBOOK_PRIORITY] = true,
    };
    return question->undo != ASKBOOK_CAN_BE_UNDONE || !may_go_on[question->kind];
}

static bool without_a_person(askbook_how how) {
    return how == ASKBOOK_BY_SILENCE || how == ASKBOOK_BY_LIMIT || how == ASKBOOK_BY_AGENT;
}

static askbook_how how_of(askbook_fact_kind kind) {
    if (kind == ASKBOOK_ASKED) return ASKBOOK_BY_LIMIT;
    if (kind == ASKBOOK_SILENT) return ASKBOOK_BY_SILENCE;
    if (kind == ASKBOOK_DECIDED) return ASKBOOK_BY_AGENT;
    return kind == ASKBOOK_ANSWERED || kind == ASKBOOK_OVERRULED ? ASKBOOK_BY_PERSON : ASKBOOK_BY_WITHDRAWAL;
}

static bool may_answer(const askbook_question *question, const askbook_fact *fact) {
    bool team = fact->team && question->project != 0;
    if (fact->person == 0) return false;
    if (question->kind == ASKBOOK_VERSION_FOR_ALL) return team;
    return fact->owner || fact->person == question->person || (team && question->kind == ASKBOOK_LIVE_ONLY_FOR_YOU);
}

static bool may_have_none(const askbook_question *question) {
    return question->kind != ASKBOOK_CHOOSE || (question->asker == FAULTS && question->undo != ASKBOOK_CAN_BE_UNDONE);
}

static void check_refused(const askbook_fact *fact, askbook_rc rc) {
    const askbook_ask *ask = askbook_find(&g_book, &fact->ask);
    bool answered = fact->kind == ASKBOOK_ANSWERED || fact->kind == ASKBOOK_OVERRULED;
    if (answered && rc == ASKBOOK_MAY_NOT) require(!may_answer(&ask->question, fact));
    if (fact->kind != ASKBOOK_ASKED || rc != ASKBOOK_NO_SUCH_CHOICE) return;
    require(fact->question.choices != 0 || !may_have_none(&fact->question));
}

static void check_person(const askbook_ask *ask, const askbook_fact *fact) {
    require(ask->settled.person != 0 && ask->settled.person == fact->person);
    require(may_answer(&ask->question, fact));
    require(memcmp(ask->question.paper.hash, fact->seen, sizeof fact->seen) == 0);
}

static void check_silence(const askbook_ask *ask, const askbook_fact *fact) {
    uint64_t wait = UINT64_C(1) * ask->question.minutes * ASKBOOK_MINUTE_S;
    require(wait != 0 && fact->time_s >= ask->counts_from_s && fact->time_s - ask->counts_from_s >= wait);
    require(ask->settled.choice == ask->question.recommended);
}

static uint32_t choices_before(uint32_t person) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < g_before.count; index++) {
        const askbook_question *question = &g_before.asks[index].question;
        bool counts = question->kind == ASKBOOK_CHOOSE && question->from == ASKBOOK_FROM_AGENT && question->person == person;
        if (counts && g_before.asks[index].settled.how == ASKBOOK_STANDS_OPEN) count++;
    }
    return count;
}

static void check_limit(const askbook_ask *ask) {
    const askbook_question *question = &ask->question;
    bool choice = question->kind == ASKBOOK_CHOOSE && question->from == ASKBOOK_FROM_AGENT && !needs_a_person(question);
    bool over = choice && choices_before(question->person) >= ASKBOOK_AGENT_CHOICES;
    require(ask->settled.how == (over ? ASKBOOK_BY_LIMIT : ASKBOOK_STANDS_OPEN));
}

static void check_settled(const askbook_ask *ask, const askbook_fact *fact) {
    askbook_how how = ask->settled.how;
    require(how == how_of(fact->kind) && ask->settled.time_s == fact->time_s && ask->settled.number <= g_book.settlements);
    require(!without_a_person(how) || !needs_a_person(&ask->question));
    require(ask->settled.choice <= ask->question.choices);
    if (how == ASKBOOK_BY_PERSON) check_person(ask, fact);
    if (how == ASKBOOK_BY_SILENCE) check_silence(ask, fact);
    if (how == ASKBOOK_BY_AGENT) require(ask->settled.decision.length != 0);
}

static void check_taken_back(const askbook_ask *before, const askbook_fact *fact) {
    require(fact->kind == ASKBOOK_TAKEN_BACK && before->settled.how == ASKBOOK_BY_PERSON && fact->step_open);
    require(before->question.undo == ASKBOOK_CAN_BE_UNDONE && (fact->owner || fact->person == before->settled.person));
}

static void check_pushed_out(const askbook_ask *before) {
    require(before->settled.how != ASKBOOK_STANDS_OPEN);
    for (uint32_t index = 0; index < ASKBOOK_ROWS; index++) {
        const askbook_ask *other = &g_before.asks[index];
        require(other->settled.how == ASKBOOK_STANDS_OPEN || other->settled.number >= before->settled.number);
    }
}

static void check_new(uint32_t place, const askbook_fact *fact) {
    const askbook_ask *ask = &g_book.asks[place];
    require(fact->kind == ASKBOOK_ASKED && memcmp(&ask->question, &fact->question, sizeof ask->question) == 0);
    for (uint32_t index = 0; index < g_book.count; index++) {
        require(index == place || g_book.asks[index].question.ask.seq != ask->question.ask.seq);
    }
    if (place < g_before.count) check_pushed_out(&g_before.asks[place]);
    require(ask->question.kind < ASKBOOK_MONEY || ask->question.undo != ASKBOOK_CAN_BE_UNDONE);
    require(ask->question.choices != 0 || may_have_none(&ask->question));
    check_limit(ask);
    if (ask->settled.how != ASKBOOK_STANDS_OPEN) check_settled(ask, fact);
}

static void check_change(const askbook_ask *before, const askbook_ask *ask, const askbook_fact *fact) {
    askbook_how was = before->settled.how;
    if (memcmp(&before->settled, &ask->settled, sizeof ask->settled) == 0) return;
    if (ask->settled.how == ASKBOOK_STANDS_OPEN) {
        check_taken_back(before, fact);
        return;
    }
    require(was == ASKBOOK_STANDS_OPEN || (fact->kind == ASKBOOK_OVERRULED && without_a_person(was)));
    require(ask->settled.overruled == was);
    check_settled(ask, fact);
}

static void check_book(const askbook_fact *fact) {
    uint32_t open = 0;
    for (uint32_t index = 0; index < g_book.count; index++) {
        const askbook_ask *ask = &g_book.asks[index];
        const askbook_ask *before = &g_before.asks[index];
        if (ask->settled.how == ASKBOOK_STANDS_OPEN) open++;
        if (memcmp(ask, before, sizeof *ask) == 0) continue;
        if (index >= g_before.count || before->question.ask.seq != ask->question.ask.seq) check_new(index, fact);
        else check_change(before, ask, fact);
    }
    require(open == g_book.open && open <= ASKBOOK_OPEN_MOST && g_book.count <= ASKBOOK_ROWS);
}

static void step(const askbook_fact *fact) {
    memcpy(&g_before, &g_book, sizeof g_before);
    askbook_rc rc = askbook_apply(&g_book, fact);
    if (rc != ASKBOOK_APPLIED) {
        require(memcmp(&g_book, &g_before, sizeof g_book) == 0);
        check_refused(fact, rc);
        return;
    }
    check_book(fact);
    g_facts[g_accepted] = *fact;
    g_accepted++;
}

static void enter(askbook *book, askbook_kind kind, askbook_undo undo) {
    askbook_question *question = &g_fact.question;
    memset(&g_fact, 0, sizeof g_fact);
    g_fact.kind = ASKBOOK_ASKED;
    add_details(question, STEP + 1);
    question->ask.seq = book->count + 1u;
    question->item.seq = question->ask.seq % ITEMS;
    question->asker = 1;
    question->paper = paper_of(1);
    question->kind = kind;
    question->person = 1;
    question->undo = undo;
    question->from = ASKBOOK_FROM_AGENT;
    require(askbook_apply(book, &g_fact) == ASKBOOK_APPLIED);
}

static void answer(askbook *book) {
    askbook_paper paper = paper_of(1);
    enter(book, ASKBOOK_START_THIS, ASKBOOK_CAN_BE_UNDONE);
    memset(&g_fact, 0, sizeof g_fact);
    g_fact.kind = ASKBOOK_ANSWERED;
    g_fact.answer = ASKBOOK_SEND_BACK;
    g_fact.person = 1;
    g_fact.ask.seq = book->count;
    memcpy(g_fact.seen, paper.hash, sizeof g_fact.seen);
    require(askbook_apply(book, &g_fact) == ASKBOOK_APPLIED);
}

static void fill(void) {
    for (uint32_t index = 0; index < FILLED; index++) {
        g_fact = (askbook_fact){.kind = ASKBOOK_ASKED, .question = {.asker = 1, .kind = ASKBOOK_MONEY, .person = 1}};
        g_fact.question.ask.seq = ASKS + index;
        require(askbook_apply(&g_full, &g_fact) == ASKBOOK_APPLIED);
        if (index < KEPT_OPEN) continue;
        g_fact.kind = ASKBOOK_WITHDRAWN;
        g_fact.asker = 1;
        g_fact.ask.seq = ASKS + index;
        require(askbook_apply(&g_full, &g_fact) == ASKBOOK_APPLIED);
    }
}

static void prepare(void) {
    if (g_full.count != 0) return;
    for (uint32_t kind = ASKBOOK_CONFIRM_EXAMPLES; kind <= ASKBOOK_PUBLIC_TEXT; kind++) {
        enter(&g_start, (askbook_kind)kind, ASKBOOK_LASTS);
        if (kind < ASKBOOK_MONEY) enter(&g_start, (askbook_kind)kind, ASKBOOK_CAN_BE_UNDONE);
    }
    for (uint32_t choices = 2; choices < ASKBOOK_AGENT_CHOICES; choices++) enter(&g_start, ASKBOOK_CHOOSE, ASKBOOK_CAN_BE_UNDONE);
    for (uint32_t answers = 0; answers < ITEMS; answers++) answer(&g_start);
    memcpy(&g_full, &g_start, sizeof g_full);
    fill();
}

static void check_refold(void) {
    memcpy(&g_again, g_first, sizeof g_again);
    for (uint32_t index = 0; index < g_accepted; index++) require(askbook_apply(&g_again, &g_facts[index]) == ASKBOOK_APPLIED);
    require(memcmp(&g_again, &g_book, sizeof g_book) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    prepare();
    g_first = size != 0 && data[0] >= FULL_FROM ? &g_full : &g_start;
    g_accepted = 0;
    memcpy(&g_book, g_first, sizeof g_book);
    for (size_t at = 1; at + RECORD <= size && g_accepted < FACTS; at += RECORD) {
        read_fact(&g_fact, data + at);
        step(&g_fact);
    }
    check_refold();
    return 0;
}

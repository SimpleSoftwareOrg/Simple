#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/askbook/askbook.h"

enum {
    RECORD = 6,
    STEPS = 200,
    GRANT_NUMS = 80,
    MAX_DAYS_STEP = 41,
    START_S = 1000000,
    OP_COUNT = 8,
    KIND_POOL = 5,
    OPEN_ASK_POOL = 24,
    ALONE_MOST = 200
};

typedef enum {
    OP_GIVE = 0,
    OP_BACK,
    OP_ASK,
    OP_ANSWER,
    OP_OVERRULE,
    OP_TAKE_BACK,
    OP_REPLY,
    OP_SILENT
} fuzz_op;

typedef struct fuzz_event {
    fuzz_op op;
    askbook_giving giving;
    askbook_grant_back back;
    askbook_fact fact;
} fuzz_event;

typedef struct model_grant {
    uint64_t number;
    uint64_t until_s;
    uint32_t person;
    uint32_t project;
    askbook_kind kind;
    askbook_over over;
    uint32_t times;
    uint32_t used;
    askbook_grant_end ended;
} model_grant;

typedef struct model_alone {
    uint64_t number;
    uint64_t time_s;
} model_alone;

typedef struct model_clock {
    uint64_t questions_back;
    uint64_t counts_from_s;
} model_clock;

static askbook g_book;
static askbook g_before;
static askbook g_replay;
static fuzz_event g_events[STEPS];
static uint32_t g_event_count;
static model_grant g_grants[ASKBOOK_GRANTS_MOST];
static model_alone g_alone[ALONE_MOST];
static uint32_t g_alone_count;
static model_clock g_clocks[STEPS + 1];
static uint64_t g_time_s;
static fuzz_event g_event;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool never_covered(askbook_kind kind) {
    return kind == ASKBOOK_APPROVE || kind == ASKBOOK_LIVE_ONLY_FOR_YOU || kind == ASKBOOK_MONEY;
}

static bool model_holds(const model_grant *grant, uint64_t time_s) {
    if (grant->number == 0 || grant->ended != ASKBOOK_GRANT_HOLDS) return false;
    return time_s <= grant->until_s;
}

static model_grant *model_find(uint64_t number) {
    if (number == 0) return NULL;
    for (uint32_t index = 0; index < ASKBOOK_GRANTS_MOST; index++) {
        if (g_grants[index].number == number) return &g_grants[index];
    }
    return NULL;
}

static model_grant *model_place(uint64_t time_s) {
    model_grant *place = NULL;
    for (uint32_t index = 0; index < ASKBOOK_GRANTS_MOST; index++) {
        model_grant *grant = &g_grants[index];
        if (model_holds(grant, time_s)) continue;
        if (place == NULL || grant->number < place->number) place = grant;
    }
    return place;
}

static bool model_covers(const model_grant *grant, const askbook_question *question) {
    bool may = question->undo == ASKBOOK_CAN_BE_UNDONE || question->standing == ASKBOOK_MAY_STAND;
    bool there = grant->over == ASKBOOK_ALL_PROJECTS || grant->project == question->project;
    return may && there && grant->kind == question->kind && (question->choices == 0 || question->recommended != 0);
}

static bool model_narrower(const model_grant *left, const model_grant *right) {
    if (left->over != right->over) return left->over == ASKBOOK_ONE_PROJECT;
    return left->until_s != right->until_s ? left->until_s < right->until_s : left->number < right->number;
}

static model_grant *model_best(const askbook_question *question, uint64_t time_s) {
    model_grant *best = NULL;
    for (uint32_t index = 0; index < ASKBOOK_GRANTS_MOST; index++) {
        model_grant *grant = &g_grants[index];
        if (!model_holds(grant, time_s) || !model_covers(grant, question)) continue;
        if (best == NULL || model_narrower(grant, best)) best = grant;
    }
    return best;
}

static void record_alone(uint64_t number, uint64_t time_s) {
    require(g_alone_count < ALONE_MOST);
    g_alone[g_alone_count] = (model_alone){.number = number, .time_s = time_s};
    g_alone_count++;
}

static void drop_alone(uint64_t number) {
    for (uint32_t index = 0; index < g_alone_count; index++) {
        if (g_alone[index].number != number) continue;
        g_alone[index] = g_alone[g_alone_count - 1u];
        g_alone_count--;
        return;
    }
}

static bool same_ask_name(const askbook_question *left, const askbook_question *right) {
    if (left->own == 0 || left->own != right->own) return false;
    if (left->asker != right->asker || left->project != right->project) return false;
    if (left->item.seq != right->item.seq || left->item.cluster != right->item.cluster || left->item.epoch != right->item.epoch) {
        return false;
    }
    return left->about_kind == right->about_kind && left->about == right->about && left->about_part == right->about_part;
}

static void check_unique_names(void) {
    for (uint32_t left = 0; left < g_book.count; left++) {
        const askbook_ask *first = &g_book.asks[left];
        if (first->settled.how != ASKBOOK_STANDS_OPEN) continue;
        for (uint32_t right = left + 1u; right < g_book.count; right++) {
            const askbook_ask *second = &g_book.asks[right];
            if (second->settled.how != ASKBOOK_STANDS_OPEN) continue;
            require(!same_ask_name(&first->question, &second->question));
        }
    }
}

static void check_grants(void) {
    for (uint32_t index = 0; index < ASKBOOK_GRANTS_MOST; index++) {
        const model_grant *model = &g_grants[index];
        const askbook_grant *actual;
        if (model->number == 0) continue;
        actual = askbook_grant_find(&g_book, model->number);
        require(actual != NULL);
        require(actual->used == model->used);
        require(actual->ended == model->ended);
        require(actual->person == model->person);
        require(askbook_grant_ended(actual, g_time_s) == (model->ended != ASKBOOK_GRANT_HOLDS ? model->ended :
                (g_time_s > model->until_s ? ASKBOOK_TIME_IS_OVER : ASKBOOK_GRANT_HOLDS)));
    }
}

static void check_alone_since(uint64_t since_s) {
    uint64_t after = 0;
    for (;;) {
        const askbook_ask *found = askbook_alone(&g_book, since_s, after);
        uint64_t best_num = 0;
        for (uint32_t index = 0; index < g_alone_count; index++) {
            if (g_alone[index].time_s < since_s || g_alone[index].number <= after) continue;
            if (best_num == 0 || g_alone[index].number < best_num) best_num = g_alone[index].number;
        }
        if (best_num == 0) {
            require(found == NULL);
            return;
        }
        require(found != NULL && found->settled.number == best_num);
        after = best_num;
    }
}

static void check_no_never_covered(void) {
    for (uint32_t index = 0; index < g_book.count; index++) {
        const askbook_ask *ask = &g_book.asks[index];
        if (never_covered(ask->question.kind)) require(ask->settled.how != ASKBOOK_BY_STANDING_YES);
    }
}

static askbook_kind pool_kind(uint8_t byte) {
    static const askbook_kind pool[KIND_POOL] = {ASKBOOK_VERSION_FOR_ALL, ASKBOOK_START_THIS, ASKBOOK_APPROVE,
                                                 ASKBOOK_LIVE_ONLY_FOR_YOU, ASKBOOK_MONEY};
    return pool[byte % KIND_POOL];
}

static askbook_paper make_paper(uint8_t mark) {
    askbook_paper paper = {.length = 10};
    paper.hash[0] = 1;
    paper.hash[ASKBOOK_HASH_BYTES - 1] = mark == 0 ? 1 : mark;
    return paper;
}

static void fill_give(const uint8_t *rec) {
    askbook_giving *giving = &g_event.giving;
    int32_t delta_days = (int32_t)(rec[3] % 100) - 5;
    uint64_t until_s = delta_days >= 0 ? g_time_s + UINT64_C(1) * (uint32_t)delta_days * ASKBOOK_DAY_S : g_time_s - 1u;
    giving->time_s = g_time_s;
    giving->owner = (rec[4] & 1u) != 0;
    giving->grant.number = rec[1] % GRANT_NUMS + 1u;
    giving->grant.act = (rec[4] & 2u) != 0 ? 890u : 0u;
    giving->grant.until_s = until_s;
    giving->grant.person = (uint32_t)(rec[4] % 3u) + 1u;
    giving->grant.kind = pool_kind(rec[2]);
    giving->grant.over = (rec[2] & 16u) != 0 ? ASKBOOK_ALL_PROJECTS : ASKBOOK_ONE_PROJECT;
    giving->grant.project = giving->grant.over == ASKBOOK_ONE_PROJECT ? (uint32_t)(rec[2] % 3u) + 1u : 0u;
    giving->grant.times = (rec[4] & 4u) != 0 ? UINT32_MAX : (uint32_t)(rec[4] % 3u) + 1u;
    giving->grant.words_length = 4;
    memcpy(giving->grant.words, "okay", 4);
}

static void fill_back(const uint8_t *rec) {
    g_event.back.number = rec[1] % GRANT_NUMS + 1u;
    g_event.back.person = rec[2] % 4u;
    g_event.back.owner = (rec[3] & 1u) != 0;
    g_event.back.time_s = g_time_s;
}

static void fill_ask(const uint8_t *rec, uint32_t step_num) {
    askbook_question *question = &g_event.fact.question;
    g_event.fact.kind = ASKBOOK_ASKED;
    g_event.fact.time_s = g_time_s;
    question->ask = (askbook_key){.seq = step_num + 1u, .cluster = 1, .epoch = 1};
    question->item = (askbook_key){.seq = rec[3] % 3u + 1u, .cluster = 1, .epoch = 1};
    question->asker = 1;
    question->about = rec[4] % 2u;
    question->paper = make_paper(1);
    question->kind = (askbook_kind)(rec[1] % (ASKBOOK_PUBLIC_TEXT + 1u));
    question->person = 2;
    question->project = rec[2] % 4u;
    question->why = ASKBOOK_PLAN_ASKS;
    question->place = ASKBOOK_LIVE;
    question->reach = ASKBOOK_A_SHARE;
    question->minutes = 30;
    question->undo = question->kind < ASKBOOK_MONEY && (rec[3] & 8u) != 0 ? ASKBOOK_CAN_BE_UNDONE : ASKBOOK_LASTS;
    question->standing = (askbook_standing)(rec[2] / 16u % 4u);
    question->about_kind = rec[4] / 2u % 2u;
    question->about_part = rec[4] / 4u % 2u;
    question->own = rec[4] / 8u % 3u;
    if (question->kind == ASKBOOK_CHOOSE) {
        question->choices = 3;
        question->recommended = (rec[3] & 16u) != 0 ? 2u : 0u;
    }
}

static void fill_ask_fact(const uint8_t *rec, fuzz_op op) {
    askbook_fact *fact = &g_event.fact;
    askbook_paper paper = make_paper(1);
    fact->time_s = g_time_s;
    fact->ask = (askbook_key){.seq = rec[1] % OPEN_ASK_POOL + 1u, .cluster = 1, .epoch = 1};
    fact->person = (uint32_t)(rec[2] % 3u) + 1u;
    fact->owner = (rec[3] & 1u) != 0;
    fact->team = (rec[3] & 2u) != 0;
    fact->step_open = (rec[3] & 4u) != 0;
    fact->choice = rec[4] % 4u;
    fact->answer = (askbook_answer)(rec[4] % (ASKBOOK_OWN_WORDS + 1u));
    memcpy(fact->seen, paper.hash, sizeof fact->seen);
    if (op == OP_ANSWER) fact->kind = ASKBOOK_ANSWERED;
    else if (op == OP_OVERRULE) fact->kind = ASKBOOK_OVERRULED;
    else if (op == OP_TAKE_BACK) fact->kind = ASKBOOK_TAKEN_BACK;
    else if (op == OP_REPLY) fact->kind = ASKBOOK_REPLIED;
    else fact->kind = ASKBOOK_SILENT;
}

static void make_event(const uint8_t *rec, uint32_t step_num) {
    memset(&g_event, 0, sizeof g_event);
    g_event.op = (fuzz_op)(rec[0] % OP_COUNT);
    if (g_event.op == OP_GIVE) fill_give(rec);
    else if (g_event.op == OP_BACK) fill_back(rec);
    else if (g_event.op == OP_ASK) fill_ask(rec, step_num);
    else fill_ask_fact(rec, g_event.op);
}

static askbook_rc run_event(askbook *book, const fuzz_event *event) {
    if (event->op == OP_GIVE) return askbook_give(book, &event->giving);
    if (event->op == OP_BACK) return askbook_take_grant_back(book, &event->back);
    return askbook_apply(book, &event->fact);
}

static void update_model_ask(void) {
    model_grant *best = model_best(&g_event.fact.question, g_event.fact.time_s);
    const askbook_ask *ask = askbook_find(&g_book, &g_event.fact.question.ask);
    require(ask != NULL);
    if (best == NULL) {
        require(ask->settled.how != ASKBOOK_BY_STANDING_YES);
        return;
    }
    require(ask->settled.how == ASKBOOK_BY_STANDING_YES);
    require(ask->settled.grant == best->number);
    require(ask->settled.person == best->person);
    best->used++;
    if (best->used == best->times) best->ended = ASKBOOK_USED_UP;
    record_alone(ask->settled.number, ask->settled.time_s);
}

static void update_model_after(uint64_t old_settled_num, const askbook_ask *before_ask) {
    if (g_event.op == OP_GIVE) {
        model_grant *place = model_place(g_event.giving.time_s);
        const askbook_grant *src = &g_event.giving.grant;
        require(place != NULL);
        *place = (model_grant){.number = src->number, .until_s = src->until_s, .person = src->person, .project = src->project,
                               .kind = src->kind, .over = src->over, .times = src->times, .used = 0, .ended = ASKBOOK_GRANT_HOLDS};
        return;
    }
    if (g_event.op == OP_BACK) {
        model_grant *grant = model_find(g_event.back.number);
        require(grant != NULL);
        grant->ended = g_event.back.person == grant->person ? ASKBOOK_BACK_BY_GIVER : ASKBOOK_BACK_BY_OWNER;
        return;
    }
    if (g_event.op == OP_ASK) {
        update_model_ask();
        return;
    }
    if (g_event.op == OP_SILENT) record_alone(g_book.settlements, g_event.fact.time_s);
    if (g_event.op == OP_OVERRULE && before_ask != NULL) drop_alone(old_settled_num);
}

static bool starts_the_time(void) {
    askbook_answer answer = g_event.fact.answer;
    if (g_event.op == OP_ANSWER) return answer == ASKBOOK_QUESTION_BACK || answer == ASKBOOK_LATER;
    return g_event.op == OP_ASK || g_event.op == OP_TAKE_BACK || g_event.op == OP_REPLY;
}

static void update_clock(void) {
    const askbook_fact *fact = &g_event.fact;
    model_clock *clock = &g_clocks[g_event.op == OP_ASK ? fact->question.ask.seq : fact->ask.seq];
    if (!starts_the_time()) return;
    clock->counts_from_s = g_time_s;
    if (g_event.op == OP_REPLY) clock->questions_back--;
    else if (g_event.op != OP_ANSWER) clock->questions_back = 0;
    else if (fact->answer == ASKBOOK_QUESTION_BACK) clock->questions_back++;
}

static void check_clocks(void) {
    for (uint32_t index = 0; index < g_book.count; index++) {
        const askbook_ask *ask = &g_book.asks[index];
        const model_clock *clock = &g_clocks[ask->question.ask.seq];
        require(ask->questions_back == clock->questions_back);
        require(ask->counts_from_s == clock->counts_from_s);
    }
}

static askbook_rc reply_result(const askbook_ask *before_ask) {
    if (before_ask == NULL) return ASKBOOK_NO_SUCH_ASK;
    if (before_ask->settled.how != ASKBOOK_STANDS_OPEN) return ASKBOOK_ALREADY_SETTLED;
    return g_clocks[g_event.fact.ask.seq].questions_back == 0 ? ASKBOOK_NO_QUESTION_BACK : ASKBOOK_APPLIED;
}

static bool open_one_has_name(const askbook_question *question) {
    for (uint32_t index = 0; index < g_before.count; index++) {
        const askbook_ask *ask = &g_before.asks[index];
        if (ask->settled.how == ASKBOOK_STANDS_OPEN && same_ask_name(&ask->question, question)) return true;
    }
    return false;
}

static void check_name_result(askbook_rc rc, const askbook_question *question) {
    if (rc == ASKBOOK_APPLIED) require(!open_one_has_name(question));
    if (rc == ASKBOOK_SAME_QUESTION) require(open_one_has_name(question));
}

static void check_result(askbook_rc rc, const askbook_ask *before_ask) {
    if (g_event.op == OP_REPLY) require(rc == reply_result(before_ask));
    if (g_event.op == OP_ASK) check_name_result(rc, &g_event.fact.question);
    if (g_event.op == OP_TAKE_BACK && before_ask != NULL) check_name_result(rc, &before_ask->question);
}

static void check_replay(void) {
    memset(&g_replay, 0, sizeof g_replay);
    for (uint32_t index = 0; index < g_event_count; index++) {
        require(run_event(&g_replay, &g_events[index]) == ASKBOOK_APPLIED);
    }
    require(memcmp(&g_replay, &g_book, sizeof g_book) == 0);
}

static void step_fuzz(const uint8_t *rec, uint32_t step_num) {
    const askbook_ask *before_ask;
    uint64_t old_num;
    askbook_rc rc;
    g_time_s += UINT64_C(1) * (rec[5] % MAX_DAYS_STEP) * ASKBOOK_DAY_S;
    make_event(rec, step_num);
    memcpy(&g_before, &g_book, sizeof g_before);
    before_ask = g_event.op >= OP_ANSWER ? askbook_find(&g_before, &g_event.fact.ask) : NULL;
    old_num = before_ask != NULL ? before_ask->settled.number : 0;
    rc = run_event(&g_book, &g_event);
    check_result(rc, before_ask);
    if (rc != ASKBOOK_APPLIED) {
        require(memcmp(&g_book, &g_before, sizeof g_book) == 0);
        return;
    }
    g_events[g_event_count] = g_event;
    g_event_count++;
    update_model_after(old_num, before_ask);
    if (g_event.op >= OP_ASK) update_clock();
    check_clocks();
    check_grants();
    check_unique_names();
    check_no_never_covered();
    check_alone_since(START_S);
    check_alone_since(g_time_s);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t step_num = 0;
    memset(&g_book, 0, sizeof g_book);
    memset(g_grants, 0, sizeof g_grants);
    memset(g_clocks, 0, sizeof g_clocks);
    g_alone_count = 0;
    g_event_count = 0;
    g_time_s = START_S;
    for (size_t at = 0; at + RECORD <= size && step_num < STEPS; at += RECORD) {
        step_fuzz(data + at, step_num);
        step_num++;
    }
    check_replay();
    return 0;
}

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/landing/hands/tests/hands_kit.h"
#include "lib/sim/testfit/testfit.h"

enum { SAY_LIMIT_MS = 600000, SAY_ANSWER = 70, SAY_TEXT_ROOM = 4096, SAY_TREE = 5000, SAY_COMMIT = 6000, SAY_ATTEMPT = 3 };

static const char answer_text[] = "the answer of a build\n";
static char output[HANDS_KIT_BLOB_ROOM];
static landorder record;

void hands_kit_id(uint8_t place[LANDING_DIGEST_BYTES], uint32_t mark) {
    memset(place, 0, LANDING_DIGEST_BYTES);
    memcpy(place, &mark, sizeof mark);
    memset(place + sizeof mark, 7, HANDS_KIT_ID_BYTES - sizeof mark);
}

void hands_kit_hex(char name[HANDS_NAME_BYTES], const uint8_t *bytes, uint32_t count) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t index = 0; index < count; index++) {
        name[index * 2] = digits[bytes[index] / 16];
        name[index * 2 + 1] = digits[bytes[index] % 16];
    }
    name[count * 2] = '\0';
}

bool hands_kit_offer_of(uint32_t change, uint32_t version, uint32_t project) {
    landing_offered event = {.item = {.seq = change, .cluster = 1, .epoch = 1}, .brought = 1, .word = change, .project = project,
                             .change = change, .version = version, .person = HANDS_KIT_OWNER, .word_kind = LANDING_WORD_ITEM,
                             .source = LANDING_SOURCE_HOOK, .id_bytes = HANDS_KIT_ID_BYTES, .tree_kind = LANDING_TREE_GIT};
    hands_kit_id(event.commit, change * 100 + version);
    return hands_kit_step(HANDS_BIND_OFFERED, &event, sizeof event) == EVTEST_OK;
}

bool hands_kit_offer(uint32_t change, uint32_t project) {
    return hands_kit_offer_of(change, 1, project);
}

bool hands_kit_yes(const hands_kit_yes_row *yes) {
    const hands_change *row = hands_change_of(hands_kit_book(), yes->change);
    landing_agreed event = {.change = yes->change, .version = 1, .person = yes->person, .kind = yes->kind, .class = yes->class,
                            .role = LANDING_ROLE_READER,
                            .id_bytes = HANDS_KIT_ID_BYTES, .answer_to = 5};
    if (row != NULL) event.version = row->version;
    if (row != NULL) memcpy(event.commit, row->commit, sizeof event.commit);
    if (yes->run != 0) event.run = (landing_key){.seq = yes->run, .cluster = 1, .epoch = 1};
    if (yes->kind == LANDING_AGREES_PROTECTED) event.settled = (landing_key){.seq = HANDS_KIT_SETTLED, .cluster = 1, .epoch = 1};
    if (hands_kit_step(HANDS_BIND_AGREED, &event, sizeof event) != EVTEST_OK) return false;
    landing_answered answer = {.about = hands_kit_seq(), .answer_to = 5, .change = yes->change, .version = event.version, .result = yes->result,
                               .why = yes->result == LANDING_RESULT_REFUSED ? LANDING_REFUSED_OWN_CHANGE : 0};
    return yes->result == 0 || hands_kit_step(HANDS_BIND_ANSWERED, &answer, sizeof answer) == EVTEST_OK;
}

static void tree_name(char name[HANDS_NAME_BYTES + 4], uint32_t mark) {
    uint8_t tree[LANDING_DIGEST_BYTES];
    hands_kit_id(tree, mark);
    memcpy(name, "git:", 4);
    hands_kit_hex(name + 4, tree, HANDS_KIT_ID_BYTES);
}

static const char *const written_keys[2][2] = {
    {"aeba1b12ca20ef9c57693f2a6a33cf8d325b1cca65c5ea3747b4d40bc78f13e7",
     "ababb6dc6cee09442f173667365c6f80fb214aec6cbbb035d2cc861c2fb06874"},
    {"9327aa31418766f3715f8847a14add59530d3124d38c35b9b5f6fe0c11f974a1",
     "5f0413a0dacc2a0af7df35ebb847b52e5f8915a00fce03628727d817937d31de"},
};

static void take_key(uint32_t project, uint8_t fresh, uint8_t key[LANDING_DIGEST_BYTES]) {
    static const char digits[] = "0123456789abcdef";
    const char *hex = written_keys[project - 1][fresh];
    for (uint32_t index = 0; index < LANDING_DIGEST_BYTES; index++) {
        ptrdiff_t high = strchr(digits, hex[index * 2]) - digits;
        ptrdiff_t low = strchr(digits, hex[index * 2 + 1]) - digits;
        key[index] = testfit_signed_u8(high * 16 + low);
    }
}

typedef struct say_asked {
    landing_asked event;
    char text[LANDING_QUESTION_BYTES_MOST];
} say_asked;

static void fill_digests(landquestion *question) {
    question->targets.bytes[0] = 9;
    question->rules_ahead.bytes[0] = 1;
    question->image_ahead.bytes[0] = 2;
    question->program_ahead.bytes[0] = 3;
    question->judge.bytes[0] = 4;
}

static bool write_question(uint32_t build, say_asked *into_record) {
    static landquestion question;
    static char names[2][HANDS_NAME_BYTES + 4];
    core_buf_t into;
    tree_name(names[0], SAY_TREE + 1);
    tree_name(names[1], SAY_TREE);
    memset(&question, 0, sizeof question);
    question.use = LANDQUESTION_LATEST;
    question.tree = core_str_from_cstr(names[0]);
    question.tree_ahead = core_str_from_cstr(names[1]);
    question.target_count = build;
    question.required_checks_ahead = 1;
    fill_digests(&question);
    if (!core_buf_init(&into, into_record->text, sizeof into_record->text)) return false;
    if (landquestion_write(&into, &question) != LANDQUESTION_FINE) return false;
    into_record->event.question_bytes = testfit_u16(core_buf_len(&into));
    memcpy(into_record->event.question, question.digest.bytes, sizeof into_record->event.question);
    return true;
}

static void fill_asked(landing_asked *event, uint32_t project, uint32_t build) {
    memset(event, 0, sizeof *event);
    event->build = build;
    event->limit_ms = SAY_LIMIT_MS;
    event->project = project;
    event->form = LANDING_FORM_GREEN;
    event->landing = 2;
    event->use = LANDING_USE_LATEST;
    event->why = LANDING_ASKS_STACK;
    event->try = 1;
    event->id_bytes = HANDS_KIT_ID_BYTES;
    event->tree_kind = LANDING_TREE_GIT;
}

typedef struct say_ask {
    uint32_t project;
    uint32_t build;
    uint8_t key_mark;
    uint8_t fresh;
    uint8_t use;
} say_ask;

static bool ask(const say_ask *given) {
    static say_asked asked;
    uint32_t bytes = sizeof asked.event;
    fill_asked(&asked.event, given->project, given->build);
    if (!write_question(given->build, &asked)) return false;
    take_key(given->project, given->fresh, asked.event.key);
    asked.event.key[0] ^= given->key_mark;
    asked.event.fresh = given->fresh;
    asked.event.not_machines = given->fresh * 4u;
    if (given->use != 0) asked.event.use = given->use;
    hands_kit_id(asked.event.tree, SAY_TREE + 1);
    hands_kit_id(asked.event.ahead, SAY_TREE);
    return hands_kit_step(HANDS_BIND_ASKED, &asked, bytes + asked.event.question_bytes) == EVTEST_OK;
}

bool hands_kit_ask(uint32_t project, uint32_t build) {
    return ask(&(say_ask){.project = project, .build = build});
}

bool hands_kit_ask_fresh(uint32_t project, uint32_t build) {
    return ask(&(say_ask){.project = project, .build = build, .fresh = 1});
}

bool hands_kit_ask_check(uint32_t project, uint32_t build) {
    return ask(&(say_ask){.project = project, .build = build, .use = LANDING_USE_CHECK});
}

bool hands_kit_ask_list(uint32_t project, uint32_t build) {
    static landing_asked event;
    fill_asked(&event, project, build);
    event.form = LANDING_FORM_LIST;
    memset(event.key, 5, sizeof event.key);
    hands_kit_id(event.tree, SAY_TREE + 1);
    hands_kit_id(event.ahead, SAY_TREE);
    return hands_kit_step(HANDS_BIND_ASKED, &event, sizeof event) == EVTEST_OK;
}

bool hands_kit_ask_another_key(uint32_t project, uint32_t build) {
    return ask(&(say_ask){.project = project, .build = build, .key_mark = 1});
}

typedef struct say_wanted {
    landing_fit_wanted event;
    landing_fit_row rows[HANDS_STACK];
} say_wanted;

static void fill_wanted(landing_fit_wanted *event, const hands_kit_wish *wish) {
    *event = (landing_fit_wanted){.on_landing = 1, .changes = wish->count, .what = wish->what,
                                  .id_bytes = wish->id_bytes != 0 ? wish->id_bytes : HANDS_KIT_ID_BYTES};
    hands_kit_id(event->on_commit, SAY_COMMIT);
    if (wish->what == LANDING_FIT_UNDO) event->takes_back = 1;
    if (wish->what != LANDING_FIT_COMMITS) return;
    event->landing = 2;
    memset(event->question, 5, sizeof event->question);
}

uint64_t hands_kit_want(const hands_kit_wish *wish) {
    static say_wanted order;
    uint32_t bytes = sizeof order.event;
    fill_wanted(&order.event, wish);
    for (uint32_t index = 0; index < wish->count; index++) {
        const hands_change *row = hands_change_of(hands_kit_book(), wish->first + index);
        order.rows[index] = (landing_fit_row){.change = wish->first + index, .version = row == NULL ? 1 : row->version};
        hands_kit_id(order.rows[index].commit, order.rows[index].change * 100 + order.rows[index].version);
        bytes += sizeof order.rows[index];
    }
    return hands_kit_step(HANDS_BIND_FIT_WANTED, &order, bytes) == EVTEST_OK ? hands_kit_seq() : 0;
}

static void fill_opened(landing_opened *event, const hands_kit_open_row *open) {
    *event = (landing_opened){.landing = 2, .before = 1, .build = open->build, .attempt = SAY_ATTEMPT, .project = open->project,
                              .changes = open->count, .line = open->good != 0 ? LANDING_LINE_GOOD : LANDING_LINE_LATEST,
                              .id_bytes = open->id_bytes != 0 ? open->id_bytes : HANDS_KIT_ID_BYTES, .tree_kind = LANDING_TREE_GIT};
    if (open->from_nothing == 0) hands_kit_id(event->from_commit, SAY_COMMIT);
    hands_kit_id(event->to_commit, SAY_COMMIT + 1);
    hands_kit_id(event->from_tree, SAY_TREE);
    hands_kit_id(event->to_tree, SAY_TREE + 1);
    memset(event->question, 6, sizeof event->question);
    for (uint32_t index = 0; index < HANDS_QUESTIONS; index++) {
        const hands_question *row = &hands_kit_book()->questions[index];
        if (row->build == open->build) memcpy(event->question, row->question, sizeof event->question);
    }
    event->question[0] ^= open->another_question;
    if (!sha256_of(answer_text, sizeof answer_text - 1, event->answer)) abort();
}

uint64_t hands_kit_opens(const hands_kit_open_row *open) {
    static struct {
        landing_opened event;
        landing_opened_row rows[HANDS_STACK];
    } order;
    fill_opened(&order.event, open);
    for (uint32_t index = 0; index < open->count; index++) {
        const hands_change *row = hands_change_of(hands_kit_book(), open->first + index);
        order.rows[index] = (landing_opened_row){.change = open->first + index, .version = row == NULL ? 1 : row->version};
        hands_kit_id(order.rows[index].commit, order.rows[index].change * 100 + order.rows[index].version);
        order.rows[index].commit[0] ^= open->another_commit;
        order.rows[index].takes_back = open->takes_back;
    }
    uint32_t bytes = sizeof order.event;
    for (uint32_t index = 0; index < open->count; index++) bytes += sizeof order.rows[index];
    return hands_kit_step(HANDS_BIND_OPENED, &order, bytes) == EVTEST_OK ? hands_kit_seq() : 0;
}

core_str_t hands_kit_answer(void) {
    return core_str_from_cstr(answer_text);
}

void hands_kit_keep_answer(void) {
    uint8_t hash[LANDING_DIGEST_BYTES];
    if (sha256_of(answer_text, sizeof answer_text - 1, hash)) hands_kit_keep(hash, core_str_from_cstr(answer_text));
}

bool hands_kit_fit_runs(uint32_t change, uint64_t *order) {
    if (!hands_kit_offer(change, 1)) return false;
    *order = hands_kit_want(&(hands_kit_wish){.first = change, .count = 1, .what = LANDING_FIT_TREES});
    return hands_kit_store(*order, IO_STORED_OK) && hands_kit_order(*order)->state == HANDS_RUNS;
}

bool hands_kit_ready_to_move(void) {
    hands_kit_keep_answer();
    if (!hands_kit_offer(1, 1) || !hands_kit_offer(2, 1) || !hands_kit_ask(1, 7)) return false;
    for (uint32_t change = 1; change <= 2; change++) {
        hands_kit_yes_row yes = {.change = change, .run = HANDS_KIT_READER, .kind = LANDING_AGREES_READ, .result = LANDING_RESULT_TAKEN};
        if (!hands_kit_yes(&yes)) return false;
    }
    return true;
}

uint64_t hands_kit_two_open(void) {
    return hands_kit_opens(&(hands_kit_open_row){.first = 1, .count = 2, .build = 7, .project = 1});
}

bool hands_kit_move_runs(uint64_t *order) {
    if (!hands_kit_ready_to_move()) return false;
    *order = hands_kit_two_open();
    return hands_kit_store(*order, IO_STORED_OK) && hands_kit_order(*order)->state == HANDS_RUNS;
}

bool hands_kit_prints_as(uint64_t order, core_str_t text, uint32_t length) {
    const hands_order *row = hands_kit_order(order);
    if (row == NULL) return false;
    proc_output_stored event = {.run_id = row->run_id, .length = length, .stream = PROC_STREAM_STDOUT};
    if (!sha256_of(text.ptr, text.len, event.hash)) return false;
    hands_kit_keep(event.hash, text);
    return hands_kit_step(HANDS_BIND_OUTPUT_STORED, &event, sizeof event) == EVTEST_OK;
}

bool hands_kit_prints(uint64_t order, core_str_t text) {
    return hands_kit_prints_as(order, text, testfit_u32(text.len));
}

bool hands_kit_ends(uint64_t order, const hands_kit_end *end) {
    const hands_order *row = hands_kit_order(order);
    proc_exited event = {.run_id = row == NULL ? 1 : row->run_id, .request_seq = 1, .wall_time_us = 42000, .stdout_chunks = end->chunks,
                         .exit_code = end->code, .term_kind = end->term, .output_truncated = end->cut};
    return hands_kit_step(HANDS_BIND_EXITED, &event, sizeof event) == EVTEST_OK;
}

bool hands_kit_answers(uint64_t order, core_str_t text) {
    return hands_kit_prints(order, text) && hands_kit_ends(order, &(hands_kit_end){.chunks = 1, .term = PROC_TERM_EXITED});
}

static core_str_t written(landorder_form form) {
    core_buf_t into;
    record.form = form;
    if (!core_buf_init(&into, output, sizeof output) || landorder_write(&into, &record) != LANDORDER_FINE) return (core_str_t){0};
    return core_buf_str(&into);
}

static core_str_t digest_of(uint64_t order) {
    static char name[HANDS_NAME_BYTES];
    const hands_order *row = hands_kit_order(order);
    if (row != NULL) hands_kit_hex(name, row->digest, LANDING_DIGEST_BYTES);
    return core_str_from_cstr(name);
}

core_str_t hands_kit_fitted(uint64_t order, landorder_fitted *said) {
    if (said->order.len == 0) said->order = digest_of(order);
    record.content.fitted = *said;
    return written(LANDORDER_FORM_FITTED);
}

core_str_t hands_kit_moved(uint64_t order, landorder_moved *said) {
    if (said->order.len == 0) said->order = digest_of(order);
    record.content.moved = *said;
    return written(LANDORDER_FORM_MOVED);
}

core_str_t hands_kit_fits(uint64_t order) {
    static landorder_fitted said;
    said = (landorder_fitted){.result = LANDORDER_FITTED_FITS, .steps = 1};
    said.step[0] = (landorder_step){.tree = core_str_from_cstr("1111111111111111111111111111111111111111"),
                                    .made = core_str_from_cstr("0000000000000000000000000000000000000000"),
                                    .built_on = LANDORDER_BUILT_ON_NOT_KNOWN, .layout = LANDORDER_LAYOUT_YES,
                                    .protected = LANDORDER_PROTECTED_OWNER, .folders = 2};
    said.step[0].folder[0].folder = core_str_from_cstr(".");
    said.step[0].folder[1].folder = core_str_from_cstr("lib/rain");
    return hands_kit_fitted(order, &said);
}

core_str_t hands_kit_lands(uint64_t order) {
    char name[HANDS_NAME_BYTES];
    uint8_t commit[LANDING_DIGEST_BYTES];
    hands_kit_id(commit, SAY_COMMIT + 1);
    hands_kit_hex(name, commit, HANDS_KIT_ID_BYTES);
    return hands_kit_moved(order, &(landorder_moved){.result = LANDORDER_MOVED_MOVED, .commit = core_str_from_cstr(name), .landing = 2});
}

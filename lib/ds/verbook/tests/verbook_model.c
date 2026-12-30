#include "lib/ds/verbook/tests/verbook_model.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/verbook/verbook.h"

enum { VERSIONS = VERBOOK_MODEL_VERSIONS, LINE = VERBOOK_LAST + 1, NONE = VERSIONS, KINDS = 16, NOW = 1797336000 };
enum { SENDER = 3, STRANGER = 4, PERSON = 9, FREEZERS = 3 };

typedef struct model {
    uint32_t line[LINE + 1];
    uint32_t depth;
    bool ran[VERSIONS];
    bool barred[VERSIONS];
    bool held[VERSIONS];
    bool left_once[VERSIONS];
    bool here[VERSIONS];
    uint32_t waits;
    bool waits_in_spite;
    bool waits_held;
    uint64_t last;
    uint64_t hold_s;
    uint64_t now_s;
    bool hold;
    bool frozen[FREEZERS];
} model;

static const uint64_t g_senders[] = {SENDER};
static const verbook_weekly g_always = {127, 0, 1440};
static const verbook_setup g_open = {.senders = g_senders, .sender_count = 1};
static const verbook_setup g_quiet = {.senders = g_senders, .sender_count = 1, .weekly = &g_always, .weekly_count = 1};

verbook_model_sums verbook_model_total;

static verbook g_book;
static verbook g_before;
static verbook g_copy;
static verbook_rc g_answer;
static model g_model;
static char g_text[VERBOOK_TEXT_MOST];

static verbook_digest digest_of(uint32_t version) {
    verbook_digest digest = {{0}};
    digest.bytes[version % VERBOOK_DIGEST] = 1;
    return digest;
}

void verbook_model_begin(void) {
    memset(&g_book, 0, sizeof g_book);
    memset(&g_model, 0, sizeof g_model);
    g_model.waits = NONE;
    g_model.now_s = NOW;
}

verbook *verbook_model_book(void) {
    return &g_book;
}

static uint32_t current(void) {
    return g_model.depth == 0 ? NONE : g_model.line[g_model.depth - 1u];
}

static void leave_line(uint32_t version) {
    uint32_t kept = 0;
    for (uint32_t index = 0; index < g_model.depth; index++) {
        if (g_model.line[index] == version) continue;
        g_model.line[kept] = g_model.line[index];
        kept++;
    }
    g_model.depth = kept;
}

static void join_line(uint32_t version) {
    leave_line(version);
    g_model.line[g_model.depth] = version;
    g_model.depth++;
    if (g_model.depth > LINE) leave_line(g_model.line[0]);
    g_model.ran[version] = true;
    g_model.held[version] = false;
}

static uint64_t clock_of(const uint8_t *record) {
    return record[3] / 16 == 1 ? 0 : g_model.now_s;
}

static void plain_back(uint32_t depth, uint64_t now_s) {
    while (g_model.depth > depth) {
        uint32_t version = current();
        g_model.depth--;
        g_model.held[version] = true;
        g_model.left_once[version] = true;
    }
    g_model.hold = true;
    if (now_s == 0) g_model.hold_s = UINT64_MAX;
    if (now_s > g_model.hold_s) g_model.hold_s = now_s;
    g_model.waits_held = true;
    if (g_model.waits == current()) g_model.waits = NONE;
}

static bool freeze_claims(verbook_rc answer, bool quiet, bool in_spite) {
    if (answer == VERBOOK_FROZEN_BY_PERSON) return g_model.frozen[0];
    if (answer == VERBOOK_FROZEN_BY_FACTORY) return g_model.frozen[1];
    if (answer == VERBOOK_FROZEN_BY_UNSTEADY_TEST) return g_model.frozen[2];
    return answer == VERBOOK_QUIET_TIME && quiet && !in_spite;
}

static bool is_frozen(bool quiet, bool in_spite) {
    return g_model.frozen[0] || g_model.frozen[1] || g_model.frozen[2] || (quiet && !in_spite);
}

static bool order_claims(verbook_rc answer, const verbook_order *order, uint32_t version, bool quiet) {
    if (answer == VERBOOK_UNKNOWN_SENDER) return order->sender != SENDER;
    if (answer == VERBOOK_OLD_NUMBER) return order->number <= g_model.last;
    if (answer == VERBOOK_NOT_HERE) return order->file == VERBOOK_FILE_MISSING;
    if (answer == VERBOOK_NOT_WHOLE) return order->file == VERBOOK_FILE_DAMAGED;
    if (answer == VERBOOK_IS_BARRED) return g_model.barred[version];
    if (answer == VERBOOK_RUNS_ALREADY) return current() == version;
    if (answer == VERBOOK_HELD) return g_model.hold && (order->ordered_s <= g_model.hold_s || g_model.left_once[version]);
    return freeze_claims(answer, quiet, order->in_spite_of_person != 0);
}

static bool may_be_taken(const verbook_order *order, uint32_t version, bool quiet) {
    if (order->sender != SENDER || order->number <= g_model.last || order->file != VERBOOK_FILE_WHOLE) return false;
    if (g_model.barred[version] || current() == version) return false;
    if (g_model.hold && (order->ordered_s <= g_model.hold_s || g_model.held[version])) return false;
    return !is_frozen(quiet, order->in_spite_of_person != 0);
}

static verbook_file file_of(uint32_t version, uint8_t byte) {
    if (byte % 16 >= 2) g_model.here[version] = true;
    if (g_model.here[version]) return VERBOOK_FILE_WHOLE;
    return byte % 16 == 0 ? VERBOOK_FILE_MISSING : VERBOOK_FILE_DAMAGED;
}

static verbook_order read_order(const uint8_t *record, uint32_t version) {
    verbook_order order = {.digest = digest_of(version), .sender = record[2] % 16 == 0 ? STRANGER : SENDER};
    order.number = g_model.last + record[2] / 16 % 8;
    order.ordered_s = record[3] / 16 == 0 ? g_model.hold_s : g_model.now_s - 1u;
    order.file = file_of(version, record[3]);
    if (record[4] % 4 == 0) {
        order.in_spite_of_person = PERSON;
        order.in_spite_of_reason = core_str_from_cstr("asked for");
    }
    return order;
}

static bool step_order(const uint8_t *record, uint32_t version, bool quiet) {
    verbook_order order = read_order(record, version);
    g_answer = verbook_take_order(&g_book, quiet ? &g_quiet : &g_open, &order, g_model.now_s);
    verbook_model_total.orders++;
    if (g_answer != VERBOOK_DONE) return order_claims(g_answer, &order, version, quiet);
    if (!may_be_taken(&order, version, quiet)) return false;
    verbook_model_total.taken++;
    g_model.last = order.number;
    g_model.waits = version;
    g_model.waits_in_spite = order.in_spite_of_person != 0;
    g_model.waits_held = false;
    return true;
}

static bool step_start(bool quiet) {
    verbook_rc answer = verbook_make_current(&g_book, quiet ? &g_quiet : &g_open, g_model.now_s);
    g_answer = answer;
    if (answer == VERBOOK_NOTHING_WAITS) return g_model.waits == NONE;
    if (answer == VERBOOK_HELD) return g_model.hold && g_model.waits_held;
    if (answer != VERBOOK_DONE) return freeze_claims(answer, quiet, g_model.waits_in_spite);
    if (g_model.waits == NONE || (g_model.hold && g_model.waits_held) || is_frozen(quiet, g_model.waits_in_spite)) return false;
    verbook_model_total.started++;
    join_line(g_model.waits);
    g_model.waits = NONE;
    return true;
}

static bool step_back(uint64_t now_s) {
    verbook_rc answer = verbook_go_back(&g_book, NULL, now_s);
    g_answer = answer;
    if (g_model.depth < 2) return answer == VERBOOK_NOTHING_BEFORE;
    verbook_model_total.gone_back++;
    plain_back(g_model.depth - 1u, now_s);
    return answer == VERBOOK_DONE;
}

static bool step_back_to(uint32_t version, uint64_t now_s) {
    verbook_digest digest = digest_of(version);
    verbook_rc answer = verbook_go_back(&g_book, &digest, now_s);
    uint32_t place = 0;
    g_answer = answer;
    while (place < g_model.depth && g_model.line[place] != version) place++;
    if (g_model.barred[version]) return answer == VERBOOK_IS_BARRED;
    if (place == g_model.depth) return answer == VERBOOK_NOT_KEPT || (answer == VERBOOK_WAS_TAKEN_BACK && g_model.left_once[version]);
    if (version == current()) return answer == VERBOOK_RUNS_ALREADY;
    verbook_model_total.gone_back++;
    plain_back(place + 1u, now_s);
    return answer == VERBOOK_DONE;
}

static bool step_bar(uint32_t version, uint64_t now_s) {
    verbook_digest digest = digest_of(version);
    verbook_rc answer = verbook_bar(&g_book, &digest, now_s);
    g_answer = answer;
    if (g_model.barred[version]) return answer == VERBOOK_IS_SO_ALREADY;
    if (version == current() && g_model.depth < 2) return answer == VERBOOK_NOTHING_BEFORE;
    if (version == current()) plain_back(g_model.depth - 1u, now_s);
    verbook_model_total.barred++;
    leave_line(version);
    g_model.barred[version] = true;
    if (g_model.waits == version) g_model.waits = NONE;
    return answer == VERBOOK_DONE;
}

static bool step_freeze(uint32_t index, bool frozen) {
    static const verbook_freezer freezers[FREEZERS] = {VERBOOK_BY_PERSON, VERBOOK_BY_FACTORY, VERBOOK_BY_UNSTEADY_TEST};
    verbook_rc wanted = g_model.frozen[index] == frozen ? VERBOOK_IS_SO_ALREADY : VERBOOK_DONE;
    g_model.frozen[index] = frozen;
    g_answer = frozen ? verbook_freeze(&g_book, freezers[index], PERSON) : verbook_thaw(&g_book, freezers[index], PERSON);
    return g_answer == wanted;
}

static bool step_lift(void) {
    verbook_rc wanted = g_model.hold ? VERBOOK_DONE : VERBOOK_IS_SO_ALREADY;
    g_model.hold = false;
    g_model.hold_s = 0;
    g_model.waits_held = false;
    memset(g_model.held, 0, sizeof g_model.held);
    g_answer = verbook_lift_hold(&g_book, PERSON);
    return g_answer == wanted;
}

static bool apply(const uint8_t *record) {
    uint32_t kind = record[0] % KINDS;
    uint32_t version = record[1] % VERSIONS;
    bool quiet = record[4] / 4 % 8 == 0;
    if (kind < 8) return step_order(record, version, quiet);
    if (kind < 11) return step_start(quiet);
    if (kind == 11) return step_back(clock_of(record));
    if (kind == 12) return step_back_to(version, clock_of(record));
    if (kind == 13) return record[2] % 8 != 0 || step_bar(version, clock_of(record));
    if (kind == 14) return step_freeze(record[1] % FREEZERS, record[2] % 4 == 0);
    return step_lift();
}

static void delete_files(void) {
    for (uint32_t version = 0; version < VERSIONS; version++) {
        verbook_digest digest = digest_of(version);
        if (verbook_may_delete(&g_book, &digest)) g_model.here[version] = false;
    }
}

static bool runs(const verbook *book, uint32_t version) {
    verbook_digest digest = digest_of(version % VERSIONS);
    const verbook_row *row = verbook_first(book, VERBOOK_CURRENT);
    if (row == NULL || version == NONE) return row == NULL && version == NONE;
    return memcmp(&row->digest, &digest, sizeof digest) == 0;
}

static bool line_is_here(void) {
    for (uint32_t index = 0; index < g_model.depth; index++) {
        if (!g_model.here[g_model.line[index]]) return false;
    }
    return g_model.waits == NONE || g_model.here[g_model.waits];
}

bool verbook_model_step(const uint8_t record[VERBOOK_MODEL_RECORD]) {
    g_model.now_s += 2;
    memcpy(&g_before, &g_book, sizeof g_before);
    g_answer = VERBOOK_DONE;
    if (!apply(record)) return false;
    if (g_answer != VERBOOK_DONE && memcmp(&g_before, &g_book, sizeof g_book) != 0) return false;
    delete_files();
    return runs(&g_book, current()) && line_is_here();
}

bool verbook_model_can_go_back(void) {
    uint32_t able = 0;
    uint32_t here = 0;
    for (uint32_t version = 0; version < VERSIONS; version++) {
        bool ran = g_model.ran[version] && !g_model.barred[version];
        able += ran;
        here += ran && g_model.here[version];
    }
    if (able < 2) return true;
    verbook_model_total.with_two++;
    if (here < 2) return false;
    if (g_model.depth < 2) return true;
    memcpy(&g_copy, &g_book, sizeof g_copy);
    if (verbook_go_back(&g_copy, NULL, g_model.now_s) != VERBOOK_DONE) return false;
    return runs(&g_copy, g_model.line[g_model.depth - 2u]);
}

bool verbook_model_same_text(const verbook *book, core_str_t text) {
    core_buf_t into;
    if (!core_buf_init(&into, g_text, sizeof g_text) || !verbook_write(book, &into)) return false;
    return core_str_eq(core_buf_str(&into), text);
}

bool verbook_model_text_holds(void) {
    core_buf_t into;
    if (!core_buf_init(&into, g_text, sizeof g_text) || !verbook_write(&g_book, &into)) return false;
    if (!verbook_read(core_buf_str(&into), &g_copy)) return false;
    return memcmp(&g_copy, &g_book, sizeof g_copy) == 0;
}

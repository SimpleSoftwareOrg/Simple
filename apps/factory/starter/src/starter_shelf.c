#include "apps/factory/starter/src/starter_shelf.h"

#include <stddef.h>
#include <string.h>

enum { SECOND_MS = 1000 };

_Static_assert(VERBOOK_TEXT_MOST <= VERSTORE_TABLE_BYTES, "a full book fits the store");
_Static_assert(VERBOOK_ROWS <= VERSTORE_VERSIONS, "every row of a book can be named to the store");
_Static_assert(VERBOOK_DIGEST == SHA256_BYTES, "book and store name a file alike");

static const uint64_t senders[] = {STARTER_PERSON};
static const verbook_setup setup = {.senders = senders, .sender_count = 1};
static const char damaged[] = "the store is damaged, nothing is changed";

static const char *const book_said[] = {
    [VERBOOK_DONE] = NULL,
    [VERBOOK_UNKNOWN_SENDER] = "the sender is not known",
    [VERBOOK_OLD_NUMBER] = "the number of the order is not above the last one",
    [VERBOOK_INCOMPLETE] = "the order is not complete",
    [VERBOOK_NOT_HERE] = "the file is not here",
    [VERBOOK_NOT_WHOLE] = "the file is damaged",
    [VERBOOK_IS_BARRED] = "the version is barred",
    [VERBOOK_RUNS_ALREADY] = "it is the current version already",
    [VERBOOK_HELD] = "the version is held after a going back",
    [VERBOOK_NO_SUCH_TIME] = "the clock of this machine is wrong",
    [VERBOOK_FROZEN_BY_PERSON] = "frozen by a person",
    [VERBOOK_FROZEN_BY_FACTORY] = "frozen by the factory",
    [VERBOOK_FROZEN_BY_UNSTEADY_TEST] = "frozen by an unsteady test",
    [VERBOOK_QUIET_TIME] = "it is a quiet time",
    [VERBOOK_FULL] = "the table is full",
    [VERBOOK_NOTHING_WAITS] = "nothing waits",
    [VERBOOK_NOTHING_BEFORE] = "there is no version before",
    [VERBOOK_NOT_KEPT] = "the version is not kept",
    [VERBOOK_WAS_TAKEN_BACK] = "the version was taken back",
    [VERBOOK_NO_PERSON] = "it needs a person",
    [VERBOOK_NO_SUCH_FREEZER] = "nobody froze it",
    [VERBOOK_IS_SO_ALREADY] = "it is so already",
};

_Static_assert(sizeof book_said / sizeof book_said[0] == VERBOOK_IS_SO_ALREADY + 1, "words for each answer of the book");

void starter_shelf_open(starter_shelf *shelf, ports_kfs_t files) {
    const verstore_rc said = verstore_open(&shelf->store, files);
    shelf->whole = said == VERSTORE_OK;
    memset(&shelf->book, 0, sizeof shelf->book);
    if (shelf->whole && verstore_text(&shelf->store).len > 0) {
        shelf->whole = verbook_read(verstore_text(&shelf->store), &shelf->book);
    }
}

bool starter_shelf_current(const starter_shelf *shelf, verbook_digest *digest) {
    const verbook_row *row = shelf->whole ? verbook_first(&shelf->book, VERBOOK_CURRENT) : NULL;
    if (row != NULL) *digest = row->digest;
    return row != NULL;
}

static bool named_already(const starter_shelf *shelf, size_t count, const verbook_digest *digest) {
    for (size_t index = 0; index < count; index++) {
        if (memcmp(shelf->versions[index].digest, digest->bytes, VERBOOK_DIGEST) == 0) return true;
    }
    return false;
}

static size_t name_versions(starter_shelf *shelf) {
    size_t count = 0;
    for (uint32_t place = 0; place < shelf->next.count; place++) {
        const verbook_row *row = &shelf->next.rows[place];
        verstore_version version = {.role = row->state == VERBOOK_CURRENT ? VERSTORE_CURRENT : VERSTORE_KEPT};
        if (row->state == VERBOOK_REMEMBERED || row->state == VERBOOK_BARRED) continue;
        if (named_already(shelf, count, &row->digest)) continue;
        memcpy(version.digest, row->digest.bytes, sizeof version.digest);
        shelf->versions[count] = version;
        count++;
    }
    return count;
}

static const char *store_words(verstore_rc said) {
    if (said == VERSTORE_OK) return NULL;
    if (said == VERSTORE_DAMAGED_TABLE || said == VERSTORE_DAMAGED_JOURNAL || said == VERSTORE_CLOSED) return damaged;
    if (said == VERSTORE_NO_ROOM) return "the disk is full";
    return said == VERSTORE_NOT_WHOLE ? book_said[VERBOOK_NOT_WHOLE] : "the store cannot be written";
}

static verstore_note note_of(const starter_act *act, verstore_act what, const uint8_t *digest) {
    return (verstore_note){
        .time_ms = act->time_ms, .who = act->who, .digest = digest, .reason = core_str_from_cstr(act->reason), .act = what};
}

static bool keep(starter_shelf *shelf, const verstore_note *note) {
    verstore_table table = {.versions = shelf->versions, .count = name_versions(shelf)};
    verstore_rc said = VERSTORE_TOO_LARGE;
    core_buf_t into;
    (void)core_buf_init(&into, shelf->text, sizeof shelf->text);
    if (verbook_write(&shelf->next, &into)) {
        table.text = core_buf_str(&into);
        said = verstore_change(&shelf->store, note, &table);
    }
    if (said == VERSTORE_OK) shelf->book = shelf->next;
    shelf->said = store_words(said);
    shelf->no_way = said == VERSTORE_NOT_WHOLE;
    return said == VERSTORE_OK;
}

static bool closed(starter_shelf *shelf) {
    shelf->said = shelf->whole ? NULL : damaged;
    shelf->no_way = false;
    return !shelf->whole;
}

static bool refuse(starter_shelf *shelf, const starter_act *act, verstore_note note, verbook_rc said) {
    shelf->said = book_said[said];
    shelf->no_way = said == VERBOOK_NOTHING_BEFORE;
    note.reason = core_str_from_cstr(shelf->said);
    if (act->who != 0 && verstore_refuse(&shelf->store, &note) == VERSTORE_DAMAGED_JOURNAL) shelf->said = damaged;
    return false;
}

static bool next_starts(starter_shelf *shelf) {
    const verbook_row *row = verbook_first(&shelf->next, VERBOOK_CURRENT);
    return row != NULL && verstore_look(&shelf->store, row->digest.bytes) == VERSTORE_WHOLE;
}

bool starter_shelf_back(starter_shelf *shelf, const starter_act *act, uint64_t *tried) {
    verbook_digest left = {0};
    verstore_note note;
    verbook_rc said;
    if (closed(shelf)) return false;
    (void)starter_shelf_current(shelf, &left);
    note = note_of(act, VERSTORE_BACK, left.bytes);
    shelf->next = shelf->book;
    do {
        said = verbook_go_back(&shelf->next, NULL, act->time_ms / SECOND_MS);
        (*tried)++;
    } while (said == VERBOOK_DONE && !next_starts(shelf) && *tried < STARTER_BACKS_MOST);
    return said == VERBOOK_DONE ? keep(shelf, &note) : refuse(shelf, act, note, said);
}

static verbook_file file_here(starter_shelf *shelf, const verbook_digest *digest) {
    const verstore_state state = verstore_look(&shelf->store, digest->bytes);
    if (state == VERSTORE_WHOLE) return VERBOOK_FILE_WHOLE;
    return state == VERSTORE_DAMAGED ? VERBOOK_FILE_DAMAGED : VERBOOK_FILE_MISSING;
}

bool starter_shelf_take(starter_shelf *shelf, const starter_act *act, const verbook_digest *digest) {
    const uint64_t now_s = act->time_ms / SECOND_MS;
    const verstore_note note = note_of(act, VERSTORE_CHANGE, digest->bytes);
    verbook_order order = {.digest = *digest, .sender = STARTER_PERSON, .ordered_s = now_s};
    verbook_rc said;
    if (closed(shelf)) return false;
    order.number = shelf->book.last + 1u;
    order.file = file_here(shelf, digest);
    shelf->next = shelf->book;
    said = verbook_take_order(&shelf->next, &setup, &order, now_s);
    if (said == VERBOOK_DONE) said = verbook_make_current(&shelf->next, &setup, now_s);
    return said == VERBOOK_DONE ? keep(shelf, &note) : refuse(shelf, act, note, said);
}

bool starter_shelf_rule(starter_shelf *shelf, const starter_act *act, starter_call call) {
    const verstore_note note = note_of(act, VERSTORE_FREEZE, NULL);
    verbook_rc said;
    if (closed(shelf)) return false;
    shelf->next = shelf->book;
    if (call == STARTER_FREEZE) said = verbook_freeze(&shelf->next, VERBOOK_BY_PERSON, act->who);
    else if (call == STARTER_THAW) said = verbook_thaw(&shelf->next, VERBOOK_BY_PERSON, act->who);
    else said = verbook_lift_hold(&shelf->next, act->who);
    return said == VERBOOK_DONE ? keep(shelf, &note) : refuse(shelf, act, note, said);
}

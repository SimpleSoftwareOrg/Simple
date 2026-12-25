#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/notice/catalog/notice_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/notices/foryou/catalog/foryou_catalog.h"

typedef struct listed_entry {
    uint16_t kind;
    uint16_t number;
    const ev_entry *entry;
    const ev_catalog *library;
} listed_entry;

static const listed_entry listed[] = {
    {FORYOU_NOTICE_RAISE, 4096, &notice_raise_entry, &notice_library},
    {FORYOU_NOTICE_OVER, 4097, &notice_over_entry, &notice_library},
    {FORYOU_NOTICE_ANSWER, 4098, &notice_answer_entry, &notice_library},
    {FORYOU_NOTICE_LATER, 4099, &notice_later_entry, &notice_library},
    {FORYOU_NOTICE_HABITS, 4100, &notice_habits_entry, &notice_library},
    {FORYOU_NOTICE_REPAIRED, 4101, &notice_repaired_entry, &notice_library},
    {FORYOU_NOTICE_KEPT, 4102, &notice_kept_entry, &notice_library},
    {FORYOU_NOTICE_CLOSED, 4103, &notice_closed_entry, &notice_library},
    {FORYOU_NOTICE_REFUSED, 4104, &notice_refused_entry, &notice_library},
    {FORYOU_NOTICE_ANSWERED, 4105, &notice_answered_entry, &notice_library},
    {FORYOU_NOTICE_LOOK, 4106, &notice_look_entry, &notice_library},
    {FORYOU_NOTICE_HANDED, 4107, &notice_handed_entry, &notice_library},
    {FORYOU_NOTICE_MISTAKEN, 4108, &notice_mistaken_entry, &notice_library},
    {FORYOU_NOTICE_SEND_WANTED, 4109, &notice_send_wanted_entry, &notice_library},
    {FORYOU_NOTICE_SENT, 4110, &notice_sent_entry, &notice_library},
    {FORYOU_NOTICE_FIGURES, 4111, &notice_figures_entry, &notice_library},
    {FORYOU_NOTICE_REPORT_MADE, 4112, &notice_report_made_entry, &notice_library},
    {FORYOU_NOTICE_DAY_SPENT, 4113, &notice_day_spent_entry, &notice_library},
    {FORYOU_NOTICE_KIND_HELD, 4114, &notice_kind_held_entry, &notice_library},
    {FORYOU_CLOCK_TICK, 4115, &clock_tick_entry, &clock_library},
    {FORYOU_CLOCK_WAKE, 4116, &clock_wake_entry, &clock_library},
    {FORYOU_CALL_ASKED, 4117, &call_asked_entry, &call_library},
    {FORYOU_CALL_REPLY, 4118, &call_reply_entry, &call_library},
    {FORYOU_DECLARE_ROW, 4119, &declare_row_entry, &declare_library},
    {FORYOU_OUTCALL_WANT, 4120, &outcall_want_entry, &outcall_library},
    {FORYOU_OUTCALL_GO, 4121, &outcall_go_entry, &outcall_library},
    {FORYOU_OUTCALL_RESULT, 4122, &outcall_result_entry, &outcall_library},
    {FORYOU_OUTCALL_DONE, 4123, &outcall_done_entry, &outcall_library},
    {FORYOU_OUTCALL_REQUEST, 4124, &outcall_request_entry, &outcall_library},
    {FORYOU_OUTCALL_ANSWERED, 4125, &outcall_answered_entry, &outcall_library},
    {FORYOU_IO_BLOB_STORED, 4126, &io_blob_stored_entry, &io_library},
};

enum { LISTED = sizeof listed / sizeof listed[0] };

static bool library_has(const ev_catalog *library, const ev_entry *entry) {
    for (uint16_t index = 0; index < library->entry_count; index++) {
        if (library->entries[index] == entry) return true;
    }
    return false;
}

static bool names_library(const ev_catalog *library) {
    for (uint16_t index = 0; index < foryou_catalog.library_count; index++) {
        if (foryou_catalog.libraries[index] == library) return true;
    }
    return false;
}

static void t_every_listed_entry_is_the_one_of_its_library(ctest_t *test) {
    CHECK_EQ_U64(test, foryou_catalog.entry_count, LISTED);
    for (size_t index = 0; index < LISTED; index++) {
        const ev_entry *entry = evcat_entry(&foryou_catalog, listed[index].kind);
        CHECK(test, entry == listed[index].entry);
        CHECK(test, library_has(listed[index].library, entry));
        CHECK(test, names_library(listed[index].library));
    }
}

static void t_the_numbers_are_fixed(ctest_t *test) {
    CHECK_EQ_STR(test, foryou_catalog.name, "notices.foryou");
    CHECK_EQ_U64(test, foryou_catalog.scope, 1);
    CHECK_EQ_U64(test, foryou_catalog.library_count, 6);
    for (size_t index = 0; index < LISTED; index++) {
        CHECK_EQ_U64(test, listed[index].kind, listed[index].number);
        CHECK_EQ_U64(test, listed[index].number, EV_SCOPE_KINDS + index);
    }
    CHECK(test, evcat_entry(&foryou_catalog, EV_SCOPE_KINDS + LISTED) == NULL);
}

static void t_every_event_of_the_notices_is_listed(ctest_t *test) {
    for (uint16_t index = 0; index < notice_library.entry_count; index++) {
        CHECK(test, foryou_catalog.entries[index] == notice_library.entries[index]);
    }
}

CTEST_SUITE("foryou_entries",
            {"every_listed_entry_is_the_one_of_its_library", t_every_listed_entry_is_the_one_of_its_library},
            {"the_numbers_are_fixed", t_the_numbers_are_fixed},
            {"every_event_of_the_notices_is_listed", t_every_event_of_the_notices_is_listed})

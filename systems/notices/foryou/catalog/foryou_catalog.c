#include "systems/notices/foryou/catalog/foryou_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/notice/catalog/notice_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"

static const ev_entry *const foryou_entries[] = {
    &notice_raise_entry,
    &notice_over_entry,
    &notice_answer_entry,
    &notice_later_entry,
    &notice_habits_entry,
    &notice_repaired_entry,
    &notice_kept_entry,
    &notice_closed_entry,
    &notice_refused_entry,
    &notice_answered_entry,
    &notice_look_entry,
    &notice_handed_entry,
    &notice_mistaken_entry,
    &notice_send_wanted_entry,
    &notice_sent_entry,
    &notice_figures_entry,
    &notice_report_made_entry,
    &notice_day_spent_entry,
    &notice_kind_held_entry,
    &clock_tick_entry,
    &clock_wake_entry,
    &call_asked_entry,
    &call_reply_entry,
    &declare_row_entry,
    &outcall_want_entry,
    &outcall_go_entry,
    &outcall_result_entry,
    &outcall_done_entry,
    &outcall_request_entry,
    &outcall_answered_entry,
    &io_blob_stored_entry,
};

static const ev_catalog *const foryou_libraries[] = {
    &notice_library,
    &clock_library,
    &call_library,
    &declare_library,
    &outcall_library,
    &io_library,
};

const ev_catalog foryou_catalog = {
    .name = "notices.foryou",
    .scope = FORYOU_SCOPE,
    .entries = foryou_entries,
    .entry_count = sizeof foryou_entries / sizeof foryou_entries[0],
    .libraries = foryou_libraries,
    .library_count = sizeof foryou_libraries / sizeof foryou_libraries[0],
};

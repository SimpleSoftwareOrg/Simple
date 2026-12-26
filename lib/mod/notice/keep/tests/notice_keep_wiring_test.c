#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/notice/keep/notice_keep.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"

enum { RAISE = 4096, OVER, KEPT, CLOSED, REFUSED, ANSWERED, HANDED, LATER, LOOK, OTHER_LOOK = 8192 };
enum { KINDS = 64, REFS = 64, INSTANCES = 4, STEP_BYTES = 65536, INBOX_BYTES = 65536, INBOX_INPUTS = 64 };

static keep_state list_state;

static void read_book(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)ev_view_state(view, 0, sizeof(notice_book));
    (void)head;
    (void)payload;
    (void)out;
}

static const ev_entry *const reader_slots[] = {&notice_look_entry};
static const ev_handler reader_handlers[] = {
    {.kind = EV_SCOPE_SLOT * EV_SCOPE_KINDS, .least = sizeof(notice_look), .entry = &notice_look_entry, .handle = read_book}};
static const ev_read reader_reads[] = {{.selector = "notice.book", .bytes = sizeof(notice_book)}};
static const ev_module reader = {.name = "notice.reader", .handlers = reader_handlers, .handler_count = 1, .reads = reader_reads,
                                 .read_count = 1, .slots = reader_slots, .slot_count = 1};

static const ev_catalog *const libraries[] = {&notice_library};
static const ev_entry *const list_entries[] = {&notice_raise_entry,    &notice_over_entry,   &notice_kept_entry,
                                               &notice_closed_entry,   &notice_refused_entry, &notice_answered_entry,
                                               &notice_handed_entry,   &notice_later_entry,  &notice_look_entry};
static const ev_catalog list_catalog = {.name = "demo.list", .scope = 1, .entries = list_entries, .entry_count = 9,
                                        .libraries = libraries, .library_count = 1};
static const ev_entry *const other_entries[] = {&notice_look_entry};
static const ev_catalog other_catalog = {.name = "demo.other", .scope = 2, .entries = other_entries, .entry_count = 1,
                                         .libraries = libraries, .library_count = 1};

static const ev_instance together[] = {
    {.module = &keep_module, .state = &list_state, .state_bytes = sizeof list_state}, {.module = &reader}};

static const ev_kind_ref inputs[] = {{RAISE, &notice_raise_entry},       {OVER, &notice_over_entry},   {ANSWERED, &notice_answered_entry},
                                     {HANDED, &notice_handed_entry},     {LATER, &notice_later_entry}, {LOOK, &notice_look_entry},
                                     {OTHER_LOOK, &notice_look_entry}};
static const ev_kind_ref outlets[] = {{KEPT, &notice_kept_entry}, {CLOSED, &notice_closed_entry}, {REFUSED, &notice_refused_entry}};

static const ev_subsystem one[] = {{.name = "list", .catalog = &list_catalog, .instances = together, .instance_count = 2}};
static const ev_subsystem two[] = {{.name = "list", .catalog = &list_catalog, .instances = together, .instance_count = 1},
                                   {.name = "other", .catalog = &other_catalog, .instances = &together[1], .instance_count = 1}};

static evplan_rc plan_strictly(const ev_subsystem *subsystems, uint16_t count, evwire_report *report) {
    static evplan plan;
    static evplan_kind kinds[KINDS];
    static evplan_ref refs[REFS];
    static evplan_instance instances[INSTANCES];
    static ev_system system;
    static const ev_system *const systems[] = {&system};
    static const ev_application application = {.name = "demo", .systems = systems, .system_count = 1};
    evplan_args args = {.application = &application, .mode = EVWIRE_STRICT,
                        .tables = {.kinds = kinds, .kind_cap = KINDS, .refs = refs, .ref_cap = REFS,
                                   .instances = instances, .instance_cap = INSTANCES}};
    system = (ev_system){.name = "demo", .subsystems = subsystems, .subsystem_count = count, .inputs = inputs,
                         .input_count = count == 1 ? 6 : 7, .outlets = outlets, .outlet_count = 3, .step_bytes = STEP_BYTES,
                         .inbox_bytes = INBOX_BYTES, .inbox_inputs = INBOX_INPUTS};
    return evplan_build(&plan, &args, report);
}

static void t_the_modules_fit_in_one_subsystem(ctest_t *test) {
    evwire_report report;
    CHECK_EQ_I64(test, plan_strictly(one, 1, &report), EVPLAN_OK);
    CHECK_EQ_STR(test, evwire_finding_name(report.finding), "ok");
}

static void t_a_reader_in_a_second_subsystem_is_refused(ctest_t *test) {
    evwire_report report;
    CHECK_EQ_I64(test, plan_strictly(two, 2, &report), EVPLAN_WIRING);
    CHECK_EQ_STR(test, evwire_finding_name(report.finding), "read-outside-subsystem");
}

CTEST_SUITE("notice_keep_wiring", {"the_modules_fit_in_one_subsystem", t_the_modules_fit_in_one_subsystem},
            {"a_reader_in_a_second_subsystem_is_refused", t_a_reader_in_a_second_subsystem_is_refused})

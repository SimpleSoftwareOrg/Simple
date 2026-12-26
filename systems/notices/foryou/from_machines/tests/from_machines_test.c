#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/notices/foryou/from_machines/tests/from_machines_kit.h"
#include "systems/notices/foryou/notice_kinds/notice_kinds.h"

static uint8_t out_bytes[FROM_MACHINES_RAISE_MAX];
static from_machines_view view_one;
static from_machines_view view_two;
static uint8_t saved_subject[NOTICE_SUBJECT_BYTES];

static void check_no_proposal_no_end(ctest_t *test, const from_machines_view *view, uint16_t kind) {
    CHECK_EQ_U64(test, view->raise.kind, kind);
    CHECK_EQ_U64(test, view->raise.proposal, 0);
    CHECK_EQ_U64(test, view->raise.can_undo, 0);
    CHECK_EQ_U64(test, view->raise.until_s, 0);
    CHECK_EQ_U64(test, view->raise.facts & NOTICE_FACT_UNTIL_NOT_KNOWN, 0);
    CHECK_EQ_U64(test, view->raise.choices, 3);
}

static void t_an_unknown_act_has_no_proposal(ctest_t *test) {
    from_machines_meta meta = from_machines_kit_meta(10);
    from_machines_out out;
    from_machines_proc_fact proc = {.event = {.run_id = 88, .request_seq = 2, .reason = PROC_UNKNOWN_AGAIN}};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_proc_unknown(&meta, &proc, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_one));
    check_no_proposal_no_end(test, &view_one, NOTICE_KIND_ACT_UNKNOWN_END);
    from_machines_proc_fact grouped = {.machine = 3, .count = 2, .at_us = 1000, .begin_us = 1000, .machine_away = true};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_proc_unknown(&meta, &grouped, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_one));
    check_no_proposal_no_end(test, &view_one, NOTICE_KIND_ACT_UNKNOWN_END);
    resilience_act_unknown act = {
        .seq = 812, .cluster = 1, .list = 2, .writer = 3, .system = 1, .kind = RESILIENCE_ACT_NEVER, .why = RESILIENCE_UNKNOWN_NO_ANSWER};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_act_unknown(&meta, &act, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_two));
    check_no_proposal_no_end(test, &view_two, NOTICE_KIND_ACT_UNKNOWN_END);
    resilience_event_aside aside = {.seq = 1207, .cluster = 1, .list = 2, .writer = 3, .deaths = 2, .system = 1, .state = RESILIENCE_EVENT_PUT_ASIDE};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_event_aside(&meta, &aside, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_two));
    check_no_proposal_no_end(test, &view_two, NOTICE_KIND_EVENT_SET_ASIDE);
}

static from_machines_result emit_node(uint64_t source, uint8_t health, from_machines_out *out) {
    from_machines_meta meta = from_machines_kit_meta(source);
    from_machines_node_fact fact = {.event = {.node = 3, .health = health}, .work_state = FROM_MACHINES_WORK_MOVED};
    from_machines_kit_out(out, out_bytes, sizeof out_bytes);
    return from_machines_node_changed(&meta, &fact, out);
}

static void t_a_machine_that_blinks_is_one_entry(ctest_t *test) {
    from_machines_out out;
    CHECK_EQ_U64(test, emit_node(1, NODEWORK_AWAY, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_one));
    memcpy(saved_subject, view_one.raise.subject, NOTICE_SUBJECT_BYTES);
    CHECK_EQ_U64(test, emit_node(2, NODEWORK_SUSPECT, &out), FROM_MACHINES_NONE);
    CHECK_EQ_U64(test, out.length, 0);
    CHECK_EQ_U64(test, emit_node(3, NODEWORK_AWAY, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_two));
    CHECK(test, memcmp(view_two.raise.subject, saved_subject, NOTICE_SUBJECT_BYTES) == 0);
    CHECK_EQ_U64(test, emit_node(4, NODEWORK_HEALTHY, &out), FROM_MACHINES_OVER);
    CHECK(test, from_machines_kit_read_over(&out, &view_two));
    CHECK_EQ_U64(test, view_two.over.kind, NOTICE_KIND_MACHINE_LOST);
    CHECK(test, memcmp(view_two.over.subject, saved_subject, NOTICE_SUBJECT_BYTES) == 0);
    CHECK_EQ_U64(test, emit_node(5, NODEWORK_AWAY, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_two));
    CHECK(test, memcmp(view_two.raise.subject, saved_subject, NOTICE_SUBJECT_BYTES) == 0);
}

static from_machines_result emit_group(uint64_t count, int64_t begin_us, int64_t at_us, from_machines_out *out) {
    from_machines_meta meta = from_machines_kit_meta(100 + count);
    from_machines_proc_fact fact = {.event = {.run_id = 500 + count, .reason = PROC_UNKNOWN_LOST_CHILD},
                                    .count = count,
                                    .at_us = at_us,
                                    .begin_us = begin_us,
                                    .machine = 3,
                                    .machine_away = true};
    from_machines_kit_out(out, out_bytes, sizeof out_bytes);
    return from_machines_proc_unknown(&meta, &fact, out);
}

static void check_forty_runs(ctest_t *test, int64_t begin_us) {
    from_machines_out out;
    int64_t at_us = begin_us;
    for (uint64_t count = 1; count <= 40; count++) {
        CHECK_EQ_U64(test, emit_group(count, begin_us, at_us, &out), FROM_MACHINES_RAISE);
        CHECK(test, from_machines_kit_read_raise(&out, &view_one));
        if (count == 1) memcpy(saved_subject, view_one.raise.subject, NOTICE_SUBJECT_BYTES);
        CHECK(test, memcmp(view_one.raise.subject, saved_subject, NOTICE_SUBJECT_BYTES) == 0);
        at_us += 3000000;
    }
    CHECK(test, strcmp(view_one.words, "Machine 3 is away; 40 runs had an unknown end in the same 2 minutes.") == 0);
}

static void t_forty_runs_of_a_lost_machine_are_one_entry(ctest_t *test) {
    check_forty_runs(test, 90000000);
    check_forty_runs(test, FROM_MACHINES_GROUP_US);
    check_forty_runs(test, 1800000000000007);
}

static void t_the_two_minutes_run_from_the_given_begin(ctest_t *test) {
    const int64_t begin = 90000001;
    from_machines_out out;
    CHECK_EQ_U64(test, emit_group(1, begin, begin, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_one));
    CHECK(test, from_machines_kit_contains(view_one.words, "; 1 run had"));
    CHECK_EQ_U64(test, emit_group(2, begin, begin + FROM_MACHINES_GROUP_US - 1, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_two));
    CHECK(test, memcmp(view_one.raise.subject, view_two.raise.subject, NOTICE_SUBJECT_BYTES) == 0);
    CHECK_EQ_U64(test, emit_group(2, begin, begin + FROM_MACHINES_GROUP_US, &out), FROM_MACHINES_REFUSED_FIELD);
    CHECK_EQ_U64(test, emit_group(2, begin, begin - 1, &out), FROM_MACHINES_REFUSED_FIELD);
    CHECK_EQ_U64(test, emit_group(2, begin, INT64_MAX, &out), FROM_MACHINES_REFUSED_FIELD);
    CHECK_EQ_U64(test, emit_group(2, 0, 0, &out), FROM_MACHINES_REFUSED_FIELD);
    CHECK_EQ_U64(test, emit_group(2, -1, 0, &out), FROM_MACHINES_REFUSED_FIELD);
    CHECK_EQ_U64(test, out.length, 0);
    CHECK_EQ_U64(test, emit_group(1, begin + 1, begin + 1, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_two));
    CHECK(test, memcmp(view_one.raise.subject, view_two.raise.subject, NOTICE_SUBJECT_BYTES) != 0);
}

static void t_a_request_that_nobody_knows_is_not_named(ctest_t *test) {
    from_machines_meta meta = from_machines_kit_meta(1);
    from_machines_out out;
    from_machines_proc_fact proc = {.event = {.run_id = 88, .reason = PROC_UNKNOWN_LOST_CHILD}};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_proc_unknown(&meta, &proc, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_one));
    CHECK(test, strcmp(view_one.title, "Run 88") == 0);
    proc.event.request_seq = 1;
    proc.event.reason = PROC_UNKNOWN_WAIT_FAILED;
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_proc_unknown(&meta, &proc, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_two));
    CHECK(test, strcmp(view_two.title, "Run 88, request 1") == 0);
    CHECK(test, from_machines_kit_contains(view_two.words, "wait failed"));
}

static void t_two_copies_again_end_the_warning(ctest_t *test) {
    from_machines_out out;
    from_machines_meta meta = from_machines_kit_meta(1);
    from_machines_copies_fact fact = {.list = 2, .copies = 1};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_copies(&meta, &fact, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_one));
    CHECK_EQ_U64(test, view_one.raise.kind, NOTICE_KIND_SINGLE_COPY_LEFT);
    memcpy(saved_subject, view_one.raise.subject, NOTICE_SUBJECT_BYTES);
    meta.source = 2;
    fact.copies = 0;
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_copies(&meta, &fact, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_two));
    CHECK(test, memcmp(view_two.raise.subject, saved_subject, NOTICE_SUBJECT_BYTES) == 0);
    meta.source = 3;
    fact.copies = 2;
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_copies(&meta, &fact, &out), FROM_MACHINES_OVER);
    CHECK(test, from_machines_kit_read_over(&out, &view_two));
    CHECK_EQ_U64(test, view_two.over.kind, NOTICE_KIND_SINGLE_COPY_LEFT);
    CHECK_EQ_U64(test, view_two.over.how, NOTICE_HOW_OVER);
    CHECK(test, memcmp(view_two.over.subject, saved_subject, NOTICE_SUBJECT_BYTES) == 0);
    meta.source = 4;
    fact.copies = 3;
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_copies(&meta, &fact, &out), FROM_MACHINES_OVER);
}

static void check_raise_unknown(ctest_t *test, from_machines_result got, const from_machines_out *out) {
    CHECK_EQ_U64(test, got, FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(out, &view_one));
    CHECK(test, from_machines_kit_contains(view_one.words, "not known"));
}

static void t_unknown_values_say_not_known_and_never_end(ctest_t *test) {
    from_machines_meta meta = from_machines_kit_meta(1);
    from_machines_out out;
    from_machines_disk_fact disk = {.path = "/data", .path_len = 5, .machine = 3, .root = 1, .verdict = 99};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    check_raise_unknown(test, from_machines_disk(&meta, &disk, &out), &out);
    from_machines_node_fact node = {.event = {.node = 3, .health = 200}};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    check_raise_unknown(test, from_machines_node_changed(&meta, &node, &out), &out);
    from_machines_capacity_fact cap = {.resource = 200, .verdict = FROM_MACHINES_CAPACITY_ENOUGH};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    check_raise_unknown(test, from_machines_capacity(&meta, &cap, &out), &out);
    resilience_event_aside aside = {.seq = 1207, .cluster = 1, .list = 2, .writer = 3, .deaths = 2, .system = 1, .state = 200};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    check_raise_unknown(test, from_machines_event_aside(&meta, &aside, &out), &out);
}

static void t_resilience_subject_vectors_match_catalog(ctest_t *test) {
    char hex[NOTICE_SUBJECT_BYTES * 2 + 1];
    resilience_warned warned_one = {.what = 2, .machine = 2};
    from_machines_subject_warning(&warned_one, saved_subject);
    from_machines_kit_hex(saved_subject, hex);
    CHECK(test, strcmp(hex, "36465f2713ef9c58213cf67696dc83ea") == 0);
    resilience_warned warned_two = {.set = "sessions", .what = 17, .machine = 3, .about = 1};
    from_machines_subject_warning(&warned_two, saved_subject);
    from_machines_kit_hex(saved_subject, hex);
    CHECK(test, strcmp(hex, "8741a06903e013f24f7806468e461763") == 0);
    resilience_warned warned_three = {.set = "sessions", .what = 17, .machine = 3, .about = 2};
    from_machines_subject_warning(&warned_three, saved_subject);
    from_machines_kit_hex(saved_subject, hex);
    CHECK(test, strcmp(hex, "ac8c46bc24efa733b7adc402b8b1678e") == 0);
    resilience_act_unknown act = {.cluster = 1, .list = 2, .writer = 3, .system = 1, .seq = 812};
    from_machines_subject_act_unknown(&act, saved_subject);
    from_machines_kit_hex(saved_subject, hex);
    CHECK(test, strcmp(hex, "fb83e4f40f280bc98ff8ae47d13cb704") == 0);
    resilience_event_aside aside = {.cluster = 1, .list = 2, .writer = 3, .system = 1, .seq = 1207, .state = 1};
    from_machines_subject_event_aside(&aside, saved_subject);
    from_machines_kit_hex(saved_subject, hex);
    CHECK(test, strcmp(hex, "c15eb433ad896fa362f6b87bb3b1a229") == 0);
    resilience_empty_machine empty = {.asked = 20, .boot = 103, .machine = 3, .sign = 1};
    from_machines_subject_empty_machine(&empty, saved_subject);
    from_machines_kit_hex(saved_subject, hex);
    CHECK(test, strcmp(hex, "15b76ce467c8b89b1a6c2ff69964f13a") == 0);
}

static void check_disk_target(ctest_t *test, const char *path, const char *shown) {
    static const char head[] = "Free space on ";
    from_machines_meta meta = from_machines_kit_meta(1);
    from_machines_out out;
    from_machines_disk_fact disk = {.path = path, .path_len = strlen(path), .machine = 3, .root = 1, .verdict = FILLRULE_LOW};
    size_t shown_len = strlen(shown);
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_disk(&meta, &disk, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_one));
    CHECK(test, strncmp(view_one.words + sizeof head - 1, shown, shown_len) == 0);
    CHECK(test, strcmp(view_one.words + sizeof head - 1 + shown_len, " is below the floor.") == 0);
}

static void t_external_text_limits_controls_and_utf8(ctest_t *test) {
    from_machines_meta meta = from_machines_kit_meta(1);
    from_machines_out out;
    char longest[FROM_MACHINES_PATH_MOST + 1];
    memset(longest, 'a', FROM_MACHINES_PATH_MOST);
    longest[FROM_MACHINES_PATH_MOST] = '\0';
    from_machines_disk_fact disk = {.path = longest, .path_len = FROM_MACHINES_PATH_MOST, .machine = 3, .root = 1, .verdict = FILLRULE_LOW};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_disk(&meta, &disk, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_one));
    disk.path_len = FROM_MACHINES_PATH_MOST + 1;
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_disk(&meta, &disk, &out), FROM_MACHINES_REFUSED_LIMIT);
    check_disk_target(test, "/d\r\n\t\x1B\x7Fx", "/d     x");
    check_disk_target(test, "/d\xC3\xE2\x82", "/d???");
    check_disk_target(test, "/d\xC2\x85x\xE2\x80\xAEy\xE2\x80\x8Bz", "/d?x?y?z");
    check_disk_target(test, "/d\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80", "/d\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80");
}

static void t_limits_and_refusals(ctest_t *test) {
    from_machines_meta meta = from_machines_kit_meta(1);
    from_machines_out out;
    from_machines_copies_fact copies = {.list = 2, .copies = 1};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_copies(NULL, &copies, &out), FROM_MACHINES_REFUSED_ARG);
    CHECK_EQ_U64(test, from_machines_copies(&meta, NULL, &out), FROM_MACHINES_REFUSED_ARG);
    CHECK_EQ_U64(test, from_machines_copies(&meta, &copies, NULL), FROM_MACHINES_REFUSED_ARG);
    meta.source = 0;
    CHECK_EQ_U64(test, from_machines_copies(&meta, &copies, &out), FROM_MACHINES_REFUSED_SOURCE);
    meta.source = 1;
    meta.source_system = NOTICE_SYSTEM_MOST + 1;
    CHECK_EQ_U64(test, from_machines_copies(&meta, &copies, &out), FROM_MACHINES_REFUSED_SOURCE);
    meta.source_system = 1;
    meta.holds_up = 5;
    meta.holds_up_known = false;
    CHECK_EQ_U64(test, from_machines_copies(&meta, &copies, &out), FROM_MACHINES_REFUSED_FIELD);
    meta.holds_up = 0;
    meta.since_us = -1;
    CHECK_EQ_U64(test, from_machines_copies(&meta, &copies, &out), FROM_MACHINES_REFUSED_FIELD);
    meta.since_us = 0;
    CHECK_EQ_U64(test, from_machines_copies(&meta, &copies, &out), FROM_MACHINES_RAISE);
    size_t exact = out.length;
    from_machines_kit_out(&out, out_bytes, exact - 1);
    CHECK_EQ_U64(test, from_machines_copies(&meta, &copies, &out), FROM_MACHINES_REFUSED_ROOM);
    CHECK_EQ_U64(test, out.length, 0);
    from_machines_kit_out(&out, out_bytes, exact);
    CHECK_EQ_U64(test, from_machines_copies(&meta, &copies, &out), FROM_MACHINES_RAISE);
    CHECK_EQ_U64(test, out.length, exact);
}

static void t_more_field_refusals(ctest_t *test) {
    from_machines_meta meta = from_machines_kit_meta(1);
    from_machines_out out;
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    from_machines_copies_fact copies = {.list = 0, .copies = 1};
    CHECK_EQ_U64(test, from_machines_copies(&meta, &copies, &out), FROM_MACHINES_REFUSED_FIELD);
    from_machines_disk_fact disk = {.path = NULL, .path_len = 1, .machine = 1, .root = 0, .verdict = FILLRULE_LOW};
    CHECK_EQ_U64(test, from_machines_disk(&meta, &disk, &out), FROM_MACHINES_REFUSED_ARG);
    disk.path = "/a";
    disk.root = FROM_MACHINES_DISK_ROOT_MOST + 1;
    CHECK_EQ_U64(test, from_machines_disk(&meta, &disk, &out), FROM_MACHINES_REFUSED_FIELD);
    from_machines_proc_fact proc = {.event = {.run_id = 1, .request_seq = 1}, .machine = 0, .count = 1, .at_us = 1000, .begin_us = 1000, .machine_away = true};
    CHECK_EQ_U64(test, from_machines_proc_unknown(&meta, &proc, &out), FROM_MACHINES_REFUSED_FIELD);
    proc.machine = 3;
    CHECK_EQ_U64(test, from_machines_proc_unknown(&meta, &proc, &out), FROM_MACHINES_RAISE);
    proc.count = 0;
    CHECK_EQ_U64(test, from_machines_proc_unknown(&meta, &proc, &out), FROM_MACHINES_REFUSED_FIELD);
    proc.count = 1;
    proc.at_us = -1;
    CHECK_EQ_U64(test, from_machines_proc_unknown(&meta, &proc, &out), FROM_MACHINES_REFUSED_FIELD);
    from_machines_capacity_fact cap = {.resource = FROM_MACHINES_RESOURCE_MEMORY, .verdict = FROM_MACHINES_CAPACITY_SHORT, .in_days = 3};
    CHECK_EQ_U64(test, from_machines_capacity(&meta, &cap, &out), FROM_MACHINES_REFUSED_FIELD);
    resilience_event_aside aside = {.seq = 1, .list = 1, .system = 1, .deaths = 1, .state = RESILIENCE_EVENT_PUT_ASIDE};
    CHECK_EQ_U64(test, from_machines_event_aside(&meta, &aside, &out), FROM_MACHINES_REFUSED_FIELD);
}

static void t_disk_per_disk_and_fillrule_states(ctest_t *test) {
    from_machines_meta meta = from_machines_kit_meta(1);
    from_machines_out out;
    from_machines_disk_fact disk = {.path = "/data", .path_len = 5, .machine = 3, .root = 0, .verdict = FILLRULE_LOW};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_disk(&meta, &disk, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_one));
    memcpy(saved_subject, view_one.raise.subject, NOTICE_SUBJECT_BYTES);
    disk.root = 1;
    disk.verdict = FILLRULE_FILLS;
    disk.full_s = 1900000000;
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_disk(&meta, &disk, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_two));
    CHECK(test, memcmp(view_two.raise.subject, saved_subject, NOTICE_SUBJECT_BYTES) != 0);
    CHECK(test, from_machines_kit_contains(view_two.words, "forecast is known"));
    CHECK(test, (view_two.raise.facts & NOTICE_FACT_UNTIL_NOT_KNOWN) != 0);
    disk.verdict = FILLRULE_FINE;
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_disk(&meta, &disk, &out), FROM_MACHINES_OVER);
    CHECK(test, from_machines_kit_read_over(&out, &view_one));
    CHECK_EQ_U64(test, view_one.over.kind, NOTICE_KIND_DISK_FILLS);
    CHECK(test, memcmp(view_one.over.subject, view_two.raise.subject, NOTICE_SUBJECT_BYTES) == 0);
}

static void t_a_disk_that_is_gone_ends_its_entry(ctest_t *test) {
    from_machines_meta meta = from_machines_kit_meta(1);
    from_machines_out out;
    from_machines_disk_fact disk = {.path = "/data", .path_len = 5, .machine = 3, .root = 1, .verdict = FILLRULE_LOW};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_disk(&meta, &disk, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_one));
    disk.gone = true;
    disk.verdict = FILLRULE_UNKNOWN;
    CHECK_EQ_U64(test, from_machines_disk(&meta, &disk, &out), FROM_MACHINES_OVER);
    CHECK(test, from_machines_kit_read_over(&out, &view_two));
    CHECK_EQ_U64(test, view_two.over.kind, NOTICE_KIND_DISK_FILLS);
    CHECK_EQ_U64(test, view_two.over.how, NOTICE_HOW_OVER);
    CHECK(test, memcmp(view_two.over.subject, view_one.raise.subject, NOTICE_SUBJECT_BYTES) == 0);
}

static void t_capacity_resources_and_days(ctest_t *test) {
    from_machines_meta meta = from_machines_kit_meta(1);
    from_machines_out out;
    from_machines_capacity_fact cap = {
        .resource = FROM_MACHINES_RESOURCE_PROCESSOR, .verdict = FROM_MACHINES_CAPACITY_SHORT, .days_known = true, .in_days = 0};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_capacity(&meta, &cap, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_one));
    CHECK(test, from_machines_kit_contains(view_one.words, "processor now"));
    cap.resource = FROM_MACHINES_RESOURCE_NETWORK;
    cap.in_days = 1;
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_capacity(&meta, &cap, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_two));
    CHECK(test, from_machines_kit_contains(view_two.words, "network in 1 day."));
    CHECK(test, memcmp(view_one.raise.subject, view_two.raise.subject, NOTICE_SUBJECT_BYTES) != 0);
    cap.verdict = FROM_MACHINES_CAPACITY_ENOUGH;
    cap.days_known = false;
    cap.in_days = 0;
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_capacity(&meta, &cap, &out), FROM_MACHINES_OVER);
    CHECK(test, from_machines_kit_read_over(&out, &view_one));
    CHECK(test, memcmp(view_one.over.subject, view_two.raise.subject, NOTICE_SUBJECT_BYTES) == 0);
}

static void t_event_aside_and_act_unknown(ctest_t *test) {
    from_machines_meta meta = from_machines_kit_meta(1);
    from_machines_out out;
    resilience_event_aside aside = {.seq = 1207, .cluster = 1, .list = 2, .writer = 3, .deaths = 2, .system = 1, .state = RESILIENCE_EVENT_PUT_ASIDE};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_event_aside(&meta, &aside, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_one));
    CHECK_EQ_U64(test, view_one.raise.kind, NOTICE_KIND_EVENT_SET_ASIDE);
    CHECK_EQ_U64(test, view_one.raise.proposal, 0);
    resilience_act_unknown act = {.seq = 812, .cluster = 1, .list = 2, .writer = 3, .system = 1, .kind = RESILIENCE_ACT_NEVER, .project = 7};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_act_unknown(&meta, &act, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_two));
    CHECK_EQ_U64(test, view_two.raise.project, 7);
}

static void t_resilience_upper_bounds_and_proc_time(ctest_t *test) {
    from_machines_meta meta = from_machines_kit_meta(1);
    from_machines_out out;
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    from_machines_proc_fact single = {.event = {.run_id = 88, .request_seq = 2, .reason = PROC_UNKNOWN_AGAIN}, .at_us = -1};
    CHECK_EQ_U64(test, from_machines_proc_unknown(&meta, &single, &out), FROM_MACHINES_REFUSED_FIELD);
    single.at_us = 0;
    CHECK_EQ_U64(test, from_machines_proc_unknown(&meta, &single, &out), FROM_MACHINES_RAISE);
    resilience_event_aside aside = {
        .seq = (uint64_t)INT64_MAX, .machines = (uint64_t)(UINT32_MAX - 1), .list = 1, .system = 1, .deaths = 2, .state = RESILIENCE_EVENT_PUT_ASIDE};
    CHECK_EQ_U64(test, from_machines_event_aside(&meta, &aside, &out), FROM_MACHINES_RAISE);
    aside.seq = (uint64_t)INT64_MAX + 1u;
    CHECK_EQ_U64(test, from_machines_event_aside(&meta, &aside, &out), FROM_MACHINES_REFUSED_FIELD);
    aside.seq = (uint64_t)INT64_MAX;
    aside.machines = (uint64_t)UINT32_MAX + 1u;
    CHECK_EQ_U64(test, from_machines_event_aside(&meta, &aside, &out), FROM_MACHINES_REFUSED_FIELD);
    resilience_act_unknown act = {.seq = (uint64_t)INT64_MAX, .asked = (uint64_t)INT64_MAX, .list = 1, .system = 1, .kind = RESILIENCE_ACT_NEVER};
    CHECK_EQ_U64(test, from_machines_act_unknown(&meta, &act, &out), FROM_MACHINES_RAISE);
    act.seq = (uint64_t)INT64_MAX + 1u;
    CHECK_EQ_U64(test, from_machines_act_unknown(&meta, &act, &out), FROM_MACHINES_REFUSED_FIELD);
    act.seq = (uint64_t)INT64_MAX;
    act.asked = (uint64_t)INT64_MAX + 1u;
    CHECK_EQ_U64(test, from_machines_act_unknown(&meta, &act, &out), FROM_MACHINES_REFUSED_FIELD);
}

static void t_event_aside_deaths_max_says_or_more(ctest_t *test) {
    from_machines_meta meta = from_machines_kit_meta(1);
    from_machines_out out;
    resilience_event_aside aside = {
        .seq = 1207, .cluster = 1, .list = 2, .writer = 3, .deaths = UINT16_MAX, .system = 1, .state = RESILIENCE_EVENT_PUT_ASIDE};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_event_aside(&meta, &aside, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_one));
    CHECK(test, from_machines_kit_contains(view_one.words, "65535 or more crashes."));
    aside.deaths = UINT16_MAX - 1;
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_event_aside(&meta, &aside, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view_two));
    CHECK(test, from_machines_kit_contains(view_two.words, "65534 crashes."));
    CHECK(test, !from_machines_kit_contains(view_two.words, "or more"));
}

static void t_node_above_last_is_refused(ctest_t *test) {
    from_machines_meta meta = from_machines_kit_meta(1);
    from_machines_out out;
    from_machines_node_fact node = {.event = {.node = NODEWORK_NODE_LAST, .health = NODEWORK_AWAY}, .work_state = FROM_MACHINES_WORK_MOVED};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_node_changed(&meta, &node, &out), FROM_MACHINES_RAISE);
    node.event.health = NODEWORK_SUSPECT;
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_node_changed(&meta, &node, &out), FROM_MACHINES_NONE);
    node.event.health = NODEWORK_HEALTHY;
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_node_changed(&meta, &node, &out), FROM_MACHINES_OVER);
    node.event.node = NODEWORK_NODE_LAST + 1;
    node.event.health = NODEWORK_AWAY;
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_node_changed(&meta, &node, &out), FROM_MACHINES_REFUSED_FIELD);
    node.event.health = NODEWORK_SUSPECT;
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_node_changed(&meta, &node, &out), FROM_MACHINES_REFUSED_FIELD);
    node.event.health = NODEWORK_HEALTHY;
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_node_changed(&meta, &node, &out), FROM_MACHINES_REFUSED_FIELD);
}

CTEST_SUITE("from_machines",
            {"an_unknown_act_has_no_proposal", t_an_unknown_act_has_no_proposal},
            {"a_machine_that_blinks_is_one_entry", t_a_machine_that_blinks_is_one_entry},
            {"forty_runs_of_a_lost_machine_are_one_entry", t_forty_runs_of_a_lost_machine_are_one_entry},
            {"the_two_minutes_run_from_the_given_begin", t_the_two_minutes_run_from_the_given_begin},
            {"a_request_that_nobody_knows_is_not_named", t_a_request_that_nobody_knows_is_not_named},
            {"a_disk_that_is_gone_ends_its_entry", t_a_disk_that_is_gone_ends_its_entry},
            {"two_copies_again_end_the_warning", t_two_copies_again_end_the_warning},
            {"unknown_values_say_not_known_and_never_end", t_unknown_values_say_not_known_and_never_end},
            {"resilience_subject_vectors_match_catalog", t_resilience_subject_vectors_match_catalog},
            {"external_text_limits_controls_and_utf8", t_external_text_limits_controls_and_utf8},
            {"limits_and_refusals", t_limits_and_refusals},
            {"more_field_refusals", t_more_field_refusals},
            {"resilience_upper_bounds_and_proc_time", t_resilience_upper_bounds_and_proc_time},
            {"disk_per_disk_and_fillrule_states", t_disk_per_disk_and_fillrule_states},
            {"capacity_resources_and_days", t_capacity_resources_and_days},
            {"event_aside_and_act_unknown", t_event_aside_and_act_unknown},
            {"event_aside_deaths_max_says_or_more", t_event_aside_deaths_max_says_or_more},
            {"node_above_last_is_refused", t_node_above_last_is_refused})

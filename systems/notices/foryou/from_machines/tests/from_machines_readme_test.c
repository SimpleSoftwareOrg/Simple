#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/notices/foryou/from_machines/from_machines_readme.h"
#include "systems/notices/foryou/from_machines/tests/from_machines_kit.h"

enum { ROW_COUNT = 30, LINE_ROOM = 512 };

typedef struct fact_case {
    const char *name;
    const char *subject;
    const char *subject_hex;
    const char *ends_with;
    from_machines_result want;
} fact_case;

static char line_room[LINE_ROOM];
static core_buf_t line_buf;
static uint8_t out_bytes[FROM_MACHINES_RAISE_MAX];
static from_machines_view row_view;
static from_machines_view end_view;

static const fact_case cases[ROW_COUNT] = {
    {"disk_low", "`machine` u64 LE, `root` u32 LE, 0", "03000000000000000100000000000000", "`disk_fine` (`over`)", FROM_MACHINES_RAISE},
    {"disk_fills", "`machine` u64 LE, `root` u32 LE, 0", "03000000000000000100000000000000", "`disk_fine` (`over`)", FROM_MACHINES_RAISE},
    {"disk_fills_no_forecast", "`machine` u64 LE, `root` u32 LE, 0", "03000000000000000100000000000000", "`disk_fine` (`over`)", FROM_MACHINES_RAISE},
    {"disk_fine", "`machine` u64 LE, `root` u32 LE, 0", "03000000000000000100000000000000", "-", FROM_MACHINES_OVER},
    {"disk_gone", "`machine` u64 LE, `root` u32 LE, 0", "03000000000000000100000000000000", "-", FROM_MACHINES_OVER},
    {"disk_unknown", "`machine` u64 LE, `root` u32 LE, 0", "03000000000000000100000000000000", "`disk_fine` (`over`)", FROM_MACHINES_RAISE},
    {"node_away_moved", "`node` u64 LE, 0", "03000000000000000000000000000000", "`node_healthy` (`over`)", FROM_MACHINES_RAISE},
    {"node_away_waits", "`node` u64 LE, 0", "03000000000000000000000000000000", "`node_healthy` (`over`)", FROM_MACHINES_RAISE},
    {"node_away_unknown_work", "`node` u64 LE, 0", "03000000000000000000000000000000", "`node_healthy` (`over`)", FROM_MACHINES_RAISE},
    {"node_suspect", "-", NULL, "-", FROM_MACHINES_NONE},
    {"node_healthy", "`node` u64 LE, 0", "03000000000000000000000000000000", "-", FROM_MACHINES_OVER},
    {"node_unknown", "`node` u64 LE, 0", "03000000000000000000000000000000", "`node_healthy` (`over`)", FROM_MACHINES_RAISE},
    {"proc_unknown_single", "`run_id` u64 LE, `request_seq` u64 LE", "58000000000000000200000000000000", "none", FROM_MACHINES_RAISE},
    {"proc_unknown_no_request", "`run_id` u64 LE, `request_seq` u64 LE", "58000000000000000000000000000000", "none", FROM_MACHINES_RAISE},
    {"proc_unknown_single_bad_reason", "`run_id` u64 LE, `request_seq` u64 LE", "58000000000000000200000000000000", "none", FROM_MACHINES_RAISE},
    {"proc_unknown_group", "sha256(`lost_runs`, `machine`, `begin_us`)", "23d70d2e8ebeaff3dffa569942a68076", "none", FROM_MACHINES_RAISE},
    {"copies_one", "`list` u64 LE, 0", "02000000000000000000000000000000", "`copies_two` (`over`)", FROM_MACHINES_RAISE},
    {"copies_zero", "`list` u64 LE, 0", "02000000000000000000000000000000", "`copies_two` (`over`)", FROM_MACHINES_RAISE},
    {"copies_two", "`list` u64 LE, 0", "02000000000000000000000000000000", "-", FROM_MACHINES_OVER},
    {"capacity_short_now", "`resource` u64 LE, 0", "01000000000000000000000000000000", "`capacity_enough` (`over`)", FROM_MACHINES_RAISE},
    {"capacity_short_days", "`resource` u64 LE, 0", "02000000000000000000000000000000", "`capacity_enough` (`over`)", FROM_MACHINES_RAISE},
    {"capacity_short_unknown_days", "`resource` u64 LE, 0", "03000000000000000000000000000000", "`capacity_enough` (`over`)", FROM_MACHINES_RAISE},
    {"capacity_enough", "`resource` u64 LE, 0", "03000000000000000000000000000000", "-", FROM_MACHINES_OVER},
    {"capacity_unknown_verdict", "`resource` u64 LE, 0", "03000000000000000000000000000000", "`capacity_enough` (`over`)", FROM_MACHINES_RAISE},
    {"capacity_unknown_resource", "`resource` u64 LE, 0", "00000000000000000000000000000000", "none", FROM_MACHINES_RAISE},
    {"event_aside_put", "sha256(event_aside key)", "c15eb433ad896fa362f6b87bb3b1a229", "none", FROM_MACHINES_RAISE},
    {"event_aside_holds", "sha256(event_aside key)", "c500c3b4738e2a117160030339b6ee38", "none", FROM_MACHINES_RAISE},
    {"event_aside_unknown", "sha256(event_aside key)", "d11df05f282287825b13f8e838ad0dd4", "none", FROM_MACHINES_RAISE},
    {"act_unknown", "sha256(act_unknown key)", "fb83e4f40f280bc98ff8ae47d13cb704", "none", FROM_MACHINES_RAISE},
    {"act_unknown_bad_why", "sha256(act_unknown key)", "fb83e4f40f280bc98ff8ae47d13cb704", "none", FROM_MACHINES_RAISE},
};

static from_machines_result run_disk_case(size_t index, const from_machines_meta *meta, from_machines_out *out) {
    from_machines_disk_fact disk = {.path = "/data", .path_len = 5, .machine = 3, .root = 1};
    if (index == 0) disk.verdict = FILLRULE_LOW;
    if (index == 1) { disk.verdict = FILLRULE_FILLS; disk.full_s = 1900000000; }
    if (index == 2) disk.verdict = FILLRULE_FILLS;
    if (index == 3) disk.verdict = FILLRULE_FINE;
    if (index == 4) disk.gone = true;
    if (index == 5) disk.verdict = FILLRULE_UNKNOWN;
    return from_machines_disk(meta, &disk, out);
}

static from_machines_result run_node_case(size_t index, const from_machines_meta *meta, from_machines_out *out) {
    from_machines_node_fact node = {.event = {.node = 3, .health = NODEWORK_AWAY}};
    if (index == 6) node.work_state = FROM_MACHINES_WORK_MOVED;
    if (index == 7) node.work_state = FROM_MACHINES_WORK_WAITS;
    if (index == 9) node.event.health = NODEWORK_SUSPECT;
    if (index == 10) node.event.health = NODEWORK_HEALTHY;
    if (index == 11) node.event.health = 99;
    return from_machines_node_changed(meta, &node, out);
}

static from_machines_result run_proc_case(size_t index, const from_machines_meta *meta, from_machines_out *out) {
    from_machines_proc_fact proc = {.event = {.run_id = 88, .request_seq = 2, .reason = PROC_UNKNOWN_AGAIN}};
    if (index == 13) { proc.event.request_seq = 0; proc.event.reason = PROC_UNKNOWN_LOST_CHILD; }
    if (index == 14) proc.event.reason = 99;
    if (index == 15) { proc.machine = 3; proc.begin_us = 1800000000000007; proc.at_us = 1800000001000007; proc.count = 40; proc.machine_away = true; }
    return from_machines_proc_unknown(meta, &proc, out);
}

static from_machines_result run_capacity_case(size_t index, const from_machines_meta *meta, from_machines_out *out) {
    from_machines_capacity_fact cap = {.verdict = FROM_MACHINES_CAPACITY_SHORT, .days_known = true};
    if (index == 19) cap.resource = FROM_MACHINES_RESOURCE_PROCESSOR;
    if (index == 20) { cap.resource = FROM_MACHINES_RESOURCE_MEMORY; cap.in_days = 7; }
    if (index == 21) { cap.resource = FROM_MACHINES_RESOURCE_DISK; cap.days_known = false; }
    if (index == 22) { cap.resource = FROM_MACHINES_RESOURCE_DISK; cap.verdict = FROM_MACHINES_CAPACITY_ENOUGH; cap.days_known = false; }
    if (index == 23) { cap.resource = FROM_MACHINES_RESOURCE_DISK; cap.verdict = FROM_MACHINES_CAPACITY_UNKNOWN; cap.days_known = false; }
    if (index == 24) { cap.verdict = FROM_MACHINES_CAPACITY_UNKNOWN; cap.days_known = false; }
    return from_machines_capacity(meta, &cap, out);
}

static from_machines_result run_resilience_case(size_t index, const from_machines_meta *meta, from_machines_out *out) {
    if (index <= 27) {
        uint8_t states[] = {RESILIENCE_EVENT_PUT_ASIDE, RESILIENCE_EVENT_HOLDS_LIST, 200};
        resilience_event_aside aside = {.seq = 1207, .cluster = 1, .list = 2, .writer = 3, .deaths = 2, .system = 1, .state = states[index - 25]};
        return from_machines_event_aside(meta, &aside, out);
    }
    uint8_t whys[] = {RESILIENCE_UNKNOWN_NO_ANSWER, 200};
    resilience_act_unknown act = {.seq = 812, .cluster = 1, .list = 2, .writer = 3, .system = 1, .kind = RESILIENCE_ACT_NEVER, .why = whys[index - 28]};
    return from_machines_act_unknown(meta, &act, out);
}

static from_machines_result run_case(size_t index, from_machines_out *out) {
    from_machines_meta meta = from_machines_kit_meta(1);
    from_machines_kit_out(out, out_bytes, sizeof out_bytes);
    if (index <= 5) return run_disk_case(index, &meta, out);
    if (index <= 11) return run_node_case(index, &meta, out);
    if (index <= 15) return run_proc_case(index, &meta, out);
    if (index <= 18) {
        uint32_t counts[] = {1, 0, 2};
        from_machines_copies_fact copies = {.list = 2, .copies = counts[index - 16]};
        return from_machines_copies(&meta, &copies, out);
    }
    if (index <= 24) return run_capacity_case(index, &meta, out);
    return run_resilience_case(index, &meta, out);
}

static from_machines_result run_end_case(size_t index, from_machines_out *out) {
    from_machines_meta meta = from_machines_kit_meta(2);
    from_machines_kit_out(out, out_bytes, sizeof out_bytes);
    if (index <= 5) return run_disk_case(3, &meta, out);
    if (index <= 11) return run_node_case(10, &meta, out);
    if (index <= 18) {
        from_machines_copies_fact copies = {.list = 2, .copies = 2};
        return from_machines_copies(&meta, &copies, out);
    }
    uint8_t resources[] = {FROM_MACHINES_RESOURCE_PROCESSOR, FROM_MACHINES_RESOURCE_MEMORY, FROM_MACHINES_RESOURCE_DISK,
                           FROM_MACHINES_RESOURCE_DISK, FROM_MACHINES_RESOURCE_DISK, FROM_MACHINES_RESOURCE_UNKNOWN};
    from_machines_capacity_fact cap = {.resource = resources[index - 19], .verdict = FROM_MACHINES_CAPACITY_ENOUGH};
    return from_machines_capacity(&meta, &cap, out);
}

static void put_text(const char *text) {
    core_buf_put_str(&line_buf, core_str_from_cstr(text));
}

static void put_choices(const char *raw, size_t len) {
    put_text(" | ");
    if (len == 0) {
        put_text("-");
        return;
    }
    for (size_t index = 0; index < len; index++) {
        if (raw[index] == '\n') {
            if (index + 1 < len) put_text("; ");
            continue;
        }
        core_buf_put_char(&line_buf, raw[index]);
    }
}

static void format_over(ctest_t *test, const fact_case *item, const from_machines_out *out) {
    CHECK(test, from_machines_kit_read_over(out, &row_view));
    put_text("`over` kind ");
    core_buf_put_u64(&line_buf, row_view.over.kind);
    put_text(" | ");
    put_text(item->subject);
    put_text(" | - | - | - | - |");
}

static void format_raise(ctest_t *test, const fact_case *item, const from_machines_out *out) {
    CHECK(test, from_machines_kit_read_raise(out, &row_view));
    put_text("`raise` kind ");
    core_buf_put_u64(&line_buf, row_view.raise.kind);
    put_text(" | ");
    put_text(item->subject);
    put_text(" | `");
    put_text(row_view.title);
    put_text("` | `");
    put_text(row_view.words);
    put_text("`");
    put_choices(row_view.choices, row_view.choices_len);
    put_text(" | ");
    put_text(item->ends_with);
    put_text(" |");
}

static void format_case(ctest_t *test, size_t index, from_machines_result got, const from_machines_out *out) {
    const fact_case *item = &cases[index];
    CHECK(test, core_buf_init(&line_buf, line_room, sizeof line_room));
    put_text("| `");
    put_text(item->name);
    put_text("` | ");
    if (got == FROM_MACHINES_NONE) {
        put_text("`none` | - | - | - | - | - |");
        return;
    }
    if (got == FROM_MACHINES_OVER) {
        format_over(test, item, out);
        return;
    }
    format_raise(test, item, out);
}

static core_str_t next_line(core_str_t *rest) {
    core_str_t line;
    core_str_t tail;
    if (!core_str_split_once(*rest, core_str_from_cstr("\n"), &line, &tail)) {
        line = *rest;
        *rest = (core_str_t){"", 0};
        return line;
    }
    *rest = tail;
    return line;
}

static core_str_t table_body(ctest_t *test) {
    core_str_t head;
    core_str_t body;
    core_str_t text = {(const char *)from_machines_readme, from_machines_readme_len};
    CHECK(test, core_str_split_once(text, core_str_from_cstr("\n## Fact table\n\n"), &head, &body));
    next_line(&body);
    next_line(&body);
    return body;
}

static void check_row_subject(ctest_t *test, size_t index, from_machines_result got, const from_machines_out *out) {
    char hex[NOTICE_SUBJECT_BYTES * 2 + 1];
    if (got == FROM_MACHINES_NONE) {
        CHECK(test, cases[index].subject_hex == NULL);
        return;
    }
    const uint8_t *subject = got == FROM_MACHINES_OVER ? end_view.over.subject : row_view.raise.subject;
    if (got == FROM_MACHINES_OVER) {
        CHECK(test, from_machines_kit_read_over(out, &end_view));
    } else {
        CHECK(test, from_machines_kit_read_raise(out, &row_view));
    }
    from_machines_kit_hex(subject, hex);
    CHECK(test, strcmp(hex, cases[index].subject_hex) == 0);
}

static void check_row_end(ctest_t *test, size_t index, from_machines_result got) {
    from_machines_out end_out;
    if (got != FROM_MACHINES_RAISE) return;
    if (strcmp(cases[index].ends_with, "none") == 0) {
        if (index == 24) CHECK_EQ_U64(test, run_end_case(index, &end_out), FROM_MACHINES_RAISE);
        return;
    }
    CHECK_EQ_U64(test, run_end_case(index, &end_out), FROM_MACHINES_OVER);
    CHECK(test, from_machines_kit_read_over(&end_out, &end_view));
    CHECK_EQ_U64(test, end_view.over.kind, row_view.raise.kind);
    CHECK(test, memcmp(end_view.over.subject, row_view.raise.subject, NOTICE_SUBJECT_BYTES) == 0);
}

static void t_readme_table_matches_exact_outputs(ctest_t *test) {
    core_str_t rest = table_body(test);
    from_machines_out out;
    for (size_t index = 0; index < ROW_COUNT; index++) {
        from_machines_result got = run_case(index, &out);
        CHECK_EQ_U64(test, got, cases[index].want);
        format_case(test, index, got, &out);
        CHECK(test, !core_buf_overflow(&line_buf));
        core_str_t found = next_line(&rest);
        core_str_t want = core_buf_str(&line_buf);
        CHECK(test, core_str_eq(found, want));
    }
}

static void t_readme_table_has_no_extra_rows(ctest_t *test) {
    core_str_t rest = table_body(test);
    size_t seen = 0;
    while (rest.len > 0) {
        core_str_t line = next_line(&rest);
        if (line.len == 0) break;
        CHECK(test, core_str_starts_with(line, core_str_from_cstr("| ")));
        seen++;
    }
    CHECK_EQ_U64(test, seen, ROW_COUNT);
}

static void t_readme_table_subjects_and_ends(ctest_t *test) {
    from_machines_out out;
    for (size_t index = 0; index < ROW_COUNT; index++) {
        from_machines_result got = run_case(index, &out);
        CHECK_EQ_U64(test, got, cases[index].want);
        check_row_subject(test, index, got, &out);
        check_row_end(test, index, got);
    }
}

CTEST_SUITE("from_machines_readme",
            {"readme_table_matches_exact_outputs", t_readme_table_matches_exact_outputs},
            {"readme_table_has_no_extra_rows", t_readme_table_has_no_extra_rows},
            {"readme_table_subjects_and_ends", t_readme_table_subjects_and_ends})

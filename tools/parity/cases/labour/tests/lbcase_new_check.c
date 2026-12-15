#include "tools/parity/cases/labour/tests/lbcase_new_check.h"

#include <stdio.h>
#include <string.h>

#include "tools/parity/case/casecmp.h"
#include "tools/parity/cases/labour/lbcase_goldens.h"
#include "tools/parity/cases/labour/lbcase_new.h"

enum { REPORT_BYTES = 1048576, WHY_BYTES = 512 };

static lbcase_new_work work;
static casecmp_accepted accepted;
static char report_room[REPORT_BYTES];
static char why_room[WHY_BYTES];
static char settles_room[PARITY_NEW_SETTLES_BYTES];
static char dump_room[LBCASE_DUMP_BYTES];

static casecmp_verdict compare(core_str_t case_id, const lbcase_block *golden, const lbcase_block *fresh) {
    casecmp_input input = {case_id, {golden->transcript, fresh->transcript}, {golden->dump, fresh->dump}};
    casecmp_counts counts;
    core_buf_t report;
    core_buf_t why;
    core_str_t entries = core_str_from_cstr("");
    casecmp_verdict verdict;
    if (!core_buf_init(&report, report_room, sizeof report_room) || !core_buf_init(&why, why_room, sizeof why_room)) {
        return CASECMP_E_ARG;
    }
    if (casecmp_read(&accepted, entries, &why) != CASE_OK) {
        return CASECMP_E_ARG;
    }
    verdict = casecmp_run(&input, &accepted, &counts, &report);
    if (verdict != CASECMP_PASS) fprintf(stderr, "%s", parity_new_settles_text(&work.runner, case_id, settles_room, sizeof settles_room));
    if (verdict != CASECMP_PASS) {
        fprintf(stderr, "%.*s\n", (int)core_buf_len(&report), core_buf_cstr(&report));
    }
    return verdict;
}

typedef struct object_scan {
    size_t depth;
    bool quoted;
    bool escaped;
} object_scan;

static bool closes_object(object_scan *scan, char letter) {
    if (scan->escaped) scan->escaped = false;
    else if (scan->quoted && letter == '\\') scan->escaped = true;
    else if (letter == '"') scan->quoted = !scan->quoted;
    else if (!scan->quoted && letter == '{') scan->depth++;
    else if (!scan->quoted && letter == '}' && scan->depth > 0) return --scan->depth == 0;
    return false;
}

static size_t object_length(core_str_t text) {
    object_scan scan = {0, false, false};
    for (size_t index = 0; index < text.len; index++) {
        if (closes_object(&scan, text.ptr[index])) return index + 1;
    }
    return CORE_NPOS;
}

static bool entry_of(core_str_t line, core_str_t *entry) {
    size_t begin = core_str_find(line, core_str_from_cstr("{\"name\":\"labour\",\"title\""));
    core_str_t rest;
    size_t length;
    if (begin == CORE_NPOS) return false;
    rest = (core_str_t){line.ptr + begin, line.len - begin};
    length = object_length(rest);
    if (length == CORE_NPOS) return false;
    *entry = (core_str_t){rest.ptr, length};
    return true;
}

static void check_step(ctest_t *test, core_str_t old_line, core_str_t new_line) {
    core_str_t entry;
    bool listing = core_str_find(old_line, core_str_from_cstr("\"tools\":[")) != CORE_NPOS;
    if (!listing) {
        CHECK(test, core_str_eq(old_line, new_line));
        return;
    }
    CHECK(test, entry_of(old_line, &entry));
    CHECK(test, core_str_find(new_line, entry) != CORE_NPOS);
}

static void check_tools_list(ctest_t *test, const lbcase_block *golden, const lbcase_block *fresh, core_str_t case_id) {
    size_t steps = 0;
    lbcase_block same = {fresh->transcript, golden->dump};
    while (lbcase_line_of(golden->transcript, steps + 2).len > 0) {
        steps++;
    }
    CHECK(test, steps > 0);
    for (size_t step = 0; step < steps; step++) {
        check_step(test, lbcase_line_of(golden->transcript, step + 2), lbcase_line_of(fresh->transcript, step + 2));
    }
    CHECK_EQ_I64(test, compare(case_id, &same, fresh), CASECMP_PASS);
}

static void check_case(ctest_t *test, const lbcase_def *def, core_str_t bundle) {
    core_str_t case_id;
    core_str_t base;
    core_buf_t room;
    lbcase_lookup lookup;
    lbcase_block golden;
    lbcase_block fresh;
    CHECK_EQ_I64(test, lbcase_new_run(&work, def), LBCASE_NEW_OK);
    CHECK(test, lbcase_case_id(core_buf_str(&work.text), &case_id));
    CHECK(test, lbcase_seed_base(def->seed, &base));
    CHECK(test, core_buf_init(&room, dump_room, sizeof dump_room));
    lookup = (lbcase_lookup){bundle, base, &room};
    CHECK(test, lbcase_bundle_find(&lookup, case_id, &golden));
    fresh = lbcase_new_block(&work);
    if (def->compare == LBCASE_COMPARE_STEPS) {
        CHECK_EQ_I64(test, compare(case_id, &golden, &fresh), CASECMP_PASS);
    } else {
        check_tools_list(test, &golden, &fresh, case_id);
    }
}

void lbcase_new_check_group(ctest_t *test, const char *group) {
    core_str_t bundle;
    CHECK(test, lbcase_golden_of(group, &bundle));
    for (size_t index = 0; index < lbcase_case_count; index++) {
        if (strcmp(lbcase_cases[index].group, group) == 0) {
            check_case(test, &lbcase_cases[index], bundle);
        }
    }
}

#include "tools/parity/cases/invoices/tests/ivcase_new_check.h"

#include <stdio.h>
#include <string.h>

#include "tools/parity/case/casecmp.h"
#include "tools/parity/cases/invoices/ivcase_goldens.h"
#include "tools/parity/cases/invoices/ivcase_new.h"

enum { REPORT_BYTES = 1048576, WHY_BYTES = 512, FEWEST_EDITS = 3 };

typedef enum { EDIT_TRANSCRIPT = 0, EDIT_DUMP = 1 } edit_side;

typedef struct edit_run {
    core_str_t case_id;
    const ivcase_block *golden;
    const ivcase_block *fresh;
} edit_run;

static ivcase_new_work work;
static casecmp_accepted accepted;
static char report_room[REPORT_BYTES];
static char why_room[WHY_BYTES];
static char settles_room[PARITY_NEW_SETTLES_BYTES];
static char dump_room[IVCASE_DUMP_BYTES];
static char edited_room[IVCASE_TRANSCRIPT_BYTES];
static core_buf_t report;

static casecmp_verdict judged(core_str_t case_id, const ivcase_block *golden, const ivcase_block *fresh) {
    casecmp_input input = {case_id, {golden->transcript, fresh->transcript}, {golden->dump, fresh->dump}};
    casecmp_counts counts;
    core_buf_t why;
    if (!core_buf_init(&report, report_room, sizeof report_room) || !core_buf_init(&why, why_room, sizeof why_room)) {
        return CASECMP_E_ARG;
    }
    if (casecmp_read(&accepted, core_str_from_cstr(""), &why) != CASE_OK) {
        return CASECMP_E_ARG;
    }
    return casecmp_run(&input, &accepted, &counts, &report);
}

static casecmp_verdict compare(core_str_t case_id, const ivcase_block *golden, const ivcase_block *fresh) {
    casecmp_verdict verdict = judged(case_id, golden, fresh);
    if (verdict != CASECMP_PASS) {
        fprintf(stderr, "%s", parity_new_settles_text(&work.runner, case_id, settles_room, sizeof settles_room));
        fprintf(stderr, "%.*s\n", (int)core_buf_len(&report), core_buf_cstr(&report));
    }
    return verdict;
}

static void check_edits(ctest_t *test, const edit_run *run, edit_side side) {
    core_str_t text = side == EDIT_DUMP ? run->golden->dump : run->golden->transcript;
    ivcase_block edited = *run->golden;
    size_t edits = 0;
    CHECK(test, text.len <= sizeof edited_room);
    if (text.len > sizeof edited_room) {
        return;
    }
    memcpy(edited_room, text.ptr, text.len);
    *(side == EDIT_DUMP ? &edited.dump : &edited.transcript) = (core_str_t){edited_room, text.len};
    for (size_t position = 1; position < text.len; position++) {
        if (text.ptr[position] != '\n' || text.ptr[position - 1] == '\n') {
            continue;
        }
        edited_room[position - 1] = (char)(text.ptr[position - 1] ^ 1);
        CHECK_EQ_I64(test, judged(run->case_id, &edited, run->fresh), CASECMP_FAIL);
        edited_room[position - 1] = text.ptr[position - 1];
        edits++;
    }
    CHECK(test, edits >= FEWEST_EDITS);
}

static void check_every_line_counts(ctest_t *test, core_str_t case_id, const ivcase_block *golden,
                                    const ivcase_block *fresh) {
    if (core_str_find(golden->transcript, core_str_from_cstr("\"tools\":[")) == CORE_NPOS) {
        return;
    }
    edit_run run = {case_id, golden, fresh};
    check_edits(test, &run, EDIT_TRANSCRIPT);
    check_edits(test, &run, EDIT_DUMP);
}

static bool run_case(const ivcase_def *def, core_str_t bundle, core_str_t *case_id, ivcase_block *golden) {
    core_str_t base;
    core_buf_t room;
    ivcase_lookup lookup;
    if (ivcase_new_run(&work, def) != IVCASE_NEW_OK || !ivcase_case_id(core_buf_str(&work.text), case_id)) {
        return false;
    }
    if (!ivcase_seed_base(def->seed, &base) || !core_buf_init(&room, dump_room, sizeof dump_room)) {
        return false;
    }
    lookup = (ivcase_lookup){bundle, base, &room};
    return ivcase_bundle_find(&lookup, *case_id, golden);
}

static void check_case(ctest_t *test, const ivcase_def *def, core_str_t bundle) {
    core_str_t case_id;
    ivcase_block golden;
    ivcase_block fresh;
    CHECK(test, run_case(def, bundle, &case_id, &golden));
    fresh = ivcase_new_block(&work);
    CHECK_EQ_I64(test, compare(case_id, &golden, &fresh), CASECMP_PASS);
    check_every_line_counts(test, case_id, &golden, &fresh);
}

void ivcase_new_check_group(ctest_t *test, const char *group) {
    core_str_t bundle;
    CHECK(test, ivcase_golden_of(group, &bundle));
    for (size_t index = 0; index < ivcase_case_count; index++) {
        if (strcmp(ivcase_cases[index].group, group) == 0) {
            check_case(test, &ivcase_cases[index], bundle);
        }
    }
}

#include <stdlib.h>
#include <string.h>

#include "tools/design/step/designstep.h"

static designstep_state fuzz_state;
static checkreport fuzz_report;
static char fuzz_out[DESIGNSTEP_REPORT_BYTES];
static char fuzz_again[DESIGNSTEP_REPORT_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool same_finds(const checkreport *left, const checkreport *right) {
    if (left->find_count != right->find_count) return false;
    for (uint32_t index = 0u; index < left->find_count; index++) {
        const checkreport_find *first = &left->find[index];
        const checkreport_find *second = &right->find[index];
        if (!core_str_eq(first->place, second->place)) return false;
        if (!core_str_eq(first->rule, second->rule)) return false;
        if (!core_str_eq(first->text, second->text)) return false;
    }
    return true;
}

static bool same_examples(const checkreport *left, const checkreport *right) {
    if (left->example_count != right->example_count) return false;
    for (uint32_t index = 0u; index < left->example_count; index++) {
        if (left->example[index].number != right->example[index].number) return false;
        if (left->example[index].result != right->example[index].result) return false;
    }
    return true;
}

static bool same_rules(const checkreport *left, const checkreport *right) {
    if (left->rule_count != right->rule_count) return false;
    for (uint32_t index = 0u; index < left->rule_count; index++) {
        const checkreport_rule *first = &left->rule[index];
        const checkreport_rule *second = &right->rule[index];
        if (first->number != second->number || first->checked != second->checked) return false;
        if (!core_str_eq(first->text, second->text)) return false;
    }
    return true;
}

static bool same_header(const checkreport *left, const checkreport *right) {
    if (!core_str_eq(left->check, right->check) || !core_str_eq(left->tool, right->tool)) return false;
    if (memcmp(left->input, right->input, CHECKREPORT_HASH_BYTES) != 0) return false;
    if (left->expected != right->expected || left->covered != right->covered) return false;
    if (left->finds != right->finds || left->protected_by != right->protected_by) return false;
    return left->file_count == right->file_count && right->whole;
}

static bool same_report(const checkreport *left, const checkreport *right) {
    return same_header(left, right) && same_finds(left, right) && same_examples(left, right) && same_rules(left, right);
}

static void check_roundtrip(const designstep_inputs *inputs, designstep_check check) {
    designstep_reset(&fuzz_state);
    if (designstep_run(check, inputs, &fuzz_state) != 0) return;
    core_buf_t buf;
    if (!core_buf_init(&buf, fuzz_out, sizeof fuzz_out)) abort();
    if (checkreport_write(&fuzz_state.report, &buf) != CHECKREPORT_FINE) abort();
    core_str_t first = core_buf_str(&buf);
    checkreport_refusal refusal = {0};
    if (!checkreport_read(first, &fuzz_report, &refusal)) abort();
    if (!same_report(&fuzz_state.report, &fuzz_report)) abort();
    core_buf_t again;
    if (!core_buf_init(&again, fuzz_again, sizeof fuzz_again)) abort();
    if (checkreport_write(&fuzz_report, &again) != CHECKREPORT_FINE) abort();
    if (!core_str_eq(core_buf_str(&again), first)) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t part = size / 3u;
    if (part > DESIGNSTEP_FILE_BYTES) part = DESIGNSTEP_FILE_BYTES;
    const char *raw = size == 0u ? "" : (const char *)data;
    designstep_inputs inputs = {
        .agreed = {raw, part},
        .result = {raw + part, part},
        .examples = {raw + 2u * part, size - 2u * part > DESIGNSTEP_FILE_BYTES ? DESIGNSTEP_FILE_BYTES : size - 2u * part},
    };
    check_roundtrip(&inputs, DESIGNSTEP_CHECK_RULES);
    check_roundtrip(&inputs, DESIGNSTEP_CHECK_EXAMPLES);
    static const char agreed_sample[] =
        "form 1\nkind design\nname door\ngoal Check.\none person yes\nin door.scan from door\n"
        "module systems/door\nrisk low ok\nrule R1 One rule.\nexample X1 for R1\n"
        "when door.scan ticket=1\nthen door.scan ticket=1\n";
    static const char result_sample[] =
        "form 1\nkind result\nname door\ngoal Check.\n"
        "from 0000000000000000000000000000000000000000000000000000000000000000\n"
        "app door\ncommit 4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d\n"
        "tree 9e029e029e029e029e029e029e029e029e029e02\nrule R1 checked r1_one\n";
    designstep_inputs fuzz_examples = {
        .agreed = core_str_from_cstr(agreed_sample),
        .result = core_str_from_cstr(result_sample),
        .examples = {raw, size > DESIGNSTEP_FILE_BYTES ? DESIGNSTEP_FILE_BYTES : size},
    };
    check_roundtrip(&fuzz_examples, DESIGNSTEP_CHECK_EXAMPLES);
    return 0;
}

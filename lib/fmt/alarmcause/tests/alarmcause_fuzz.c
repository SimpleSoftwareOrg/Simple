#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/alarmcause/alarmcause.h"
#include "lib/fmt/alarmcause/alarmcause_good.h"

static char fuzz_proof_room[ALARMCAUSE_PROOF_MOST + 1];
static char fuzz_line_room[ALARMLINE_LONGEST + 1];
static alarmcause_report fuzz_report;
static alarmcause_report fuzz_zero;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void check_one(core_str_t text) {
    alarmcause_reason reason = ALARMCAUSE_OK;
    uint64_t key = 0u;
    uint8_t cause[ALARMLINE_CAUSE_BYTES];
    core_buf_t into;
    core_str_t proof;
    memset(&fuzz_report, 0x5A, sizeof fuzz_report);
    if (!alarmcause_read(text, &fuzz_report, &reason)) {
        require(reason != ALARMCAUSE_OK);
        require(memcmp(&fuzz_report, &fuzz_zero, sizeof fuzz_zero) == 0);
        return;
    }
    require(reason == ALARMCAUSE_OK);
    require(fuzz_report.key != 0u);
    require(alarmcause_key(fuzz_report.kind, fuzz_report.subject, &key));
    require(key == fuzz_report.key);
    require(alarmline_cause(fuzz_report.kind, fuzz_report.subject, cause));
    require(fuzz_report.action == alarmcause_action_of(fuzz_report.kind));
    require(core_buf_init(&into, fuzz_proof_room, sizeof fuzz_proof_room));
    require(alarmcause_write_proof(&fuzz_report, &into, &reason));
    proof = core_buf_str(&into);
    require(proof.len <= ALARMCAUSE_PROOF_MOST);
    require(core_str_starts_with(proof, core_str_from_cstr("data (not an order)\nvalue: ")));
    require(core_str_find(proof, core_str_from_cstr("\nlimit: ")) != CORE_NPOS);
    require(core_str_find(proof, core_str_from_cstr("\nversion: ")) != CORE_NPOS);
    require(core_str_find(proof, core_str_from_cstr("\nsince: ")) != CORE_NPOS);
    require(core_str_find(proof, core_str_from_cstr("\nquestion: ")) != CORE_NPOS);
}

static void check_built(const uint8_t *data, size_t size) {
    core_str_t words = {(const char *)data, size};
    alarmline alarm = {
        .kind = core_str_from_cstr("errors"),
        .subject = core_str_from_cstr("app web"),
        .title = core_str_from_cstr("Title"),
        .words = words,
        .since_ms = 1700000000000u,
    };
    core_buf_t line;
    if (!core_buf_init(&line, fuzz_line_room, sizeof fuzz_line_room)) return;
    if (!alarmline_write(&line, &alarm)) return;
    check_one(core_buf_str(&line));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t text = {(const char *)data, size};
    core_str_t good = core_str_from_cstr((const char *)alarmcause_good);
    core_str_t line = {NULL, 0};
    check_one(text);
    check_built(data, size);
    if (size > 0u && size <= 16u && core_str_split_once(good, core_str_from_cstr("\n"), &line, &good)) {
        line.len++;
        check_one(line);
    }
    return 0;
}

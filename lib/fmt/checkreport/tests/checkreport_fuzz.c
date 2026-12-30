#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/checkreport/tests/checkreportkit.h"

static checkreportkit_text fuzz_sample;
static checkreportkit_text fuzz_text;
static checkreportkit_text fuzz_first;
static checkreportkit_text fuzz_second;
static checkreport fuzz_report;
static checkreport fuzz_again;
static checkreport fuzz_zeros;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void checkreportfuzz_require(bool holds) {
    if (!holds) abort();
}

static uint32_t checkreportfuzz_lines(core_str_t text) {
    uint32_t lines = 1;
    for (size_t place = 0; place < text.len; place++) lines += text.ptr[place] == '\n' ? 1u : 0u;
    return lines;
}

static void checkreportfuzz_judge(const checkreport *report) {
    checkreport_judgement judgement = checkreportkit_judge(report);
    bool clean = report->expected > 0 && report->covered == report->expected && report->finds == 0;
    checkreportfuzz_require(judgement.answer != CHECKREPORT_PASSED || (report->whole && clean));
    checkreportfuzz_require(judgement.answer != CHECKREPORT_FINDS || (report->whole && report->finds > 0));
    checkreportfuzz_require((judgement.answer == CHECKREPORT_DID_NOT_SAY) == (judgement.why != CHECKREPORT_NOT_SILENT));
}

static bool checkreportfuzz_read(core_str_t text) {
    checkreport_refusal refusal;
    memset(&fuzz_report, 1, sizeof fuzz_report);
    if (!checkreport_read(text, &fuzz_report, &refusal)) {
        checkreportfuzz_require(memcmp(&fuzz_report, &fuzz_zeros, sizeof fuzz_zeros) == 0);
        checkreportfuzz_require(refusal.reason != CHECKREPORT_FINE && refusal.line <= checkreportfuzz_lines(text));
        checkreportfuzz_judge(&fuzz_report);
        return false;
    }
    core_str_t first = checkreportkit_write(&fuzz_first, &fuzz_report);
    checkreportfuzz_require(first.len == text.len && checkreport_read(first, &fuzz_again, &refusal));
    checkreportfuzz_require(core_str_eq(checkreportkit_write(&fuzz_second, &fuzz_again), first));
    checkreportfuzz_judge(&fuzz_report);
    return true;
}

static void checkreportfuzz_changed(core_str_t input, core_str_t sample) {
    size_t length = checkreportkit_body(sample).len;
    for (size_t place = 0; place + 2u < input.len; place += 3u) {
        size_t spot = ((size_t)(uint8_t)input.ptr[place] * 256u + (uint8_t)input.ptr[place + 1u]) % length;
        fuzz_sample.bytes[spot] = input.ptr[place + 2u];
    }
    (void)checkreportfuzz_read(checkreportkit_seal(&fuzz_text, (core_str_t){fuzz_sample.bytes, length}));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t input = {size == 0u ? "" : (const char *)data, size};
    core_str_t sample;
    checkreportkit_sample(&fuzz_report);
    fuzz_report.protected_by = (uint32_t)(size % (CHECKREPORT_PROTECTED_JUDGE + 1u));
    sample = checkreportkit_write(&fuzz_sample, &fuzz_report);
    checkreportfuzz_require(checkreportfuzz_read(sample));
    checkreportfuzz_require(fuzz_report.protected_by == size % (CHECKREPORT_PROTECTED_JUDGE + 1u));
    (void)checkreportfuzz_read(input);
    if (size < CHECKREPORT_BYTES) {
        (void)core_buf_init(&fuzz_text.into, fuzz_text.bytes, sizeof fuzz_text.bytes);
        (void)checkreportfuzz_read(checkreportkit_seal(&fuzz_text, input));
        core_str_t body = checkreportkit_body(sample);
        (void)core_buf_init(&fuzz_second.into, fuzz_second.bytes, sizeof fuzz_second.bytes);
        core_buf_put_str(&fuzz_second.into, body);
        core_buf_put_str(&fuzz_second.into, input);
        (void)checkreportfuzz_read(checkreportkit_seal(&fuzz_text, core_buf_str(&fuzz_second.into)));
    }
    checkreportfuzz_changed(input, sample);
    return 0;
}

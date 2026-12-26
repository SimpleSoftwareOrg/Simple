#include <string.h>

#include "lib/fmt/checkreport/checkreport.h"

static checkreport_silence silence(const checkreport *report, core_str_t check, const uint8_t input[CHECKREPORT_HASH_BYTES]) {
    if (!report->whole) return CHECKREPORT_NOT_READ;
    if (!core_str_eq(report->check, check)) return CHECKREPORT_OTHER_CHECK;
    if (memcmp(report->input, input, sizeof report->input) != 0) return CHECKREPORT_OTHER_INPUT;
    if (report->finds > 0) return CHECKREPORT_NOT_SILENT;
    if (report->expected == 0) return CHECKREPORT_NOTHING_EXPECTED;
    return report->covered == report->expected ? CHECKREPORT_NOT_SILENT : CHECKREPORT_NOT_COVERED;
}

checkreport_judgement checkreport_judge(const checkreport *report, core_str_t check, const uint8_t input[CHECKREPORT_HASH_BYTES]) {
    checkreport_judgement judgement = {.answer = CHECKREPORT_DID_NOT_SAY, .why = silence(report, check, input)};
    if (judgement.why == CHECKREPORT_NOT_SILENT) judgement.answer = report->finds > 0 ? CHECKREPORT_FINDS : CHECKREPORT_PASSED;
    for (uint32_t place = 0; place < report->example_count; place++) {
        judgement.not_run += report->example[place].result == CHECKREPORT_EXAMPLE_NOT_RUN ? 1u : 0u;
    }
    for (uint32_t place = 0; place < report->rule_count; place++) {
        judgement.not_checked += report->rule[place].checked ? 0u : 1u;
    }
    return judgement;
}

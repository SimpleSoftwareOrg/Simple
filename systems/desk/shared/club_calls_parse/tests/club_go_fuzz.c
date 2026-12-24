#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/shared/club_calls_parse/club_go.h"

static const char go_fuzz_whole[] =
    "{\"status\":\"go\",\"before\":\"publish\",\"job_id\":\"0102030405060708090a0b0c0d0e0f10\",\"lease_seq\":7,\"question\":3,"
    "\"lease_end_utc\":1700001000,\"content_hash\":\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\","
    "\"text_hash\":\"cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc\",\"site_id\":3,"
    "\"playbook_hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\",\"flags\":0,\"account\":\"test_user\"}";
static char go_fuzz_text[1024];
static unsigned char go_fuzz_scratch[1024];
static club_go_answer go_fuzz_wanted, go_fuzz_answer;

static bool go_fuzz_read(const char *text, size_t size, club_go_answer *answer) {
    const club_calls_inner_in input = {.text = {text, size}, .scratch = go_fuzz_scratch, .scratch_cap = sizeof go_fuzz_scratch};
    return club_go_parse(&input, answer);
}

static bool go_fuzz_in_range(const club_go_answer *answer) {
    if (answer->verdict == CLUB_GO_VERDICT_STOP) return answer->code != 0u && answer->code <= CLUB_GO_CODE_MAX;
    return answer->verdict == CLUB_GO_VERDICT_GO && answer->lease_end_utc != 0u && answer->lease_end_utc <= INT64_MAX && answer->site_id != 0u &&
           answer->site_id <= UINT16_MAX && answer->flags <= CLUB_CALLS_FLAG_MASK &&
           club_go_account_ok((core_str_t){answer->account, answer->account_bytes});
}

static void go_fuzz_judge(const char *text, size_t size) {
    if (!go_fuzz_read(text, size, &go_fuzz_answer)) {
        if (go_fuzz_answer.verdict != CLUB_GO_VERDICT_NONE) abort();
        return;
    }
    if (!go_fuzz_in_range(&go_fuzz_answer) || go_fuzz_answer.question == 0u || go_fuzz_answer.lease_seq == 0u || go_fuzz_answer.before == 0u) abort();
    bool same = memcmp(&go_fuzz_answer, &go_fuzz_wanted, sizeof go_fuzz_answer) == 0;
    bool taken = go_fuzz_answer.verdict == CLUB_GO_VERDICT_GO && club_go_differs(&go_fuzz_answer, &go_fuzz_wanted) == CLUB_GO_SAME;
    go_fuzz_answer.lease_end_utc = go_fuzz_wanted.lease_end_utc;
    if (same && !taken) abort();
    if (taken && memcmp(&go_fuzz_answer, &go_fuzz_wanted, sizeof go_fuzz_answer) != 0) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t length = sizeof go_fuzz_whole - 1u;
    if (go_fuzz_wanted.verdict == 0u && !go_fuzz_read(go_fuzz_whole, length, &go_fuzz_wanted)) abort();
    go_fuzz_judge((const char *)data, size);
    memcpy(go_fuzz_text, go_fuzz_whole, length);
    for (size_t index = 0u; index + 2u < size; index += 3u) {
        size_t place = ((size_t)data[index] * 256u + data[index + 1u]) % length;
        memcpy(&go_fuzz_text[place], &data[index + 2u], 1u);
    }
    go_fuzz_judge(go_fuzz_text, length);
    return 0;
}

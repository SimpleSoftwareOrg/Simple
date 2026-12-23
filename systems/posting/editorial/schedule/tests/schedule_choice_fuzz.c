#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/schedule/tests/schedule_choice_bench.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { WHEN_FUZZ_HEAD = 16, WHEN_FUZZ_TEXT = 32, WHEN_FUZZ_EVENT = 128 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void when_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void when_fuzz_world(const uint8_t *data) {
    rules_cadence_set rhythm = {.channel = SCHEDULE_CHOICE_BENCH_CHANNEL};
    uint32_t now_s = 0;
    uint32_t start_s = 0;
    memcpy(&now_s, data, sizeof now_s);
    memcpy(&start_s, data + 4, sizeof start_s);
    memcpy(&rhythm.lead_s, data + 8, 3u);
    rhythm.max_per_day = data[11];
    rhythm.pref_hour = data[12] % 24u;
    rhythm.pref_minute = data[13] % 60u;
    rhythm.quiet_weekdays = data[14] & RULES_WEEKDAYS_MASK;
    schedule_choice_bench_set_now(now_s);
    schedule_choice_bench_entry()->event_start_utc = start_s;
    memset(schedule_choice_bench_entry()->event_id, 1, sizeof schedule_choice_bench_entry()->event_id);
    if ((data[14] & WHEN_FUZZ_EVENT) != 0) posting_approval_mark_no_event(schedule_choice_bench_entry()->event_id);
    when_fuzz_require(schedule_choice_bench_rhythm(&rhythm));
}

static int64_t when_fuzz_end(const posting_when_answer *answer) {
    const posts_entry *entry = schedule_choice_bench_entry();
    const bool has_event = !posting_approval_has_no_event(entry->event_id);
    return has_event || answer->form == POSTING_WHEN_FORM_RHYTHM ? entry->event_start_utc : INT64_MAX;
}

static void when_fuzz_check(const posting_when_answer *answer) {
    int64_t start_utc = when_fuzz_end(answer);
    when_fuzz_require(answer->outcome <= POSTING_WHEN_TOO_MANY);
    when_fuzz_require(schedule_choice_bench_say(answer, EDITORIAL_MODE_API)[0] != '\0');
    if (answer->outcome == POSTING_WHEN_OK) {
        when_fuzz_require(answer->due.utc >= answer->now_utc && answer->due.utc <= start_utc);
    }
    if (answer->has_next != 0) {
        int64_t next_end = posting_approval_has_no_event(schedule_choice_bench_entry()->event_id) ? INT64_MAX : start_utc;
        when_fuzz_require(answer->next.utc >= answer->now_utc && answer->next.utc <= next_end);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static bool opened;
    char text[WHEN_FUZZ_TEXT];
    size_t len = 0;
    posting_when_answer answer;
    if (size < WHEN_FUZZ_HEAD) {
        return 0;
    }
    if (!opened) {
        schedule_choice_bench_open();
        opened = true;
    }
    when_fuzz_world(data);
    len = size - WHEN_FUZZ_HEAD < sizeof text ? size - WHEN_FUZZ_HEAD : sizeof text;
    memcpy(text, data + WHEN_FUZZ_HEAD, len);
    answer = schedule_choice_bench_choose_text(data[15] % 3u, (core_str_t){text, len});
    when_fuzz_check(&answer);
    return 0;
}

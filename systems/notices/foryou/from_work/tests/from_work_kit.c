#include "systems/notices/foryou/from_work/tests/from_work_kit.h"

#include <string.h>

static bool same_ci_byte(unsigned char left, unsigned char right) {
    if (left >= 'A' && left <= 'Z') left += 'a' - 'A';
    if (right >= 'A' && right <= 'Z') right += 'a' - 'A';
    return left == right;
}

static void fill_live_base(from_work_fact *fact) {
    fact->round = 1;
    fact->place_state = FROM_WORK_PLACE_LIVE;
    fact->app_name = core_str_from_cstr("Calendar");
}

static void fill_round_or_agent_base(from_work_fact *fact) {
    if (fact->kind == FROM_WORK_FACT_READY_FOR_REVIEW) {
        fact->round = 1;
    } else if (fact->kind == FROM_WORK_FACT_EXAMPLES_TO_CONFIRM || fact->kind == FROM_WORK_FACT_MOCKUPS_TO_LOOK_AT) {
        fact->round = 1;
        fact->count = 3;
        fact->wait_mode = FROM_WORK_WAIT_UNTIL;
        fact->until_s = 1900086400;
    } else if (fact->kind == FROM_WORK_FACT_AGENT_QUESTION) {
        fact->proposed = core_str_from_cstr("use option two");
        fact->silence_means = core_str_from_cstr("option two is taken");
        fact->wait_mode = FROM_WORK_WAIT_UNTIL;
        fact->until_s = 1900003600;
        fact->wait_seconds = FROM_WORK_HOUR_S;
    }
}

static void fill_item_base(from_work_fact *fact) {
    if (fact->kind == FROM_WORK_FACT_PRIORITY_SET) {
        fact->old_priority = core_str_from_cstr("low");
        fact->new_priority = core_str_from_cstr("high");
        fact->reason = core_str_from_cstr("blocks export");
    } else if (fact->kind == FROM_WORK_FACT_FAILED_HANDLED) {
        fact->person = 0;
        fact->what_failed = core_str_from_cstr("import step");
        fact->handling = FROM_WORK_HANDLE_TRIED_AGAIN;
    }
}

from_work_fact from_work_kit_base(from_work_fact_kind kind) {
    from_work_fact fact;
    memset(&fact, 0, sizeof fact);
    fact.kind = kind;
    fact.source = 9001;
    fact.source_system = 3;
    fact.person = 42;
    fact.place = 5;
    fact.project = 2;
    fact.item = (from_work_key){.seq = 100, .cluster = 1, .epoch = 2};
    fact.ask = (from_work_key){.seq = 500, .cluster = 3, .epoch = 4};
    fact.title = core_str_from_cstr("Export calendar");
    if (kind == FROM_WORK_FACT_LIVE_ONLY_FOR_YOU) fill_live_base(&fact);
    else if (kind == FROM_WORK_FACT_PRIORITY_SET || kind >= FROM_WORK_FACT_DONE) fill_item_base(&fact);
    else fill_round_or_agent_base(&fact);
    return fact;
}

void from_work_kit_reset(from_work_kit_seen *seen) {
    memset(seen, 0, sizeof *seen);
    seen->out = (from_work_out){.bytes = seen->bytes, .cap = sizeof seen->bytes, .len = 999};
}

static bool is_plain(const notice_raise *raise) {
    return raise->text_seal == 0 && raise->words_seal == 0 && raise->text_person == 0;
}

static bool is_answered_elsewhere(const notice_raise *raise) {
    return raise->choices == 0 && raise->choices_bytes == 0 && raise->can_undo == 0 && raise->proposal == 0;
}

bool from_work_kit_raised_ok(from_work_result result, from_work_kit_seen *seen) {
    if (result != FROM_WORK_RAISED || seen->out.len < sizeof(notice_raise)) return false;
    if (evcat_layout(&notice_raise_entry, seen->bytes, seen->out.len) != EVCAT_VALID) return false;
    if (evcat_values(&notice_raise_entry, seen->bytes, seen->out.len) != EVCAT_VALID) return false;
    memcpy(&seen->raise, seen->bytes, sizeof seen->raise);
    if (!notice_raise_holds(&seen->raise)) return false;
    if (!is_plain(&seen->raise) || !is_answered_elsewhere(&seen->raise)) return false;
    ev_bytes tail = {.bytes = seen->bytes + sizeof(notice_raise), .len = seen->out.len - sizeof(notice_raise)};
    return notice_texts_read(&seen->raise, tail, &seen->texts);
}

bool from_work_kit_part_eq(ev_bytes part, const char *want) {
    size_t length = strlen(want);
    return part.len == length && memcmp(part.bytes, want, length) == 0;
}

bool from_work_kit_part_has(ev_bytes part, const char *needle) {
    size_t length = strlen(needle);
    if (length == 0) return true;
    if (length > part.len) return false;
    for (size_t offset = 0; offset + length <= part.len; offset++) {
        if (memcmp(part.bytes + offset, needle, length) == 0) return true;
    }
    return false;
}

static bool match_ci_at(const unsigned char *bytes, const char *needle, size_t length) {
    for (size_t index = 0; index < length; index++) {
        if (!same_ci_byte(bytes[index], (unsigned char)needle[index])) return false;
    }
    return true;
}

bool from_work_kit_part_has_ci(ev_bytes part, const char *needle) {
    size_t length = strlen(needle);
    if (length == 0) return true;
    if (length > part.len) return false;
    for (size_t offset = 0; offset + length <= part.len; offset++) {
        if (match_ci_at(part.bytes + offset, needle, length)) return true;
    }
    return false;
}

bool from_work_kit_subject_eq(const uint8_t subject[NOTICE_SUBJECT_BYTES], from_work_key key) {
    uint8_t expected[NOTICE_SUBJECT_BYTES];
    memset(expected, 0, sizeof expected);
    memcpy(expected, &key.seq, sizeof key.seq);
    memcpy(expected + 8, &key.cluster, sizeof key.cluster);
    memcpy(expected + 12, &key.epoch, sizeof key.epoch);
    return memcmp(subject, expected, sizeof expected) == 0;
}

bool from_work_kit_over_ok(const from_work_over_fact *fact, uint16_t want_kind) {
    static uint8_t buffer[sizeof(notice_over)];
    from_work_out out = {.bytes = buffer, .cap = sizeof buffer, .len = 999};
    if (from_work_over(fact, &out) != FROM_WORK_OVER || out.len != sizeof(notice_over)) return false;
    if (evcat_layout(&notice_over_entry, buffer, out.len) != EVCAT_VALID) return false;
    if (evcat_values(&notice_over_entry, buffer, out.len) != EVCAT_VALID) return false;
    notice_over over;
    memcpy(&over, buffer, sizeof over);
    if (over.kind != want_kind || over.source != fact->source) return false;
    if (over.source_system != fact->source_system || over.person != fact->person || over.how != fact->how) return false;
    return from_work_kit_subject_eq(over.subject, fact->key);
}

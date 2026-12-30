#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { ERASE_KEYS = 4, PHRASE_ROOM = 40, DAY_ROOM = 16 };

static const char *const erase_keys[ERASE_KEYS] = {"case", "profile", "reason", "confirm"};
static const cases_words_text_rule reason_rule = {
    .name = "reason", .missing = "reason is required: say why this is erased",
    .wrong = "reason must be 1 to 512 bytes of text; new line and tab are its only control characters", .least = 1,
    .most = CASES_REASON_TEXT_MAX, .long_text = true};
static const args_field confirm_field = {.name = "confirm", .wrong = "confirm must be the text the refusal asks for"};
static const char bans_text[] = "Nothing is erased yet. Bans that are active or still to come and would end with it: ";
static const char case_text[] = ". Tell the owner this and ask first; after a clear yes, call again with confirm: erase case ";
static const char profile_text[] =
    ". Texts that people typed, such as entries, actions and descriptions, stay and may still mention this person. "
    "Tell the owner this and ask first; after a clear yes, call again with confirm: erase profile ";
static const char gone_text[] =
    ". No tool shows it any more and this cannot be undone; the record stays in the event log and its backups, and "
    "copies of its files stay in the backups.";
static const char profile_gone_text[] =
    ". No tool shows it any more, but texts that people typed, such as entries, actions and descriptions, stay and may "
    "still mention this person. This cannot be undone; the record stays in the event log and its backups.";

static void pick_target(const cases_ask_run *run, cases_erased *event) {
    uint32_t case_id = 0;
    uint32_t profile = 0;
    case_id = cases_words_id(run->reader, "case", false);
    profile = cases_words_id(run->reader, "profile", false);
    if ((case_id == 0u) == (profile == 0u)) args_fail(run->reader, "give one of case and profile");
    event->target = case_id != 0u ? case_id : profile;
    event->target_kind = case_id != 0u ? CASES_TARGET_CASE : CASES_TARGET_PROFILE;
}

static void check_target(const cases_ask_run *run, const cases_erased *event) {
    house_case_ask ask = {.action = HOUSE_CASE_ERASE};
    const cases_file_profile *found = NULL;
    if (args_failing(run->reader)) return;
    if (event->target_kind == CASES_TARGET_CASE) {
        cases_ask_check_case(run, event->target, &ask);
        return;
    }
    run->seen->profile = event->target;
    cases_ask_profile(run, event->target, HOUSE_CASE_ERASE, &found);
}

static bool confirmed(const cases_ask_run *run, const cases_erased *event) {
    char room[PHRASE_ROOM];
    core_str_t given = {0};
    core_buf_t phrase;
    CORE_BUF_START(&phrase, room);
    core_buf_put_str(&phrase, core_str_from_cstr(event->target_kind == CASES_TARGET_CASE ? "erase case " : "erase profile "));
    core_buf_put_u64(&phrase, event->target);
    return args_string(run->reader, &confirm_field, &given) == ARGS_GIVEN && core_str_eq(given, core_buf_str(&phrase));
}

static cases_file_ending_bans bans_of(const cases_ask_run *run, const cases_erased *event) {
    cases_file_show_bans list = {.book = run->facts.book, .people = run->facts.people, .actions = run->facts.actions, .tonight = run->tonight};
    bool whole_case = event->target_kind == CASES_TARGET_CASE;
    return cases_file_show_ending_bans(&list, whole_case ? event->target : 0u, whole_case ? 0u : event->target);
}

static void put_bans(core_buf_t *text, const cases_file_ending_bans *bans) {
    char day[DAY_ROOM] = {0};
    if (bans->count == 0u) {
        core_buf_put_str(text, core_str_from_cstr("none"));
        return;
    }
    core_buf_put_u64(text, bans->count);
    core_buf_put_str(text, core_str_from_cstr(", the last until the night of "));
    core_buf_put_str(text, (core_str_t){day, eutime_day_to_text(bans->last, day, sizeof day)});
    core_buf_put_str(text, core_str_from_cstr(", included"));
}

static uint32_t files_of(const cases_ask_run *run, const cases_erased *event) {
    return event->target_kind == CASES_TARGET_CASE ? cases_media_case_files(run->facts.media, event->target) : 0u;
}

static void check_confirmed(const cases_ask_run *run, const cases_erased *event, const cases_file_ending_bans *bans) {
    core_buf_t *text = run->reader->text;
    if (args_failing(run->reader) || confirmed(run, event)) return;
    cases_ask_outcome(run, CASES_SEEN_INVALID);
    args_fail(run->reader, bans_text);
    put_bans(text, bans);
    core_buf_put_str(text, core_str_from_cstr(". Uploaded files that would go with it: "));
    core_buf_put_u64(text, files_of(run, event));
    core_buf_put_str(text, core_str_from_cstr(event->target_kind == CASES_TARGET_CASE ? case_text : profile_text));
    core_buf_put_u64(text, event->target);
    core_buf_put_str(text, core_str_from_cstr("; it cannot be undone."));
}

void cases_ask_erase(const cases_ask_run *run) {
    core_str_t reason = {0};
    cases_erased event = {.editor = run->caller.person};
    cases_ask_record record = {.kind = CASES_ERASED, .fixed = &event};
    cases_ask_note note = {.middle = ". Bans that ended with it: ", .last = ". Uploaded files that went with it: "};
    cases_file_ending_bans bans;
    cases_ask_known(run, erase_keys, ERASE_KEYS);
    pick_target(run, &event);
    reason = cases_words_text(run->reader, &reason_rule);
    check_target(run, &event);
    bans = bans_of(run, &event);
    check_confirmed(run, &event, &bans);
    event.reason_bytes = core_at_most_u16(reason.len, CASES_REASON_TEXT_MAX);
    record.parts[0] = reason;
    if (cases_ask_refused(run) || !cases_ask_emit(run, &record)) return;
    note.head = event.target_kind == CASES_TARGET_CASE ? "Erased case " : "Erased profile ";
    note.tail = event.target_kind == CASES_TARGET_CASE ? gone_text : profile_gone_text;
    note.third = files_of(run, &event);
    cases_ask_saved(run, &note, event.target, bans.count);
}

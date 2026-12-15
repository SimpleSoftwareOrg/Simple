#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { ERASE_KEYS = 4, PHRASE_ROOM = 40 };

static const char *const erase_keys[ERASE_KEYS] = {"case", "profile", "reason", "confirm"};
static const cases_words_text_rule reason_rule = {
    .name = "reason", .missing = "reason is required: say why this is erased",
    .wrong = "reason must be 1 to 512 bytes of text; new line and tab are its only control characters", .least = 1,
    .most = CASES_REASON_TEXT_MAX, .long_text = true};
static const args_field confirm_field = {.name = "confirm", .wrong = "confirm must be the text the refusal asks for"};
static const char case_text[] =
    "Nothing is erased yet. Ask the owner first; after a clear yes, call again with confirm: erase case ";
static const char profile_text[] =
    "Nothing is erased yet. Ask the owner first; after a clear yes, call again with confirm: erase profile ";
static const char gone_text[] =
    ". No tool shows it any more and this cannot be undone; the record stays in the event log and its backups.";

static void pick_target(const cases_ask_run *run, cases_erased *event) {
    uint32_t case_id = 0;
    uint32_t profile = 0;
    (void)cases_words_id(run->reader, "case", false, &case_id);
    (void)cases_words_id(run->reader, "profile", false, &profile);
    if ((case_id == 0u) == (profile == 0u)) args_fail(run->reader, "give one of case and profile");
    event->target = case_id != 0u ? case_id : profile;
    event->target_kind = case_id != 0u ? CASES_TARGET_CASE : CASES_TARGET_PROFILE;
}

static void check_target(const cases_ask_run *run, const cases_erased *event) {
    house_case_ask ask = {.action = HOUSE_CASE_ERASE};
    const cases_file_profile *found = NULL;
    if (args_failing(run->reader)) return;
    if (event->target_kind == CASES_TARGET_CASE) {
        (void)cases_ask_case(run, event->target, &ask);
        return;
    }
    run->seen->profile = event->target;
    (void)cases_ask_profile(run, event->target, HOUSE_CASE_ERASE, &found);
}

static bool confirmed(const cases_ask_run *run, const cases_erased *event) {
    char room[PHRASE_ROOM];
    core_str_t given = {0};
    core_buf_t phrase;
    core_buf_init(&phrase, room, sizeof room);
    core_buf_put_str(&phrase, core_str_from_cstr(event->target_kind == CASES_TARGET_CASE ? "erase case " : "erase profile "));
    core_buf_put_u64(&phrase, event->target);
    return args_string(run->reader, &confirm_field, &given) == ARGS_GIVEN && core_str_eq(given, core_buf_str(&phrase));
}

static void check_confirmed(const cases_ask_run *run, const cases_erased *event) {
    const char *head = event->target_kind == CASES_TARGET_CASE ? case_text : profile_text;
    if (args_failing(run->reader) || confirmed(run, event)) return;
    cases_ask_outcome(run, CASES_SEEN_INVALID);
    cases_ask_fail_number(run->reader, head, event->target, "; it cannot be undone.");
}

void cases_ask_erase(const cases_ask_run *run) {
    core_str_t reason = {0};
    cases_erased event = {.editor = run->caller.person};
    cases_ask_record record = {.kind = CASES_ERASED, .fixed = &event};
    cases_ask_note note = {.head = "Erased case ", .tail = gone_text};
    cases_ask_known(run, erase_keys, ERASE_KEYS);
    pick_target(run, &event);
    (void)cases_words_text(run->reader, &reason_rule, &reason);
    check_target(run, &event);
    check_confirmed(run, &event);
    event.reason_bytes = reason.len & UINT16_MAX;
    record.parts[0] = reason;
    if (event.target_kind == CASES_TARGET_PROFILE) note.head = "Erased profile ";
    if (cases_ask_refused(run) || !cases_ask_emit(run, &record)) return;
    cases_ask_saved(run, &note, event.target, 0);
}

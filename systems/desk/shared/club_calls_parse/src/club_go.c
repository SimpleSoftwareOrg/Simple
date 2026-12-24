#include "systems/desk/shared/club_calls_parse/club_go.h"

#include <string.h>

#include "lib/fmt/deskplan/names/desknames.h"
#include "lib/fmt/jpull/jpull.h"
#include "systems/desk/shared/club_calls_parse/src/club_calls_parse_internal.h"

enum { GO_FIELD_STATUS = 0, GO_FIELD_BEFORE = 1, GO_FIELD_ACCOUNT = 2, GO_FIELD_REASON = 3, GO_FIELD_HEX = 4, GO_FIELD_COUNT = 8, GO_FIELDS = 14 };
enum { GO_ONLY = 1, STOP_ONLY = 2, IN_BOTH = 3 };

typedef struct club_go_scan {
    club_go_answer *answer;
    uint32_t seen;
    uint8_t field;
} club_go_scan;

static const core_str_t field_names[GO_FIELDS] = {
    {"status", 6u}, {"before", 6u}, {"account", 7u}, {"reason", 6u}, {"job_id", 6u}, {"content_hash", 12u}, {"text_hash", 9u},
    {"playbook_hash", 13u}, {"lease_seq", 9u}, {"question", 8u}, {"lease_end_utc", 13u}, {"site_id", 7u}, {"flags", 5u}, {"code", 4u}};
static const uint8_t field_forms[GO_FIELDS] = {IN_BOTH, IN_BOTH, GO_ONLY, STOP_ONLY, IN_BOTH, GO_ONLY, GO_ONLY,
                                               GO_ONLY, IN_BOTH, IN_BOTH, GO_ONLY, GO_ONLY, GO_ONLY, STOP_ONLY};

static uint32_t club_go_fields_of(uint8_t form) {
    uint32_t fields = 0u;
    for (uint32_t field = 0u; field < GO_FIELDS; field++) {
        if ((field_forms[field] & form) != 0u) fields |= 1u << field;
    }
    return fields;
}

bool club_go_account_ok(core_str_t account) {
    size_t bad_at = 0u;
    return account.ptr != NULL && account.len <= CLUB_GO_ACCOUNT_MAX && desknames_valid(account, &bad_at);
}

static bool club_go_word(club_go_scan *scan, core_str_t word) {
    static const club_calls_key_row verdicts[] = {{"go", CLUB_GO_VERDICT_GO}, {"stop", CLUB_GO_VERDICT_STOP}};
    static const club_calls_key_row acts[] = {{"open", CLUB_GO_BEFORE_OPEN}, {"change", CLUB_GO_BEFORE_CHANGE},
                                              {"publish", CLUB_GO_BEFORE_PUBLISH}, {"lease", CLUB_GO_BEFORE_LEASE}};
    club_go_answer *answer = scan->answer;
    if (scan->field == GO_FIELD_STATUS) return (answer->verdict = club_calls_lookup_key(verdicts, 2u, word)) != 0u;
    if (scan->field == GO_FIELD_BEFORE) return (answer->before = club_calls_lookup_key(acts, 4u, word)) != 0u;
    if (scan->field == GO_FIELD_REASON) return word.len <= CLUB_GO_REASON_MAX;
    if (!club_go_account_ok(word)) return false;
    memcpy(answer->account, word.ptr, word.len);
    answer->account_bytes = club_calls_u8_of(club_calls_u32_of(word.len));
    return true;
}

static bool club_go_hex(club_go_scan *scan, core_str_t word) {
    club_go_answer *answer = scan->answer;
    uint8_t *const rooms[] = {answer->job_id, answer->content_hash, answer->text_hash, answer->playbook_hash};
    size_t width = scan->field == GO_FIELD_HEX ? CLUB_CALLS_ID_BYTES : CLUB_CALLS_HASH_BYTES;
    uint8_t *room = rooms[scan->field - GO_FIELD_HEX];
    return club_calls_hex_decode(word, room, width) && !club_calls_all_zero(room, width);
}

static bool club_go_count(club_go_scan *scan, core_str_t digits) {
    static const uint64_t most[] = {INT64_MAX, UINT32_MAX, INT64_MAX, UINT16_MAX, CLUB_CALLS_FLAG_MASK, CLUB_GO_CODE_MAX};
    club_go_answer *answer = scan->answer;
    uint64_t *const rooms[] = {&answer->lease_seq, &answer->question, &answer->lease_end_utc, &answer->site_id, &answer->flags, &answer->code};
    size_t row = (size_t)scan->field - GO_FIELD_COUNT;
    if (!club_calls_parse_u64(digits, rooms[row]) || *rooms[row] > most[row]) return false;
    return *rooms[row] != 0u || rooms[row] == &answer->flags;
}

static bool club_go_value(club_go_scan *scan, const jpull_tok_t *token) {
    if (scan->field >= GO_FIELD_COUNT) return token->kind == JP_NUMBER && club_go_count(scan, token->text);
    if (token->kind != JP_STRING) return false;
    return scan->field >= GO_FIELD_HEX ? club_go_hex(scan, token->text) : club_go_word(scan, token->text);
}

static bool club_go_key(club_go_scan *scan, core_str_t name) {
    for (uint8_t field = 0u; field < GO_FIELDS; field++) {
        if (name.len != field_names[field].len || memcmp(name.ptr, field_names[field].ptr, name.len) != 0) continue;
        scan->field = field;
        scan->seen |= 1u << field;
        return true;
    }
    return false;
}

static bool club_go_fields(jpull_t *parser, club_go_scan *scan) {
    jpull_tok_t token;
    for (;;) {
        jpull_kind_t kind = jpull_next(parser, &token);
        if (kind == JP_END_OBJ) return jpull_next(parser, &token) == JP_END;
        if (kind != JP_KEY || !club_go_key(scan, token.text)) return false;
        (void)jpull_next(parser, &token);
        if (!club_go_value(scan, &token)) return false;
    }
}

bool club_go_parse(const club_calls_inner_in *input, club_go_answer *answer) {
    static const jpull_schema_t schema = {field_names, GO_FIELDS};
    const jpull_limits_t limits = {1u, CLUB_GO_REASON_MAX, false};
    club_go_scan scan = {.answer = answer};
    jpull_t parser;
    memset(answer, 0, sizeof *answer);
    if (input->text.ptr == NULL || input->text.len == 0u || input->scratch == NULL) return false;
    bool read = jpull_init(&parser, input->scratch, input->scratch_cap, &limits) && jpull_feed(&parser, input->text, true) &&
                jpull_next(&parser, NULL) == JP_BEGIN_OBJ && jpull_schema(&parser, &schema) && club_go_fields(&parser, &scan);
    if (read && scan.seen == club_go_fields_of(answer->verdict == CLUB_GO_VERDICT_GO ? GO_ONLY : STOP_ONLY)) return true;
    memset(answer, 0, sizeof *answer);
    return false;
}

static bool club_go_same_account(const club_go_answer *answer, const club_go_answer *wanted) {
    return wanted->account_bytes != 0u && answer->account_bytes == wanted->account_bytes &&
           memcmp(answer->account, wanted->account, sizeof answer->account) == 0;
}

static uint8_t club_go_other_act(const club_go_answer *answer, const club_go_answer *wanted) {
    if (answer->question != wanted->question || answer->before != wanted->before) return CLUB_GO_OTHER_QUESTION;
    if (answer->lease_seq != wanted->lease_seq || memcmp(answer->job_id, wanted->job_id, sizeof answer->job_id) != 0) return CLUB_GO_OTHER_JOB;
    return CLUB_GO_SAME;
}

uint8_t club_go_differs(const club_go_answer *answer, const club_go_answer *wanted) {
    uint8_t other = club_go_other_act(answer, wanted);
    if (other != CLUB_GO_SAME || answer->verdict != CLUB_GO_VERDICT_GO) return other;
    if (memcmp(answer->content_hash, wanted->content_hash, sizeof answer->content_hash) != 0) return CLUB_GO_OTHER_CONTENT;
    if (memcmp(answer->text_hash, wanted->text_hash, sizeof answer->text_hash) != 0) return CLUB_GO_OTHER_TEXT;
    if (answer->site_id != wanted->site_id) return CLUB_GO_OTHER_SITE;
    if (memcmp(answer->playbook_hash, wanted->playbook_hash, sizeof answer->playbook_hash) != 0) return CLUB_GO_OTHER_PLAYBOOK;
    if (answer->flags != wanted->flags) return CLUB_GO_OTHER_FLAGS;
    return club_go_same_account(answer, wanted) ? CLUB_GO_SAME : CLUB_GO_OTHER_ACCOUNT;
}

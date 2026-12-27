#include <string.h>

#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

enum { RIGHTS_ROLE = 1, RIGHTS_YES = 2, RIGHTS_SETS = 4, RIGHTS_ACTIONS = 4, RIGHTS_WORD_BYTES = 16, RIGHTS_WORDS = 8 };

typedef struct rights_word {
    char word[RIGHTS_WORD_BYTES];
    uint8_t action;
} rights_word;

static const char *const RIGHTS_NAMES[RIGHTS_SETS] = {"", "the role of an editor", "the approver right", "the role of an editor and the approver right"};

static const rights_word RIGHTS_OF_WORDS[RIGHTS_WORDS] = {
    {"withdraw", POSTING_TOOL_WITHDRAW}, {"edit", POSTING_TOOL_EDIT}, {"reject", POSTING_TOOL_REJECT}, {"schedule", POSTING_TOOL_SCHEDULE},
    {"compose", POSTING_TOOL_EDIT}, {"approve", POSTING_TOOL_APPROVE}, {"resolve", POSTING_TOOL_RESOLVE}, {"clear", POSTING_TOOL_CLEAR}};

static uint8_t lacks_for(const posting_sheets_viewer *viewer, uint8_t action) {
    call_ticket ticket = {.caller = CALL_CALLER_PERSON};
    uint8_t why;
    if (viewer == NULL || viewer->access == NULL) return RIGHTS_ROLE | RIGHTS_YES;
    ticket.person = viewer->person;
    why = posting_ask_authorize(viewer->access, &ticket, action);
    if (why == POSTING_REASON_OK) return 0u;
    return why == POSTING_REASON_NOT_APPROVER ? RIGHTS_YES : RIGHTS_ROLE;
}

uint8_t posting_sheets_lacks_to_approve(const posting_sheets_viewer *viewer) {
    return lacks_for(viewer, POSTING_TOOL_APPROVE);
}

uint8_t posting_sheets_lacks_to_send_again(const posting_sheets_viewer *viewer) {
    static const uint8_t actions[RIGHTS_ACTIONS] = {POSTING_TOOL_WITHDRAW, POSTING_TOOL_EDIT, POSTING_TOOL_APPROVE, POSTING_TOOL_SCHEDULE};
    uint8_t lacks = 0u;
    for (uint32_t index = 0u; index < RIGHTS_ACTIONS; index++) lacks |= lacks_for(viewer, actions[index]);
    return lacks;
}

static bool is_name_sign(char sign) {
    const unsigned char code = (unsigned char)sign;
    return code == (unsigned char)'_' || (code >= (unsigned char)'a' && code <= (unsigned char)'z');
}

static bool names_action(core_str_t text, const char *word) {
    const size_t bytes = strlen(word);
    for (size_t pos = 0u; pos + bytes <= text.len; pos++) {
        if (memcmp(text.ptr + pos, word, bytes) != 0) continue;
        if (pos > 0u && is_name_sign(text.ptr[pos - 1u])) continue;
        if (pos + bytes == text.len || !is_name_sign(text.ptr[pos + bytes])) return true;
    }
    return false;
}

uint8_t posting_sheets_lacks_for_step(const posting_sheets_viewer *viewer, core_str_t step) {
    uint8_t lacks = 0u;
    for (uint32_t index = 0u; step.ptr != NULL && index < RIGHTS_WORDS; index++) {
        if (names_action(step, RIGHTS_OF_WORDS[index].word)) lacks |= lacks_for(viewer, RIGHTS_OF_WORDS[index].action);
    }
    return lacks;
}

core_str_t posting_sheets_without_refused_steps(const posting_sheets_viewer *viewer, core_str_t text) {
    size_t start = 0u;
    for (size_t pos = 0u; text.ptr != NULL && pos < text.len; pos++) {
        const bool ends = pos + 1u == text.len || (text.ptr[pos] == '.' && text.ptr[pos + 1u] == ' ');
        if (!ends) continue;
        if (posting_sheets_lacks_for_step(viewer, (core_str_t){text.ptr + start, pos + 1u - start}) != 0u) return (core_str_t){text.ptr, start};
        start = pos + 1u;
    }
    return text;
}

void posting_sheets_put_lacking(posting_view_buf *buf, const char *why, uint8_t lacks) {
    const char *name = RIGHTS_NAMES[lacks % RIGHTS_SETS];
    posting_view_buf_cstr(buf, why);
    posting_view_buf_cstr(buf, " you need ");
    posting_view_buf_cstr(buf, name);
    posting_view_buf_cstr(buf, " in posting. Tell Claude: \"Give me ");
    posting_view_buf_cstr(buf, name);
    posting_view_buf_cstr(buf, " in posting.\"");
}

void posting_sheets_put_no_yes(posting_view_buf *buf) {
    posting_view_buf_cstr(buf, "Read the text. You may read posts, but not approve them yet. To get that right, tell Claude: \"Give me ");
    posting_view_buf_cstr(buf, RIGHTS_NAMES[RIGHTS_YES]);
    posting_view_buf_cstr(buf, " in posting.\"");
}

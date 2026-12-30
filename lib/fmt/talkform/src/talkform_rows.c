#include "lib/base/core/parse.h"
#include "lib/fmt/talkform/src/talkform_internal.h"

enum { RECEIVER_LETTERS = 16 };

static const char small_letters[] = "abcdefghijklmnopqrstuvwxyz";

const char *const talkform_words[TALKFORM_FIELDS] = {
    [TALKFORM_NO_FIELD] = "",
    [TALKFORM_KIND] = "kind",
    [TALKFORM_WHERE] = "where",
    [TALKFORM_NAME] = "name",
    [TALKFORM_OLD] = "old",
    [TALKFORM_NEW] = "new",
    [TALKFORM_WHAT] = "what",
    [TALKFORM_HOW] = "how",
    [TALKFORM_CHOICE] = "choice",
    [TALKFORM_DEFAULT] = "default",
    [TALKFORM_MINUTES] = "minutes",
    [TALKFORM_UNDO] = "undo",
    [TALKFORM_ASKED] = "question",
    [TALKFORM_DONE] = "done",
    [TALKFORM_OPEN] = "open",
    [TALKFORM_FAILED] = "failed",
};

const char *const talkform_kind_words[TALKFORM_KINDS] = {
    [TALKFORM_NO_KIND] = "",
    [TALKFORM_INTERFACE] = "interface",
    [TALKFORM_FINDING] = "finding",
    [TALKFORM_QUESTION] = "question",
    [TALKFORM_ANSWER] = "answer",
    [TALKFORM_HANDOVER] = "handover",
};

const talkform_slot talkform_slots[TALKFORM_KINDS][TALKFORM_SLOTS] = {
    [TALKFORM_NO_KIND] = {{TALKFORM_KIND, 1, 1}},
    [TALKFORM_INTERFACE] = {{TALKFORM_WHERE, 1, 1}, {TALKFORM_NAME, 1, 1}, {TALKFORM_OLD, 1, 1}, {TALKFORM_NEW, 1, 1}},
    [TALKFORM_FINDING] = {{TALKFORM_WHAT, 1, 1}, {TALKFORM_WHERE, 1, 1}, {TALKFORM_HOW, 1, 1}},
    [TALKFORM_QUESTION] = {{TALKFORM_WHAT, 1, 1},
                           {TALKFORM_CHOICE, TALKFORM_CHOICES_LEAST, TALKFORM_CHOICES_MOST},
                           {TALKFORM_DEFAULT, 1, 1},
                           {TALKFORM_MINUTES, 1, 1},
                           {TALKFORM_UNDO, 1, 1}},
    [TALKFORM_ANSWER] = {{TALKFORM_ASKED, 1, 1}, {TALKFORM_CHOICE, 0, 1}},
    [TALKFORM_HANDOVER] = {{TALKFORM_DONE, 1, 1}, {TALKFORM_OPEN, 1, 1}, {TALKFORM_FAILED, 1, 1}},
};

bool talkform_same(core_str_t text, const char *word) {
    return core_str_eq(text, core_str_from_cstr(word));
}

const char *talkform_field_word(talkform_field field) {
    return field > TALKFORM_NO_FIELD && field < TALKFORM_FIELDS ? talkform_words[field] : "";
}

bool talkform_is_receiver(core_str_t name) {
    static const char *const receivers[] = {"to",         "cc",     "bcc",    "for",   "receiver", "receivers", "recipient",
                                            "recipients", "sendto", "sentto", "agent", "run",      "person"};
    char letters[RECEIVER_LETTERS];
    size_t count = 0;
    for (size_t place = 0; place < name.len && count < sizeof letters; place++) {
        letters[count] = core_ascii_lower(name.ptr[place]);
        if (core_str_find(core_str_from_cstr(small_letters), (core_str_t){letters + count, 1}) != CORE_NPOS) count++;
    }
    for (size_t place = 0; place < sizeof receivers / sizeof receivers[0]; place++) {
        if (talkform_same((core_str_t){letters, count}, receivers[place])) return true;
    }
    return false;
}

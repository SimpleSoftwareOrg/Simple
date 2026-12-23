#include "systems/posting/editorial/draft_form/tests/draft_form_check.h"

#include <string.h>

void draft_form_kit_text_is(ctest_t *test, const char *expected) {
    static char written[EDITORIAL_TEXT_MAX + 1u];
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_READY);
    memcpy(written, draft_form_kit_now.room.text, draft_form_kit_now.draft.text_bytes);
    written[draft_form_kit_now.draft.text_bytes] = '\0';
    CHECK_EQ_STR(test, written, expected);
    CHECK_EQ_U64(test, draft_form_kit_now.draft.text_bytes, strlen(expected));
}

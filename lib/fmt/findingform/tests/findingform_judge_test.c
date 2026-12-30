#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/findingform/tests/findingformkit.h"

static findingformkit_text text;
static findingform form;
static findingform seen;
static findingform_refusal refusal;
static findingform_change change;

static void read_sample(ctest_t *test, findingform_verdict verdict) {
    findingformkit_sample(&form);
    form.verdict = verdict;
    form.count = verdict == FINDINGFORM_APPROVE ? 0u : 1u;
    CHECK(test, findingform_read(findingformkit_write(&text, &form), &seen, &refusal));
}

static void t_approve_and_repair_match(ctest_t *test) {
    findingformkit_change(&change);
    read_sample(test, FINDINGFORM_APPROVE);
    CHECK_EQ_U64(test, findingform_judge(&seen, &change), FINDINGFORM_APPROVED);
    read_sample(test, FINDINGFORM_REPAIR);
    CHECK_EQ_U64(test, findingform_judge(&seen, &change), FINDINGFORM_MUST_REPAIR);
}

static void t_one_changed_byte_is_other_change(ctest_t *test) {
    read_sample(test, FINDINGFORM_APPROVE);
    findingformkit_change(&change);
    change.base[0] ^= 1u;
    CHECK_EQ_U64(test, findingform_judge(&seen, &change), FINDINGFORM_OTHER_CHANGE);
    findingformkit_change(&change);
    change.base[FINDINGFORM_BASE_BYTES - 1u] ^= 1u;
    CHECK_EQ_U64(test, findingform_judge(&seen, &change), FINDINGFORM_OTHER_CHANGE);
    findingformkit_change(&change);
    change.patch[0] ^= 1u;
    CHECK_EQ_U64(test, findingform_judge(&seen, &change), FINDINGFORM_OTHER_CHANGE);
    findingformkit_change(&change);
    change.patch[FINDINGFORM_PATCH_BYTES - 1u] ^= 1u;
    CHECK_EQ_U64(test, findingform_judge(&seen, &change), FINDINGFORM_OTHER_CHANGE);
}

static void t_zero_and_unread_forms_did_not_say(ctest_t *test) {
    static const findingform zero_form;
    static const findingform_change zero_change;
    CHECK_EQ_U64(test, findingform_judge(&zero_form, &zero_change), FINDINGFORM_DID_NOT_SAY);
    findingformkit_sample(&form);
    form.verdict = FINDINGFORM_APPROVE;
    form.count = 0u;
    form.whole = false;
    findingformkit_change(&change);
    CHECK_EQ_U64(test, findingform_judge(&form, &change), FINDINGFORM_DID_NOT_SAY);
}

static void t_judge_checks_whole_then_change_then_verdict(ctest_t *test) {
    findingformkit_sample(&form);
    form.whole = false;
    form.verdict = FINDINGFORM_APPROVE;
    form.count = 0u;
    findingformkit_change(&change);
    change.base[0] ^= 1u;
    CHECK_EQ_U64(test, findingform_judge(&form, &change), FINDINGFORM_DID_NOT_SAY);
    form.whole = true;
    form.verdict = FINDINGFORM_NOT_SAID;
    CHECK_EQ_U64(test, findingform_judge(&form, &change), FINDINGFORM_OTHER_CHANGE);
    findingformkit_change(&change);
    CHECK_EQ_U64(test, findingform_judge(&form, &change), FINDINGFORM_DID_NOT_SAY);
}

CTEST_SUITE("findingform_judge", {"approve_and_repair_match", t_approve_and_repair_match},
            {"one_changed_byte_is_other_change", t_one_changed_byte_is_other_change},
            {"zero_and_unread_forms_did_not_say", t_zero_and_unread_forms_did_not_say},
            {"judge_checks_whole_then_change_then_verdict", t_judge_checks_whole_then_change_then_verdict})

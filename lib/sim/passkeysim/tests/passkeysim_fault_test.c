#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/passkeysim/passkeysim.h"
#include "lib/sim/passkeysim/tests/passkeysim_kit.h"

typedef struct story {
    passkeysim sim;
    passkeysim_answer made;
    passkeysim_answer asked;
    passkeysim_answer after;
    passkeysim_code code;
} story;

typedef struct order {
    passkeysim_kind kind;
    passkeysim_fault fault;
    bool new_key;
} order;

static story good;
static story bad;

static const uint32_t changes[PASSKEYSIM_FAULTS] = {
    [PASSKEYSIM_OTHER_ORIGIN] = PASSKEYSIM_KIT_ORIGIN,       [PASSKEYSIM_OTHER_ADDRESS] = PASSKEYSIM_KIT_ADDRESS,
    [PASSKEYSIM_NOT_VERIFIED] = PASSKEYSIM_KIT_VERIFIED,     [PASSKEYSIM_COUNTER_STILL] = PASSKEYSIM_KIT_COUNTER,
    [PASSKEYSIM_WRONG_BACKUP] = PASSKEYSIM_KIT_BACKUP,       [PASSKEYSIM_OLD_CHALLENGE] = PASSKEYSIM_KIT_CHALLENGE,
    [PASSKEYSIM_FOREIGN_FRAME] = PASSKEYSIM_KIT_FRAME};

static void play(ctest_t *t, story *told, order wanted) {
    passkeysim_request first = passkeysim_kit_request(1, PASSKEYSIM_NO_FAULT);
    passkeysim_request second = passkeysim_kit_request(2, wanted.fault);
    passkeysim_request third = passkeysim_kit_request(3, PASSKEYSIM_NO_FAULT);
    size_t device = 0;
    passkeysim_init(&told->sim, 11);
    CHECK_EQ_I64(t, passkeysim_add(&told->sim, wanted.kind, &device), PASSKEYSIM_OK);
    CHECK_EQ_I64(t, passkeysim_make(&told->sim, device, &first, &told->made), PASSKEYSIM_OK);
    told->code = wanted.new_key ? passkeysim_make(&told->sim, device, &second, &told->asked)
                                : passkeysim_touch(&told->sim, device, &second, &told->asked);
    third.id = told->made.id;
    CHECK_EQ_I64(t, passkeysim_touch(&told->sim, device, &third, &told->after), PASSKEYSIM_OK);
}

static bool shows(order wanted) {
    if (wanted.fault == PASSKEYSIM_COUNTER_STILL) {
        return wanted.kind == PASSKEYSIM_SINGLE && !wanted.new_key;
    }
    return wanted.fault != PASSKEYSIM_SIGNATURE_BIT || !wanted.new_key;
}

static void check_fault(ctest_t *t, order wanted) {
    play(t, &good, (order){wanted.kind, PASSKEYSIM_NO_FAULT, wanted.new_key});
    play(t, &bad, wanted);
    if (!shows(wanted)) {
        CHECK_EQ_I64(t, bad.code, PASSKEYSIM_E_FAULT);
        return;
    }
    CHECK_EQ_I64(t, bad.code, PASSKEYSIM_OK);
    CHECK_EQ_U64(t, passkeysim_kit_differences(&good.asked, &bad.asked), changes[wanted.fault]);
    if (!wanted.new_key) {
        CHECK(t, passkeysim_kit_signature_good(&good.made, &good.asked));
        CHECK(t, passkeysim_kit_signature_good(&bad.made, &bad.asked) == (wanted.fault != PASSKEYSIM_SIGNATURE_BIT));
    }
}

static void t_each_fault_changes_one_thing(ctest_t *t) {
    for (passkeysim_fault fault = PASSKEYSIM_OTHER_ORIGIN; fault < PASSKEYSIM_NO_ANSWER; fault++) {
        check_fault(t, (order){PASSKEYSIM_SYNCED, fault, false});
        check_fault(t, (order){PASSKEYSIM_SINGLE, fault, false});
        check_fault(t, (order){PASSKEYSIM_SYNCED, fault, true});
        check_fault(t, (order){PASSKEYSIM_SINGLE, fault, true});
    }
}

static void t_one_bit_of_the_signature_is_one_bit(ctest_t *t) {
    uint32_t bits = 0;
    play(t, &good, (order){PASSKEYSIM_SINGLE, PASSKEYSIM_NO_FAULT, false});
    play(t, &bad, (order){PASSKEYSIM_SINGLE, PASSKEYSIM_SIGNATURE_BIT, false});
    CHECK_EQ_U64(t, good.asked.signature_size, bad.asked.signature_size);
    for (size_t at = 0; at < sizeof good.asked.signature; at++) {
        bits += (uint32_t)__builtin_popcount((uint32_t)good.asked.signature[at] ^ bad.asked.signature[at]);
    }
    CHECK_EQ_U64(t, bits, 1);
}

static void t_the_old_challenge_is_the_one_before(ctest_t *t) {
    play(t, &good, (order){PASSKEYSIM_SYNCED, PASSKEYSIM_NO_FAULT, false});
    play(t, &bad, (order){PASSKEYSIM_SYNCED, PASSKEYSIM_OLD_CHALLENGE, false});
    CHECK_EQ_U64(t, passkeysim_kit_differences(&good.made, &bad.asked) & PASSKEYSIM_KIT_CHALLENGE, 0);
}

static void t_wrong_backup_flags_never_fit_together(ctest_t *t) {
    for (passkeysim_kind kind = PASSKEYSIM_SYNCED; kind <= PASSKEYSIM_SINGLE; kind++) {
        play(t, &bad, (order){kind, PASSKEYSIM_WRONG_BACKUP, false});
        CHECK_EQ_U64(t, bad.asked.device[32] & PASSKEYDATA_MAY_BACK_UP, 0);
        CHECK_EQ_U64(t, bad.asked.device[32] & PASSKEYDATA_BACKED_UP, PASSKEYDATA_BACKED_UP);
    }
}

static void t_no_answer_gives_nothing_and_the_next_one_is_good(ctest_t *t) {
    static const passkeysim_answer nothing;
    play(t, &bad, (order){PASSKEYSIM_SINGLE, PASSKEYSIM_NO_ANSWER, false});
    CHECK_EQ_I64(t, bad.code, PASSKEYSIM_SILENT);
    CHECK_EQ_MEM(t, &bad.asked, sizeof bad.asked, &nothing, sizeof nothing);
    CHECK(t, passkeysim_kit_signature_good(&bad.made, &bad.after));
    play(t, &good, (order){PASSKEYSIM_SINGLE, PASSKEYSIM_NO_FAULT, false});
    CHECK_EQ_U64(t, passkeysim_kit_differences(&good.after, &bad.after), PASSKEYSIM_KIT_COUNTER);
}

static void t_a_first_request_has_no_old_challenge(ctest_t *t) {
    passkeysim_request request = passkeysim_kit_request(1, PASSKEYSIM_OLD_CHALLENGE);
    size_t device = 0;
    passkeysim_init(&bad.sim, 11);
    CHECK_EQ_I64(t, passkeysim_add(&bad.sim, PASSKEYSIM_SINGLE, &device), PASSKEYSIM_OK);
    CHECK_EQ_I64(t, passkeysim_make(&bad.sim, device, &request, &bad.made), PASSKEYSIM_E_FAULT);
    request.fault = PASSKEYSIM_NO_FAULT;
    CHECK_EQ_I64(t, passkeysim_make(&bad.sim, device, &request, &bad.made), PASSKEYSIM_OK);
    request.fault = PASSKEYSIM_OLD_CHALLENGE;
    CHECK_EQ_I64(t, passkeysim_touch(&bad.sim, device, &request, &bad.asked), PASSKEYSIM_E_FAULT);
}

CTEST_SUITE("passkeysim_fault", {"each_fault_changes_one_thing", t_each_fault_changes_one_thing},
            {"one_bit_of_the_signature_is_one_bit", t_one_bit_of_the_signature_is_one_bit},
            {"the_old_challenge_is_the_one_before", t_the_old_challenge_is_the_one_before},
            {"wrong_backup_flags_never_fit_together", t_wrong_backup_flags_never_fit_together},
            {"no_answer_gives_nothing_and_the_next_one_is_good", t_no_answer_gives_nothing_and_the_next_one_is_good},
            {"a_first_request_has_no_old_challenge", t_a_first_request_has_no_old_challenge})

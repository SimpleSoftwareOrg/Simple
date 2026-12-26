#include "ctest/ctest.h"
#include "lib/edge/passkeycheck/passkeycheck.h"
#include "lib/sim/passkeysim/passkeysim.h"

static passkeysim phone;
static passkeysim_answer sent;

static passkeycheck_answer sent_answer(void) {
    return (passkeycheck_answer){.client = {sent.client, sent.client_size},
                                 .device = {sent.device, sent.device_size},
                                 .signature = {sent.signature, sent.signature_size}};
}

static void a_phone_passes(ctest_t *test, passkeysim_kind kind) {
    static passkeycheck_work work;
    static const uint8_t challenge[PASSKEYCHECK_CHALLENGE_BYTES] = {7, 1, 2};
    const core_str_t address = core_str_from_cstr("door.example");
    const core_str_t origin = core_str_from_cstr("https://door.example");
    const passkeysim_request request = {
        .address = address, .origin = origin, .challenge = challenge, .challenge_size = sizeof challenge};
    passkeycheck_passkey stored;
    passkeycheck_used used = {0};
    passkeycheck_question question = {address, origin, challenge, &stored};
    passkeycheck_answer answer;
    size_t device = 0;
    passkeysim_init(&phone, 5);
    CHECK_EQ_I64(test, passkeysim_add(&phone, kind, &device), PASSKEYSIM_OK);
    CHECK_EQ_I64(test, passkeysim_make(&phone, device, &request, &sent), PASSKEYSIM_OK);
    answer = sent_answer();
    CHECK_EQ_I64(test, passkeycheck_new(&question, &answer, &work, &stored), PASSKEYCHECK_OK);
    CHECK_EQ_MEM(test, stored.key_id, stored.id_size, sent.id, sizeof sent.id);
    for (uint32_t round = 0; round < 3; round++) {
        CHECK_EQ_I64(test, passkeysim_touch(&phone, device, &request, &sent), PASSKEYSIM_OK);
        answer = sent_answer();
        CHECK_EQ_I64(test, passkeycheck_touch(&question, &answer, &work, &used), PASSKEYCHECK_OK);
        CHECK_EQ_U64(test, used.counter, kind == PASSKEYSIM_SYNCED ? 0 : round + 2);
        stored.counter = used.counter;
    }
}

static void t_the_pretend_phones_pass(ctest_t *test) {
    a_phone_passes(test, PASSKEYSIM_SYNCED);
    a_phone_passes(test, PASSKEYSIM_SINGLE);
}

CTEST_SUITE("passkeycheck_phone", {"the_pretend_phones_pass", t_the_pretend_phones_pass})

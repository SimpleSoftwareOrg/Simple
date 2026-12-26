#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/passkeysim/passkeysim.h"
#include "lib/sim/passkeysim/tests/passkeysim_kit.h"

static passkeysim sim;
static passkeysim_answer made;
static passkeysim_answer touched;

static size_t start(ctest_t *t, passkeysim_kind kind) {
    passkeysim_request request = passkeysim_kit_request(1, PASSKEYSIM_NO_FAULT);
    size_t device = 99;
    passkeysim_init(&sim, 7);
    CHECK_EQ_I64(t, passkeysim_add(&sim, kind, &device), PASSKEYSIM_OK);
    CHECK_EQ_I64(t, passkeysim_make(&sim, device, &request, &made), PASSKEYSIM_OK);
    return device;
}

static passkeysim_code touch(size_t device, uint8_t first_byte, passkeysim_fault fault) {
    passkeysim_request request = passkeysim_kit_request(first_byte, fault);
    return passkeysim_touch(&sim, device, &request, &touched);
}

static uint32_t counter_of(const passkeysim_answer *answer) {
    passkeydata_device device;
    return passkeydata_device_read(answer->device, answer->device_size, &device) == PASSKEYDATA_OK ? device.counter
                                                                                                   : UINT32_MAX;
}

static void run(ctest_t *t, uint64_t seed, passkeysim_answer answers[4]) {
    size_t devices[2];
    passkeysim_request request = passkeysim_kit_request(1, PASSKEYSIM_NO_FAULT);
    passkeysim_init(&sim, seed);
    for (size_t at = 0; at < 2; at++) {
        CHECK_EQ_I64(t, passkeysim_add(&sim, at == 0 ? PASSKEYSIM_SYNCED : PASSKEYSIM_SINGLE, &devices[at]),
                     PASSKEYSIM_OK);
        CHECK_EQ_I64(t, passkeysim_make(&sim, devices[at], &request, &answers[at]), PASSKEYSIM_OK);
        CHECK_EQ_I64(t, passkeysim_touch(&sim, devices[at], &request, &answers[at + 2]), PASSKEYSIM_OK);
    }
}

static void t_the_same_seed_gives_the_same_bytes(ctest_t *t) {
    static passkeysim_answer first[4];
    static passkeysim_answer second[4];
    static passkeysim_answer other[4];
    run(t, 7, first);
    run(t, 7, second);
    run(t, 8, other);
    CHECK_EQ_MEM(t, first, sizeof first, second, sizeof second);
    CHECK(t, memcmp(first[0].id, other[0].id, sizeof other[0].id) != 0);
    CHECK(t, memcmp(first[0].id, first[1].id, sizeof other[0].id) != 0);
    CHECK(t, memcmp(first[2].signature, other[2].signature, sizeof other[2].signature) != 0);
}

static void t_what_the_device_signs_is_a_good_signature(ctest_t *t) {
    for (uint8_t round = 0; round < 40; round++) {
        size_t device = start(t, round % 2 == 0 ? PASSKEYSIM_SYNCED : PASSKEYSIM_SINGLE);
        CHECK_EQ_I64(t, touch(device, round, PASSKEYSIM_NO_FAULT), PASSKEYSIM_OK);
        CHECK(t, passkeysim_kit_signature_good(&made, &touched));
        CHECK_EQ_MEM(t, made.id, sizeof made.id, touched.id, sizeof touched.id);
        CHECK_EQ_U64(t, made.signature_size, 0);
        touched.client[touched.client_size - 2] ^= 1;
        CHECK(t, !passkeysim_kit_signature_good(&made, &touched));
    }
}

static void t_the_counter_goes_up_only_on_a_single_device(ctest_t *t) {
    size_t device = start(t, PASSKEYSIM_SINGLE);
    CHECK_EQ_U64(t, counter_of(&made), 1);
    CHECK_EQ_I64(t, touch(device, 2, PASSKEYSIM_NO_FAULT), PASSKEYSIM_OK);
    CHECK_EQ_U64(t, counter_of(&touched), 2);
    CHECK_EQ_I64(t, touch(device, 3, PASSKEYSIM_COUNTER_STILL), PASSKEYSIM_OK);
    CHECK_EQ_U64(t, counter_of(&touched), 2);
    CHECK_EQ_I64(t, touch(device, 4, PASSKEYSIM_NO_FAULT), PASSKEYSIM_OK);
    CHECK_EQ_U64(t, counter_of(&touched), 3);
    device = start(t, PASSKEYSIM_SYNCED);
    CHECK_EQ_U64(t, counter_of(&made), 0);
    CHECK_EQ_I64(t, touch(device, 2, PASSKEYSIM_NO_FAULT), PASSKEYSIM_OK);
    CHECK_EQ_U64(t, counter_of(&touched), 0);
}

static void t_sixteen_devices_with_eight_keys_each(ctest_t *t) {
    passkeysim_request request = passkeysim_kit_request(1, PASSKEYSIM_NO_FAULT);
    size_t device = 0;
    passkeysim_init(&sim, 9);
    for (size_t at = 0; at < PASSKEYSIM_DEVICES; at++) {
        CHECK_EQ_I64(t, passkeysim_add(&sim, PASSKEYSIM_SINGLE, &device), PASSKEYSIM_OK);
        CHECK_EQ_U64(t, device, at);
    }
    CHECK_EQ_I64(t, passkeysim_add(&sim, PASSKEYSIM_SINGLE, &device), PASSKEYSIM_E_FULL);
    for (size_t at = 0; at < PASSKEYSIM_KEYS; at++) {
        CHECK_EQ_I64(t, passkeysim_make(&sim, 15, &request, &made), PASSKEYSIM_OK);
    }
    CHECK_EQ_I64(t, passkeysim_make(&sim, 15, &request, &made), PASSKEYSIM_E_FULL);
    CHECK_EQ_I64(t, passkeysim_make(&sim, 16, &request, &made), PASSKEYSIM_E_ARG);
}

static void t_the_newest_key_of_the_address_answers_or_the_one_asked_for(ctest_t *t) {
    static passkeysim_answer newer;
    size_t device = start(t, PASSKEYSIM_SYNCED);
    passkeysim_request request = passkeysim_kit_request(2, PASSKEYSIM_NO_FAULT);
    CHECK_EQ_I64(t, passkeysim_make(&sim, device, &request, &newer), PASSKEYSIM_OK);
    CHECK_EQ_I64(t, passkeysim_touch(&sim, device, &request, &touched), PASSKEYSIM_OK);
    CHECK(t, passkeysim_kit_signature_good(&newer, &touched));
    request.id = made.id;
    CHECK_EQ_I64(t, passkeysim_touch(&sim, device, &request, &touched), PASSKEYSIM_OK);
    CHECK(t, passkeysim_kit_signature_good(&made, &touched));
    request.address = core_str_from_cstr("gate.example");
    CHECK_EQ_I64(t, passkeysim_touch(&sim, device, &request, &touched), PASSKEYSIM_E_NO_KEY);
}

static void t_a_request_without_all_its_parts_is_refused(ctest_t *t) {
    size_t device = start(t, PASSKEYSIM_SYNCED);
    passkeysim_request request = passkeysim_kit_request(2, PASSKEYSIM_FAULTS);
    CHECK_EQ_I64(t, passkeysim_touch(&sim, device, &request, &touched), PASSKEYSIM_E_ARG);
    request = passkeysim_kit_request(2, PASSKEYSIM_NO_FAULT);
    request.challenge_size = PASSKEYSIM_CHALLENGE_MAX + 1;
    CHECK_EQ_I64(t, passkeysim_touch(&sim, device, &request, &touched), PASSKEYSIM_E_ARG);
    request.challenge_size = 0;
    CHECK_EQ_I64(t, passkeysim_touch(&sim, device, &request, &touched), PASSKEYSIM_E_ARG);
    request = passkeysim_kit_request(2, PASSKEYSIM_NO_FAULT);
    request.origin.len = 0;
    CHECK_EQ_I64(t, passkeysim_touch(&sim, device, &request, &touched), PASSKEYSIM_E_ARG);
}

CTEST_SUITE("passkeysim", {"the_same_seed_gives_the_same_bytes", t_the_same_seed_gives_the_same_bytes},
            {"what_the_device_signs_is_a_good_signature", t_what_the_device_signs_is_a_good_signature},
            {"the_counter_goes_up_only_on_a_single_device", t_the_counter_goes_up_only_on_a_single_device},
            {"sixteen_devices_with_eight_keys_each", t_sixteen_devices_with_eight_keys_each},
            {"the_newest_key_of_the_address_answers_or_the_one_asked_for",
             t_the_newest_key_of_the_address_answers_or_the_one_asked_for},
            {"a_request_without_all_its_parts_is_refused", t_a_request_without_all_its_parts_is_refused})

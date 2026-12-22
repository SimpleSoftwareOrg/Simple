#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/run_rules/run_rules.h"

static work_step run_rules_pack_test_steps[64];
static uint8_t run_rules_pack_test_mods[64];
static unsigned char run_rules_pack_test_buffer[7728];
static unsigned char run_rules_pack_test_mod_buffer[104];

static const unsigned char run_rules_pack_test_target[32] = {
    0x21u, 0x22u, 0x23u, 0x24u, 0x25u, 0x26u, 0x27u, 0x28u,
    0x29u, 0x2au, 0x2bu, 0x2cu, 0x2du, 0x2eu, 0x2fu, 0x30u,
    0x31u, 0x32u, 0x33u, 0x34u, 0x35u, 0x36u, 0x37u, 0x38u,
    0x39u, 0x3au, 0x3bu, 0x3cu, 0x3du, 0x3eu, 0x3fu, 0x40u
};

static const unsigned char run_rules_pack_test_text_ref[32] = {
    0x41u, 0x42u, 0x43u, 0x44u, 0x45u, 0x46u, 0x47u, 0x48u,
    0x49u, 0x4au, 0x4bu, 0x4cu, 0x4du, 0x4eu, 0x4fu, 0x50u,
    0x51u, 0x52u, 0x53u, 0x54u, 0x55u, 0x56u, 0x57u, 0x58u,
    0x59u, 0x5au, 0x5bu, 0x5cu, 0x5du, 0x5eu, 0x5fu, 0x60u
};

static const unsigned char run_rules_pack_test_landmark[32] = {
    0x61u, 0x62u, 0x63u, 0x64u, 0x65u, 0x66u, 0x67u, 0x68u,
    0x69u, 0x6au, 0x6bu, 0x6cu, 0x6du, 0x6eu, 0x6fu, 0x70u,
    0x71u, 0x72u, 0x73u, 0x74u, 0x75u, 0x76u, 0x77u, 0x78u,
    0x79u, 0x7au, 0x7bu, 0x7cu, 0x7du, 0x7eu, 0x7fu, 0x80u
};

static const unsigned char run_rules_pack_test_expected_step[168] = {
    0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u,
    0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u,
    0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u,
    0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u,
    0x44u, 0x33u, 0x22u, 0x11u, 0x88u, 0x77u, 0x66u, 0x55u,
    0x01u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u,
    0x04u, 0x03u, 0x02u, 0x01u, 0x08u, 0x07u, 0x06u, 0x05u,
    0x0cu, 0x0bu, 0x0au, 0x09u, 0x10u, 0x0fu, 0x0eu, 0x0du,
    0x12u, 0x11u, 0x01u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u,
    0x21u, 0x22u, 0x23u, 0x24u, 0x25u, 0x26u, 0x27u, 0x28u,
    0x29u, 0x2au, 0x2bu, 0x2cu, 0x2du, 0x2eu, 0x2fu, 0x30u,
    0x31u, 0x32u, 0x33u, 0x34u, 0x35u, 0x36u, 0x37u, 0x38u,
    0x39u, 0x3au, 0x3bu, 0x3cu, 0x3du, 0x3eu, 0x3fu, 0x40u,
    0x41u, 0x42u, 0x43u, 0x44u, 0x45u, 0x46u, 0x47u, 0x48u,
    0x49u, 0x4au, 0x4bu, 0x4cu, 0x4du, 0x4eu, 0x4fu, 0x50u,
    0x51u, 0x52u, 0x53u, 0x54u, 0x55u, 0x56u, 0x57u, 0x58u,
    0x59u, 0x5au, 0x5bu, 0x5cu, 0x5du, 0x5eu, 0x5fu, 0x60u,
    0x61u, 0x62u, 0x63u, 0x64u, 0x65u, 0x66u, 0x67u, 0x68u,
    0x69u, 0x6au, 0x6bu, 0x6cu, 0x6du, 0x6eu, 0x6fu, 0x70u,
    0x71u, 0x72u, 0x73u, 0x74u, 0x75u, 0x76u, 0x77u, 0x78u,
    0x79u, 0x7au, 0x7bu, 0x7cu, 0x7du, 0x7eu, 0x7fu, 0x80u
};

static const unsigned char run_rules_pack_test_expected_mods[42] = {
    0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u,
    0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u,
    0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u,
    0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u, 0xa1u,
    0x02u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u,
    0x01u, 0x00u
};

static void run_rules_test_pack_header(work_playbook_loaded *header, uint16_t count) {
    memset(header, 0, sizeof *header);
    memset(header->playbook_hash, 0xa1u, sizeof header->playbook_hash);
    header->wait_budget_ticks = 0x11223344u;
    header->step_cap = 0x55667788u;
    header->step_count = count;
    header->gate_step = count == 0u ? 0u : (uint16_t)(count - 1u);
}

static void run_rules_test_pack_steps(work_step *steps, uint16_t count) {
    for (uint16_t index = 0u; index < count; index++) {
        memset(&steps[index], 0, sizeof steps[index]);
        steps[index].kind = WORK_STEP_MOVE;
        steps[index].pos_x = index;
    }
}

static void run_rules_test_pack_steps_key_tab(work_step *steps, uint16_t count) {
    for (uint16_t index = 0u; index < count; index++) {
        memset(&steps[index], 0, sizeof steps[index]);
        steps[index].kind = WORK_STEP_KEY;
        steps[index].key_code = RUN_RULES_KEY_TAB;
    }
}

static void t_run_rules_pack_playbook_pins_one_step_bytes(ctest_t *test) {
    work_playbook_loaded header;
    work_playbook_loaded unpacked_header;
    work_step step = {0};
    work_step unpacked_step;
    uint32_t packed;
    run_rules_test_pack_header(&header, 1u);
    step.pos_x = 0x01020304u;
    step.pos_y = 0x05060708u;
    step.cap_ticks = 0x090a0b0cu;
    step.max_repeats = 0x0d0e0f10u;
    step.key_code = 0x1112u;
    step.kind = 1u;
    memcpy(step.target, run_rules_pack_test_target, 32u);
    memcpy(step.text_ref, run_rules_pack_test_text_ref, 32u);
    memcpy(step.landmark, run_rules_pack_test_landmark, 32u);
    packed = run_pack_playbook(&header, &step, run_rules_pack_test_buffer, sizeof run_rules_pack_test_buffer);
    CHECK_EQ_U64(test, packed, 168);
    CHECK_EQ_MEM(test, run_rules_pack_test_buffer, 168u, run_rules_pack_test_expected_step, 168u);
    memcpy(&unpacked_header, run_rules_pack_test_buffer, sizeof unpacked_header);
    memcpy(&unpacked_step, run_rules_pack_test_buffer + 48u, sizeof unpacked_step);
    CHECK_EQ_MEM(test, &unpacked_header, 48u, &header, 48u);
    CHECK_EQ_MEM(test, &unpacked_step, 120u, &step, 120u);
    CHECK_EQ_U64(test, run_playbook_header_ok(&unpacked_header, 120u), 1);
    CHECK_EQ_U64(test, run_tail_steps_ok(run_rules_pack_test_buffer + 48u, 120u, 1u), 1);
    CHECK_EQ_U64(test, run_steps_array_ok(&unpacked_step, 1u), 1);
}

static void t_run_rules_pack_playbook_roundtrip_sixty_four(ctest_t *test) {
    work_playbook_loaded header;
    work_playbook_loaded unpacked_header;
    uint32_t packed;
    run_rules_test_pack_header(&header, 64u);
    run_rules_test_pack_steps(run_rules_pack_test_steps, 64u);
    packed = run_pack_playbook(&header, run_rules_pack_test_steps, run_rules_pack_test_buffer,
                               sizeof run_rules_pack_test_buffer);
    CHECK_EQ_U64(test, packed, 7728);
    memcpy(&unpacked_header, run_rules_pack_test_buffer, sizeof unpacked_header);
    CHECK_EQ_U64(test, run_playbook_header_ok(&unpacked_header, 7680u), 1);
    CHECK_EQ_U64(test, run_tail_steps_ok(run_rules_pack_test_buffer + 48u, 7680u, 64u), 1);
    CHECK_EQ_MEM(test, run_rules_pack_test_buffer + 48u, 7680u, run_rules_pack_test_steps, 7680u);
    CHECK_EQ_U64(test, sizeof(work_playbook_loaded), 48);
    CHECK_EQ_U64(test, sizeof(work_step), 120);
    CHECK_EQ_U64(test, sizeof(work_playbook_mods_set), 40);
}

static void t_run_rules_pack_playbook_refuses_null_and_buffer(ctest_t *test) {
    work_playbook_loaded header;
    run_rules_test_pack_header(&header, 1u);
    run_rules_test_pack_steps(run_rules_pack_test_steps, 64u);
    CHECK_EQ_U64(test, run_pack_playbook(NULL, run_rules_pack_test_steps, run_rules_pack_test_buffer,
                                         sizeof run_rules_pack_test_buffer), 0);
    CHECK_EQ_U64(test, run_pack_playbook(&header, NULL, run_rules_pack_test_buffer,
                                         sizeof run_rules_pack_test_buffer), 0);
    CHECK_EQ_U64(test, run_pack_playbook(&header, run_rules_pack_test_steps, NULL,
                                         sizeof run_rules_pack_test_buffer), 0);
    CHECK_EQ_U64(test, run_pack_playbook(&header, run_rules_pack_test_steps, run_rules_pack_test_buffer,
                                         167u), 0);
    CHECK_EQ_U64(test, run_pack_playbook(&header, run_rules_pack_test_steps, run_rules_pack_test_buffer,
                                         168u), 168);
}

static void t_run_rules_pack_playbook_refuses_count_and_gate(ctest_t *test) {
    work_playbook_loaded header;
    run_rules_test_pack_steps(run_rules_pack_test_steps, 64u);
    run_rules_test_pack_header(&header, 0u);
    header.gate_step = 0u;
    CHECK_EQ_U64(test, run_pack_playbook(&header, run_rules_pack_test_steps, run_rules_pack_test_buffer,
                                         sizeof run_rules_pack_test_buffer), 0);
    run_rules_test_pack_header(&header, 65u);
    header.gate_step = 64u;
    CHECK_EQ_U64(test, run_pack_playbook(&header, run_rules_pack_test_steps, run_rules_pack_test_buffer,
                                         sizeof run_rules_pack_test_buffer), 0);
    run_rules_test_pack_header(&header, 2u);
    header.gate_step = 2u;
    CHECK_EQ_U64(test, run_pack_playbook(&header, run_rules_pack_test_steps, run_rules_pack_test_buffer,
                                         sizeof run_rules_pack_test_buffer), 0);
}

static void t_run_rules_pack_playbook_refuses_bad_step(ctest_t *test) {
    work_playbook_loaded header;
    run_rules_test_pack_header(&header, 2u);
    run_rules_test_pack_steps(run_rules_pack_test_steps, 2u);
    run_rules_pack_test_steps[1].kind = 0u;
    CHECK_EQ_U64(test, run_pack_playbook(&header, run_rules_pack_test_steps, run_rules_pack_test_buffer,
                                         sizeof run_rules_pack_test_buffer), 0);
    run_rules_pack_test_steps[1].kind = 7u;
    CHECK_EQ_U64(test, run_pack_playbook(&header, run_rules_pack_test_steps, run_rules_pack_test_buffer,
                                         sizeof run_rules_pack_test_buffer), 0);
    run_rules_test_pack_steps(run_rules_pack_test_steps, 2u);
    run_rules_pack_test_steps[1].question_code = 9u;
    CHECK_EQ_U64(test, run_pack_playbook(&header, run_rules_pack_test_steps, run_rules_pack_test_buffer,
                                         sizeof run_rules_pack_test_buffer), 0);
    run_rules_test_pack_steps(run_rules_pack_test_steps, 2u);
    run_rules_pack_test_steps[1].reserved[2] = 1u;
    CHECK_EQ_U64(test, run_pack_playbook(&header, run_rules_pack_test_steps, run_rules_pack_test_buffer,
                                         sizeof run_rules_pack_test_buffer), 0);
}

static void t_run_rules_pack_mods_pins_two_bytes(ctest_t *test) {
    work_playbook_mods_set header = {0};
    work_playbook_mods_set unpacked_header;
    uint8_t mods[2] = {1u, 0u};
    uint32_t packed;
    memset(header.playbook_hash, 0xa1u, sizeof header.playbook_hash);
    header.step_count = 2u;
    packed = run_pack_playbook_mods(&header, mods, run_rules_pack_test_mod_buffer,
                                    sizeof run_rules_pack_test_mod_buffer);
    CHECK_EQ_U64(test, packed, 42);
    CHECK_EQ_MEM(test, run_rules_pack_test_mod_buffer, 42u, run_rules_pack_test_expected_mods, 42u);
    memcpy(&unpacked_header, run_rules_pack_test_mod_buffer, sizeof unpacked_header);
    CHECK_EQ_MEM(test, &unpacked_header, 40u, &header, 40u);
    CHECK_EQ_MEM(test, run_rules_pack_test_mod_buffer + 40u, 2u, mods, 2u);
}

static void t_run_rules_pack_mods_roundtrip_sixty_four(ctest_t *test) {
    work_playbook_mods_set header = {0};
    work_playbook_mods_set unpacked_header;
    uint32_t packed;
    memset(header.playbook_hash, 0xa1u, sizeof header.playbook_hash);
    header.step_count = 64u;
    run_rules_test_pack_steps_key_tab(run_rules_pack_test_steps, 64u);
    memset(run_rules_pack_test_mods, 1u, sizeof run_rules_pack_test_mods);
    packed = run_pack_playbook_mods(&header, run_rules_pack_test_mods, run_rules_pack_test_mod_buffer,
                                    sizeof run_rules_pack_test_mod_buffer);
    CHECK_EQ_U64(test, packed, 104);
    memcpy(&unpacked_header, run_rules_pack_test_mod_buffer, sizeof unpacked_header);
    CHECK_EQ_U64(test, unpacked_header.step_count, 64);
    CHECK_EQ_U64(test, run_mods_entries_ok(run_rules_pack_test_steps, run_rules_pack_test_mod_buffer + 40u,
                                           64u), 1);
    CHECK_EQ_MEM(test, run_rules_pack_test_mod_buffer + 40u, 64u, run_rules_pack_test_mods, 64u);
}

static void t_run_rules_pack_mods_refuses_arguments_and_limits(ctest_t *test) {
    work_playbook_mods_set header = {0};
    uint8_t mods[1] = {0u};
    memset(header.playbook_hash, 0xa1u, sizeof header.playbook_hash);
    header.step_count = 1u;
    memset(run_rules_pack_test_mods, 0, sizeof run_rules_pack_test_mods);
    CHECK_EQ_U64(test, run_pack_playbook_mods(NULL, mods, run_rules_pack_test_mod_buffer,
                                              sizeof run_rules_pack_test_mod_buffer), 0);
    CHECK_EQ_U64(test, run_pack_playbook_mods(&header, NULL, run_rules_pack_test_mod_buffer,
                                              sizeof run_rules_pack_test_mod_buffer), 0);
    CHECK_EQ_U64(test, run_pack_playbook_mods(&header, mods, NULL,
                                              sizeof run_rules_pack_test_mod_buffer), 0);
    CHECK_EQ_U64(test, run_pack_playbook_mods(&header, mods, run_rules_pack_test_mod_buffer, 40u), 0);
    CHECK_EQ_U64(test, run_pack_playbook_mods(&header, mods, run_rules_pack_test_mod_buffer, 41u), 41);
    header.step_count = 0u;
    CHECK_EQ_U64(test, run_pack_playbook_mods(&header, mods, run_rules_pack_test_mod_buffer,
                                              sizeof run_rules_pack_test_mod_buffer), 0);
    header.step_count = 65u;
    CHECK_EQ_U64(test, run_pack_playbook_mods(&header, run_rules_pack_test_mods, run_rules_pack_test_mod_buffer,
                                              sizeof run_rules_pack_test_mod_buffer), 0);
    header.step_count = 64u;
    CHECK_EQ_U64(test, run_pack_playbook_mods(&header, run_rules_pack_test_mods, run_rules_pack_test_mod_buffer,
                                              103u), 0);
    CHECK_EQ_U64(test, run_pack_playbook_mods(&header, run_rules_pack_test_mods, run_rules_pack_test_mod_buffer,
                                              104u), 104);
}

CTEST_SUITE("run_rules_pack",
            {"pack_playbook_pins_one_step_bytes", t_run_rules_pack_playbook_pins_one_step_bytes},
            {"pack_playbook_roundtrip_sixty_four", t_run_rules_pack_playbook_roundtrip_sixty_four},
            {"pack_playbook_refuses_null_and_buffer",
             t_run_rules_pack_playbook_refuses_null_and_buffer},
            {"pack_playbook_refuses_count_and_gate",
             t_run_rules_pack_playbook_refuses_count_and_gate},
            {"pack_playbook_refuses_bad_step", t_run_rules_pack_playbook_refuses_bad_step},
            {"pack_mods_pins_two_bytes", t_run_rules_pack_mods_pins_two_bytes},
            {"pack_mods_roundtrip_sixty_four", t_run_rules_pack_mods_roundtrip_sixty_four},
            {"pack_mods_refuses_arguments_and_limits", t_run_rules_pack_mods_refuses_arguments_and_limits})

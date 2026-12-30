#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/access/work/access_ask/tests/access_ask_bench.h"

static const uint8_t team_5_70_digest[32] = {
    0x44, 0x98, 0xc3, 0xe5, 0xb0, 0x96, 0x70, 0x78, 0xb5, 0x9b, 0x30, 0xa6, 0xa4, 0x09, 0x8b, 0x57,
    0xda, 0xb5, 0x3d, 0x5b, 0x4f, 0xc0, 0xff, 0x87, 0x64, 0x5f, 0xd7, 0x2e, 0x55, 0xf1, 0xa5, 0x7b,
};

static const uint8_t team_5_90_digest[32] = {
    0x06, 0xa4, 0x12, 0x55, 0xee, 0x59, 0x21, 0xd8, 0x37, 0x72, 0xe8, 0xb6, 0x14, 0x73, 0xe9, 0x15,
    0x8b, 0xf3, 0x57, 0x95, 0x68, 0x75, 0x60, 0xfa, 0x01, 0xa8, 0xe0, 0x8e, 0x82, 0x81, 0x72, 0x08,
};

static uint8_t call_refused(ctest_t *test, uint32_t actor, uint16_t tool, const char *json) {
    access_answered answer;
    CHECK_EQ_I64(test, access_ask_bench_call(actor, CALL_CALLER_PERSON, tool, json), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 1);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_REFUSED);
    return answer.refusal;
}

static void t_an_invitation_is_withdrawn_once_it_is_open(ctest_t *test) {
    access_answered answer;
    ev_head head;
    const unsigned char *payload = NULL;
    people_invite_ended ended;
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, 4, "{\"invitation\":4}"), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 2);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_DONE);
    CHECK(test, access_ask_bench_output_at(1, &head, &payload));
    CHECK_EQ_U64(test, head.kind, ACCESS_KIND_MEMBERS_INVITE_ENDED);
    memcpy(&ended, payload, sizeof ended);
    CHECK_EQ_U64(test, ended.invite, 4);
    CHECK_EQ_U64(test, ended.by_person, 1);
    CHECK_EQ_U64(test, ended.how, PEOPLE_INVITE_WITHDRAWN);
    CHECK_EQ_U64(test, ended.why, PEOPLE_INVITE_BY_HAND);
    CHECK_EQ_U64(test, call_refused(test, 1, 4, "{\"invitation\":6}"), ACCESS_NOT_THERE);
    CHECK_EQ_U64(test, call_refused(test, 1, 4, "{\"invitation\":9}"), ACCESS_NOT_THERE);
}

static void t_an_owner_takes_somebody_out_and_a_person_may_leave(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    people_person_removed removed;
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, 5, "{\"person\":2}"), EVTEST_OK);
    CHECK(test, access_ask_bench_output_at(1, &head, &payload));
    CHECK_EQ_U64(test, head.kind, ACCESS_KIND_MEMBERS_PERSON_REMOVED);
    memcpy(&removed, payload, sizeof removed);
    CHECK_EQ_U64(test, removed.person, 2);
    CHECK_EQ_U64(test, removed.why, PEOPLE_TAKEN_OUT);
    CHECK_EQ_U64(test, removed.by_person, 1);
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_call(2, CALL_CALLER_PERSON, 5, "{\"person\":2}"), EVTEST_OK);
    CHECK(test, access_ask_bench_output_at(1, &head, &payload));
    memcpy(&removed, payload, sizeof removed);
    CHECK_EQ_U64(test, removed.why, PEOPLE_LEFT);
    CHECK_EQ_U64(test, removed.by_person, 2);
    CHECK_EQ_U64(test, call_refused(test, 2, 5, "{\"person\":3}"), ACCESS_OWNERS_ONLY);
    CHECK_EQ_U64(test, call_refused(test, 2, 5, "{\"person\":99}"), ACCESS_OWNERS_ONLY);
}

static void t_the_last_owner_who_can_sign_in_stays(ctest_t *test) {
    access_answered answer;
    ev_head head;
    const unsigned char *payload = NULL;
    people_person_removed removed;
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_U64(test, call_refused(test, 1, 5, "{\"person\":1}"), ACCESS_LAST_OWNER);
    access_ask_bench_world()->members.rows[2].owner = 1;
    CHECK(test, access_ask_bench_sync());
    CHECK_EQ_U64(test, call_refused(test, 1, 5, "{\"person\":1}"), ACCESS_LAST_OWNER);
    access_ask_bench_world()->members.rows[1].owner = 1;
    CHECK(test, access_ask_bench_sync());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, 5, "{\"person\":1}"), EVTEST_OK);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_DONE);
    CHECK(test, access_ask_bench_output_at(1, &head, &payload));
    memcpy(&removed, payload, sizeof removed);
    CHECK_EQ_U64(test, removed.why, PEOPLE_LEFT);
}

static void t_a_member_on_the_list_is_asked_for(ctest_t *test) {
    const char *text = "Person 3 becomes an owner and may then decide about people, keys, money and machines.";
    uint8_t digest[32];
    uint64_t next_seq = 0;
    access_answered answer;
    ev_head head;
    const unsigned char *payload = NULL;
    acts_asked asked;
    memset(digest, 3, sizeof digest);
    CHECK(test, access_ask_bench_open());
    next_seq = evtest_next_seq(access_ask_bench_get());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, 6, "{\"person\":3}"), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 2);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_WAITS);
    CHECK(test, access_ask_bench_output_at(1, &head, &payload));
    CHECK_EQ_U64(test, head.kind, ACCESS_KIND_ACTS_ASKED);
    memcpy(&asked, payload, sizeof asked);
    CHECK_EQ_U64(test, asked.kind, ACTS_NEW_OWNER);
    CHECK(test, memcmp(asked.subject_digest, digest, sizeof digest) == 0);
    CHECK_EQ_U64(test, asked.reference, next_seq);
    CHECK_EQ_U64(test, asked.asker, 1);
    CHECK_EQ_U64(test, asked.whose, 3);
    CHECK_EQ_U64(test, asked.asker_class, ACTS_ASKER_PERSON);
    CHECK_EQ_U64(test, asked.asking_part, ACTS_PART_PEOPLE);
    CHECK_EQ_I64(test, asked.until_us, INT64_MAX);
    CHECK_EQ_U64(test, asked.text_bytes, strlen(text));
    CHECK(test, memcmp(payload + sizeof asked, text, strlen(text)) == 0);
}

static void t_the_number_of_the_digest_key_counts(ctest_t *test) {
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_U64(test, call_refused(test, 1, 6, "{\"person\":4}"), ACCESS_NOT_ON_LIST);
    CHECK_EQ_U64(test, call_refused(test, 1, 6, "{\"person\":2}"), ACCESS_NOT_ON_LIST);
    CHECK_EQ_U64(test, call_refused(test, 1, 6, "{\"person\":1}"), ACCESS_OWNER_ALREADY);
    CHECK_EQ_U64(test, call_refused(test, 1, 6, "{\"person\":99}"), ACCESS_NOT_THERE);
}

static void t_into_a_team_has_the_fixed_reference(ctest_t *test) {
    const char *text = "Person 5 joins the team of project 90 and may then send its versions to everybody.";
    access_answered answer;
    ev_head head;
    const unsigned char *payload = NULL;
    acts_asked asked;
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, 7, "{\"person\":5,\"project\":90}"), EVTEST_OK);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_WAITS);
    CHECK(test, access_ask_bench_output_at(1, &head, &payload));
    memcpy(&asked, payload, sizeof asked);
    CHECK_EQ_U64(test, asked.kind, ACTS_INTO_TEAM);
    CHECK_EQ_U64(test, asked.whose, 5);
    CHECK_EQ_U64(test, asked.asker, 1);
    CHECK_EQ_U64(test, asked.asking_part, ACTS_PART_PEOPLE);
    CHECK_EQ_U64(test, asked.text_bytes, strlen(text));
    CHECK(test, memcmp(payload + sizeof asked, text, strlen(text)) == 0);
    CHECK_EQ_U64(test, asked.reference, UINT64_C(386547056645));
    CHECK(test, memcmp(asked.subject_digest, team_5_90_digest, 32) == 0);
    CHECK_EQ_U64(test, call_refused(test, 1, 7, "{\"person\":5,\"project\":70}"), ACCESS_IN_TEAM);
    access_ask_bench_world()->teams.count = 0;
    CHECK(test, access_ask_bench_sync());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, 7, "{\"person\":5,\"project\":70}"), EVTEST_OK);
    CHECK(test, access_ask_bench_output_at(1, &head, &payload));
    memcpy(&asked, payload, sizeof asked);
    CHECK(test, memcmp(asked.subject_digest, team_5_70_digest, 32) == 0);
}

static void t_an_owner_is_in_every_team(ctest_t *test) {
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_U64(test, call_refused(test, 1, 7, "{\"person\":1,\"project\":90}"), ACCESS_IN_TEAM);
}

static void t_a_team_is_full(ctest_t *test) {
    access_ask_world *world = access_ask_bench_world();
    access_answered answer;
    CHECK(test, access_ask_bench_open());
    world->teams.count = 31;
    for (uint32_t index = 0; index < 31u; index++) {
        world->teams.rows[index] = (people_team_row){.person = 5, .project = 100u + index};
    }
    CHECK(test, access_ask_bench_sync());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, 7, "{\"person\":5,\"project\":90}"), EVTEST_OK);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_WAITS);
    world->teams.rows[31] = (people_team_row){.person = 5, .project = 131};
    world->teams.count = 32;
    CHECK(test, access_ask_bench_sync());
    CHECK_EQ_U64(test, call_refused(test, 1, 7, "{\"person\":5,\"project\":90}"), ACCESS_TEAM_FULL);
    world->teams.count = 1023;
    for (uint32_t index = 0; index < 1023u; index++) {
        world->teams.rows[index] = (people_team_row){.person = 200u + index, .project = 100u + index};
    }
    CHECK(test, access_ask_bench_sync());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, 7, "{\"person\":5,\"project\":90}"), EVTEST_OK);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_WAITS);
    world->teams.rows[1023] = (people_team_row){.person = 1999, .project = 1999};
    world->teams.count = 1024;
    CHECK(test, access_ask_bench_sync());
    CHECK_EQ_U64(test, call_refused(test, 1, 7, "{\"person\":5,\"project\":90}"), ACCESS_TEAM_FULL);
}

static void t_out_of_a_team(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    people_team_left left;
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, 8, "{\"person\":5,\"project\":80}"), EVTEST_OK);
    CHECK(test, access_ask_bench_output_at(1, &head, &payload));
    CHECK_EQ_U64(test, head.kind, ACCESS_KIND_MEMBERS_TEAM_LEFT);
    memcpy(&left, payload, sizeof left);
    CHECK_EQ_U64(test, left.person, 5);
    CHECK_EQ_U64(test, left.project, 80);
    CHECK_EQ_U64(test, left.by_person, 1);
    CHECK_EQ_U64(test, left.why, PEOPLE_TEAM_TAKEN_OUT);
    CHECK_EQ_I64(test, access_ask_bench_call(5, CALL_CALLER_PERSON, 8, "{\"person\":5,\"project\":80}"), EVTEST_OK);
    CHECK(test, access_ask_bench_output_at(1, &head, &payload));
    memcpy(&left, payload, sizeof left);
    CHECK_EQ_U64(test, left.why, PEOPLE_TEAM_WENT);
    CHECK_EQ_U64(test, call_refused(test, 2, 8, "{\"person\":5,\"project\":80}"), ACCESS_OWNERS_ONLY);
    CHECK_EQ_U64(test, call_refused(test, 1, 8, "{\"person\":2,\"project\":80}"), ACCESS_NOT_IN_TEAM);
}

CTEST_SUITE("access_ask_people",
            {"an_invitation_is_withdrawn_once_it_is_open", t_an_invitation_is_withdrawn_once_it_is_open},
            {"an_owner_takes_somebody_out_and_a_person_may_leave", t_an_owner_takes_somebody_out_and_a_person_may_leave},
            {"the_last_owner_who_can_sign_in_stays", t_the_last_owner_who_can_sign_in_stays},
            {"a_member_on_the_list_is_asked_for", t_a_member_on_the_list_is_asked_for},
            {"the_number_of_the_digest_key_counts", t_the_number_of_the_digest_key_counts},
            {"into_a_team_has_the_fixed_reference", t_into_a_team_has_the_fixed_reference},
            {"an_owner_is_in_every_team", t_an_owner_is_in_every_team},
            {"a_team_is_full", t_a_team_is_full},
            {"out_of_a_team", t_out_of_a_team})

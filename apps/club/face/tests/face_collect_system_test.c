#include "apps/club/face/face_collect_system.h"

#include <string.h>

#include "apps/club/face/looks.h"
#include "ctest/ctest.h"
#include "systems/front/system/front_needs.h"

enum { ANSWER_BYTES = 65488 };

static unsigned char answer_place[ANSWER_BYTES];
static system_card_facts facts;

static const face_look *const system_looks[] = {&club_look_system_now, &club_look_system_requests, &club_look_system_outside, &club_look_system_room};

enum { LOOKS = sizeof system_looks / sizeof system_looks[0] };

static bool collected(face_day_ask ask, face_day_answer *answer) {
    *answer = (face_day_answer){.place = answer_place, .capacity = sizeof answer_place};
    return face_collect_system(&ask, answer);
}

static void t_only_an_owner_gets_them(ctest_t *test) {
    face_day_answer answer;
    for (uint32_t index = 0; index < LOOKS; index++) {
        const face_look *look = system_looks[index];
        CHECK(test, face_is_system(look));
        CHECK(test, collected((face_day_ask){.look = look, .owner = true, .system = &facts}, &answer) && answer.bytes > 0);
        CHECK(test, !collected((face_day_ask){.look = look, .system = &facts}, &answer) && answer.bytes == 0);
        CHECK(test, !collected((face_day_ask){.look = look, .owner = true, .viewer = true, .system = &facts}, &answer) && answer.bytes == 0);
        CHECK(test, !collected((face_day_ask){.look = look, .lead = true, .system = &facts}, &answer) && answer.bytes == 0);
        CHECK(test, !collected((face_day_ask){.look = look, .owner = true}, &answer));
    }
    CHECK(test, !face_is_system(&club_look_money_month));
    CHECK(test, !collected((face_day_ask){.look = &club_look_money_month, .owner = true, .system = &facts}, &answer));
}

static void t_the_login_that_only_looks_has_none_of_them(ctest_t *test) {
    for (uint32_t index = 0; index < LOOKS; index++) {
        const core_str_t read = core_str_from_cstr(system_looks[index]->read);
        const may_need *need = may_need_of(&front_needs, read);
        CHECK(test, need != NULL && need->kind == MAY_OWNER && need->writes == 0);
        for (size_t place = 0; place < front_needs.viewer_count; place++) {
            CHECK(test, !core_str_eq(core_str_from_cstr(front_needs.viewer[place]), read));
        }
    }
}

CTEST_SUITE("face_collect_system",
            {"only_an_owner_gets_them", t_only_an_owner_gets_them},
            {"the_login_that_only_looks_has_none_of_them", t_the_login_that_only_looks_has_none_of_them})

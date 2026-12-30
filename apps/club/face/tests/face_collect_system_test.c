#include "apps/club/face/face_collect_system.h"

#include <string.h>

#include "apps/club/face/looks.h"
#include "ctest/ctest.h"
#include "systems/front/system/front_needs.h"

enum { ANSWER_BYTES = 65488 };

static unsigned char answer_place[ANSWER_BYTES];
static system_card_facts facts = {.slowest_count = 1, .table_count = 1};

static const face_look *const system_looks[] = {&club_look_system_now, &club_look_system_requests, &club_look_system_outside, &club_look_system_room,
                                               &club_look_system_slowest, &club_look_system_tables};

enum { LOOKS = sizeof system_looks / sizeof system_looks[0] };

static bool collected(const face_look *look, face_day_ask ask) {
    face_day_answer answer = {.place = answer_place, .capacity = sizeof answer_place};
    ask.look = look;
    return face_collect_system(&ask, &answer) == (answer.bytes > 0) && answer.bytes > 0;
}

static void t_only_an_owner_gets_them(ctest_t *test) {
    static const face_day_ask nobody_else[] = {{.system = &facts}, {.owner = true, .viewer = true, .system = &facts}, {.lead = true, .system = &facts},
                                               {.owner = true}};
    for (uint32_t index = 0; index < LOOKS; index++) {
        CHECK(test, face_is_system(system_looks[index]));
        CHECK(test, collected(system_looks[index], (face_day_ask){.owner = true, .system = &facts}));
        for (size_t place = 0; place < sizeof nobody_else / sizeof nobody_else[0]; place++) {
            CHECK(test, !collected(system_looks[index], nobody_else[place]));
        }
    }
}

static void t_another_read_is_not_answered_here(ctest_t *test) {
    CHECK(test, !face_is_system(&club_look_money_month));
    CHECK(test, !collected(&club_look_money_month, (face_day_ask){.owner = true, .system = &facts}));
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
            {"another_read_is_not_answered_here", t_another_read_is_not_answered_here},
            {"the_login_that_only_looks_has_none_of_them", t_the_login_that_only_looks_has_none_of_them})

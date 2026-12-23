#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_day.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "ctest/ctest.h"

enum { FORM_EDITED = 2, FORM_CALL = 256 };

static const char form_other[] =
    "\"action\":\"rule_set\",\"kind\":\"route_form\",\"route_id\":3,\"channel\":3,\"parts\":[],\"date_style\":\"short\","
    "\"image_max\":1,\"variants\":[\"landscape-text\"]";

static void form_open(ctest_t *test) {
    CHECK(test, club_life_start(CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_PICTURES));
    CHECK(test, club_life_day_one());
}

static void club_life_new_form_reaches_every_draft(ctest_t *test) {
    form_open(test);
    CHECK(test, club_life_call("posting", form_other) && club_life_pass(CLUB_LIFE_HOUR_S));
    for (uint32_t number = 1; number <= CLUB_LIFE_DAY_NIGHTS; number++) {
        if (number == CLUB_LIFE_DAY_NO_PICTURE) continue;
        CHECK(test, club_life_day_show(number));
        CHECK(test, strstr(club_life_reply(), "state: draft\\u000a") != NULL);
        CHECK(test, strstr(club_life_reply(), "images: landscape-text\\u000a") != NULL);
    }
}

static void club_life_new_form_an_edit_is_not_lost_without_a_word(ctest_t *test) {
    char post[CLUB_LIFE_POST_CHARS];
    char call[FORM_CALL];
    bool kept;
    form_open(test);
    CHECK(test, club_life_day_post(FORM_EDITED, post));
    (void)snprintf(call, sizeof call, "\"action\":\"edit\",\"post_id\":\"%s\",\"text\":\"Words of a person\"", post);
    CHECK(test, club_life_call("posting", call));
    CHECK(test, club_life_day_show(FORM_EDITED) && strstr(club_life_reply(), "Words of a person") != NULL);
    club_order_world_name(FORM_EDITED, "The Long Night");
    CHECK(test, club_life_day_sync());
    CHECK(test, club_life_day_show(FORM_EDITED));
    kept = strstr(club_life_reply(), "Words of a person") != NULL;
    CHECK(test, club_life_told("\"action\":\"alerts\"", "alerts: "));
    CHECK(test, kept || strstr(club_life_reply(), "edited") != NULL);
}

CTEST_SUITE("club_life_new_form",
            {"reaches_every_draft", club_life_new_form_reaches_every_draft},
            {"an_edit_is_not_lost_without_a_word", club_life_new_form_an_edit_is_not_lost_without_a_word})

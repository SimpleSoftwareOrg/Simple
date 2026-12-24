#include <string.h>

#include "apps/desk/pages/tests/desk_pages_plan.h"
#include "lib/fmt/desksite/tests/desksite_fixture.h"

const char desk_pages_look_text[] =
    "deskplan local_form check_live 2\n"
    "host form.test.example\n"
    "frame_host \"player.test.example\"\n"
    "start https://form.test.example/event/show/one\n"
    "signed_in text \"Signed in as test_club\"\n"
    "control one_link link \"One\"\n"
    "control two_link link \"Two\"\n"
    "control three_link link \"Three\"\n"
    "control four_link link \"Four\"\n"
    "control five_link link \"Five\"\n"
    "control six_link link \"Six\"\n"
    "control seven_link link \"Seven\"\n"
    "control eight_link link \"Eight\"\n"
    "control title entry \"Title\"\n"
    "screen home /home title\n"
    "screen event /event/show/ one_link two_link three_link four_link five_link six_link seven_link eight_link title\n"
    "step open event 9000\n"
    "readback home title\n";

bool desk_pages_look(desk_pages_plan *out) {
    desk_pages_error error;
    return desk_pages_load(out, core_str_from_cstr(desk_pages_look_text), desksite_fixture_example(), &error);
}

work_page_asked desk_pages_question(const desk_pages_plan *loaded, uint8_t screen, uint8_t part) {
    work_page_asked asked = {.request_num = 41u, .question = PAGEREAD_KIND_SCREEN, .screen = screen, .part = part};
    memcpy(asked.plan_hash, loaded->plan_hash, sizeof asked.plan_hash);
    memcpy(asked.site_hash, loaded->site_hash, sizeof asked.site_hash);
    return asked;
}

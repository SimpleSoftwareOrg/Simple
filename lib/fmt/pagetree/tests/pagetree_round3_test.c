#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/pagetree/pagetree.h"

typedef struct pagetree_r3_case {
    const char *item;
    int64_t want;
} pagetree_r3_case;

static pagetree_reader pagetree_r3_reader;
static pagetree_doc pagetree_r3_doc;
static char pagetree_r3_buf[2048];

static void pagetree_r3_add(size_t *pos, const char *part) {
    memcpy(pagetree_r3_buf + *pos, part, strlen(part));
    *pos += strlen(part);
}

static void pagetree_r3_load(ctest_t *test, const char *target, const char *later) {
    size_t pos = 0u;
    pagetree_r3_add(&pos, "{\"page\":2,\"ask\":1,\"url\":\"https://a.test.example/\",\"items\":2}\n");
    pagetree_r3_add(&pos, target);
    pagetree_r3_add(&pos, "\n");
    pagetree_r3_add(&pos, later);
    pagetree_r3_add(&pos, "\n{\"end\":2}\n");
    core_str_t page = {pagetree_r3_buf, pos};
    CHECK_EQ_I64(test, pagetree_parse(&pagetree_r3_reader, &pagetree_r3_doc, page), 0);
}

static int64_t pagetree_r3_find(pagetree_role role, const char *name) {
    return pagetree_find(&pagetree_r3_doc, role, core_str_from_cstr(name)).status;
}

static void pagetree_r3_run(ctest_t *test, const char *target, const pagetree_r3_case *cases, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        pagetree_r3_load(test, target, cases[index].item);
        CHECK_EQ_I64(test, pagetree_r3_find(PAGETREE_ROLE_BUTTON, "Publish"), cases[index].want);
    }
}

static const char *const pagetree_r3_button =
    "{\"role\":\"button\",\"name\":\"Publish\",\"box\":[100,100,80,40],\"enabled\":true}";

static void pagetree_test_r3_same_box_only_own_label(ctest_t *test) {
    static const pagetree_r3_case cases[9] = {
        {"{\"role\":\"text\",\"name\":\"Publish\",\"box\":[100,100,80,40]}", 1},
        {"{\"role\":\"heading\",\"name\":\"PUBLISH\",\"box\":[100,100,80,40]}", 1},
        {"{\"role\":\"image\",\"name\":\"\",\"box\":[100,100,80,40]}", 1},
        {"{\"role\":\"text\",\"name\":\"Buy now\",\"box\":[100,100,80,40]}", 7},
        {"{\"role\":\"other\",\"name\":\"Publish\",\"box\":[100,100,80,40]}", 7},
        {"{\"role\":\"link\",\"name\":\"Buy now\",\"box\":[100,100,80,40]}", 7},
        {"{\"role\":\"link\",\"name\":\"\",\"box\":[100,100,80,40]}", 7},
        {"{\"role\":\"link\",\"name\":\"Publish\",\"box\":[100,100,80,40]}", 2},
        {("{\"role\":\"text\",\"name\":\"Publishxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
          "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
          "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\",\"box\":[100,100,80,40]}"), 7}
    };
    pagetree_r3_run(test, pagetree_r3_button, cases, 9u);
}

static void pagetree_test_r3_control_inside_target(ctest_t *test) {
    static const pagetree_r3_case cases[14] = {
        {"{\"role\":\"link\",\"name\":\"Delete\",\"box\":[130,110,20,20]}", 7},
        {"{\"role\":\"link\",\"name\":\"Delete\",\"box\":[141,110,20,20]}", 1},
        {"{\"role\":\"link\",\"name\":\"Delete\",\"box\":[140,120,1,1]}", 7},
        {"{\"role\":\"link\",\"name\":\"Delete\",\"box\":[130,110,10,20]}", 1},
        {"{\"role\":\"link\",\"name\":\"Delete\",\"box\":[130,110,20,10]}", 1},
        {"{\"role\":\"frame\",\"name\":\"Ad\",\"box\":[130,110,20,20]}", 7},
        {"{\"role\":\"entry\",\"name\":\"Name\",\"box\":[130,110,20,20]}", 7},
        {"{\"role\":\"option\",\"name\":\"One\",\"box\":[130,110,20,20]}", 7},
        {"{\"role\":\"text\",\"name\":\"Now\",\"box\":[130,110,20,20]}", 1},
        {"{\"role\":\"image\",\"name\":\"Star\",\"box\":[130,110,20,20]}", 1},
        {"{\"role\":\"heading\",\"name\":\"Now\",\"box\":[130,110,20,20]}", 1},
        {"{\"role\":\"other\",\"name\":\"Row\",\"box\":[130,110,20,20]}", 1},
        {"{\"role\":\"link\",\"name\":\"Thin\",\"box\":[140,90,0,60]}", 1},
        {"{\"role\":\"link\",\"name\":\"Thin\",\"box\":[140,90,1,60]}", 7}
    };
    pagetree_r3_run(test, pagetree_r3_button, cases, 14u);
}

static void pagetree_test_r3_combo_keeps_its_entry(ctest_t *test) {
    const char *combo = "{\"role\":\"combo\",\"name\":\"City\",\"box\":[100,100,80,40],\"enabled\":true}";
    pagetree_r3_load(test, combo, "{\"role\":\"entry\",\"name\":\"\",\"box\":[110,110,60,20]}");
    CHECK_EQ_I64(test, pagetree_r3_find(PAGETREE_ROLE_COMBO, "City"), 1);
    pagetree_r3_load(test, combo, "{\"role\":\"option\",\"name\":\"One\",\"box\":[110,110,60,20]}");
    CHECK_EQ_I64(test, pagetree_r3_find(PAGETREE_ROLE_COMBO, "City"), 1);
    pagetree_r3_load(test, combo, "{\"role\":\"button\",\"name\":\"Clear\",\"box\":[110,110,60,20]}");
    CHECK_EQ_I64(test, pagetree_r3_find(PAGETREE_ROLE_COMBO, "City"), 7);
}

static void pagetree_test_r3_twins_a_person_cannot_tell(ctest_t *test) {
    static const pagetree_r3_case cases[9] = {
        {"{\"role\":\"link\",\"name\":\"Publish\\ufe0f\",\"box\":[600,300,80,40]}", 2},
        {"{\"role\":\"link\",\"name\":\"Publish\\u3164\",\"box\":[600,300,80,40]}", 2},
        {"{\"role\":\"link\",\"name\":\"Publ\\u0131sh\",\"box\":[600,300,80,40]}", 2},
        {"{\"role\":\"link\",\"name\":\"\\u2003Publish\",\"box\":[600,300,80,40]}", 2},
        {"{\"role\":\"link\",\"name\":\"Publish\\u200b\",\"box\":[600,300,80,40]}", 2},
        {("{\"role\":\"button\",\"name\":\"Publish\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b"
          "\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b"
          "\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b"
          "\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b"
          "\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b"
          "\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\\u200b\",\"box\":[600,300,80,40]}"), 2},
        {("{\"role\":\"button\",\"name\":\"Publishxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
          "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
          "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\",\"box\":[600,300,80,40]}"), 1},
        {"{\"role\":\"button\",\"name\":\"Publishing\",\"box\":[600,300,80,40]}", 1},
        {"{\"role\":\"text\",\"name\":\"Publish\",\"box\":[600,300,80,40]}", 1}
    };
    pagetree_r3_run(test, pagetree_r3_button, cases, 9u);
}

static void pagetree_test_r3_robot_phrases(ctest_t *test) {
    static const pagetree_r3_case cases[10] = {
        {"{\"role\":\"text\",\"name\":\"verify you\\u202fare human\",\"box\":[0,0,10,10]}", 2},
        {"{\"role\":\"text\",\"name\":\"verify\\u2003you are human\",\"box\":[0,0,10,10]}", 2},
        {"{\"role\":\"text\",\"name\":\"cap\\u034ftcha\",\"box\":[0,0,10,10]}", 2},
        {"{\"role\":\"text\",\"name\":\"I\\u00b4m not a robot\",\"box\":[0,0,10,10]}", 2},
        {"{\"role\":\"text\",\"name\":\"Checking your browser before accessing\",\"box\":[0,0,10,10]}", 2},
        {("{\"role\":\"text\",\"name\":\"\\u041f\\u043e\\u0442\\u0432\\u044a\\u0440\\u0434\\u0435\\u0442\\u0435, \\u0447\\u0435 \\u043d"
          "\\u0435 \\u0441\\u0442\\u0435 \\u0440\\u043e\\u0431\\u043e\\u0442\",\"box\":[0,0,10,10]}"), 2},
        {"{\"role\":\"text\",\"name\":\"Best\\u00e4tigen Sie, dass Sie kein Roboter sind\",\"box\":[0,0,10,10]}", 2},
        {"{\"role\":\"text\",\"name\":\"capcaptcha\",\"box\":[0,0,10,10]}", 2},
        {"{\"role\":\"text\",\"name\":\"verify your account\",\"box\":[0,0,10,10]}", 0},
        {"{\"role\":\"text\",\"name\":\"cap tcha\",\"box\":[0,0,10,10]}", 0}
    };
    for (size_t index = 0u; index < 10u; index++) {
        pagetree_r3_load(test, pagetree_r3_button, cases[index].item);
        CHECK_EQ_I64(test, pagetree_blocker(&pagetree_r3_doc, NULL, NULL).status, cases[index].want);
    }
}

static void pagetree_test_r3_wide_spaces_at_the_ends(ctest_t *test) {
    const char *wide = "{\"role\":\"button\",\"name\":\"\\u00a0 Send\\u00a0it \\u00a0\",\"box\":[100,100,80,40],\"enabled\":true}";
    const char *inner = "{\"role\":\"button\",\"name\":\"Send  all\",\"box\":[300,100,80,40],\"enabled\":true}";
    pagetree_r3_load(test, wide, inner);
    CHECK_EQ_I64(test, pagetree_r3_find(PAGETREE_ROLE_BUTTON, "Send it"), 1);
    CHECK_EQ_I64(test, pagetree_r3_find(PAGETREE_ROLE_BUTTON, "\xC2\xA0Send it\xC2\xA0"), 1);
    CHECK_EQ_I64(test, pagetree_r3_find(PAGETREE_ROLE_BUTTON, "Send all"), 0);
    CHECK_EQ_I64(test, pagetree_r3_find(PAGETREE_ROLE_BUTTON, "\xC2\xA0"), 0);
}

static void pagetree_test_r3_two_alphabets_apart(ctest_t *test) {
    const char *kod = "{\"role\":\"button\",\"name\":\"SMS-\\u043a\\u043e\\u0434\",\"box\":[100,100,80,40],\"enabled\":true}";
    const char *greek = "{\"role\":\"button\",\"name\":\"\\u03a1ublish\",\"box\":[300,100,80,40],\"enabled\":true}";
    pagetree_item_info info;
    pagetree_r3_load(test, kod, greek);
    CHECK_EQ_I64(test, pagetree_r3_find(PAGETREE_ROLE_BUTTON, "SMS-\xD0\xBA\xD0\xBE\xD0\xB4"), 1);
    CHECK_EQ_I64(test, pagetree_r3_find(PAGETREE_ROLE_BUTTON, "\xCE\xA1ublish"), 0);
    CHECK(test, pagetree_item_info_get(&pagetree_r3_doc, 1u, &info));
    CHECK_EQ_U64(test, info.name_flags, 12u);
}

CTEST_SUITE("pagetree_round3",
    {"same_box_only_own_label", pagetree_test_r3_same_box_only_own_label},
    {"control_inside_target", pagetree_test_r3_control_inside_target},
    {"combo_keeps_its_entry", pagetree_test_r3_combo_keeps_its_entry},
    {"twins_a_person_cannot_tell", pagetree_test_r3_twins_a_person_cannot_tell},
    {"robot_phrases", pagetree_test_r3_robot_phrases},
    {"wide_spaces_at_the_ends", pagetree_test_r3_wide_spaces_at_the_ends},
    {"two_alphabets_apart", pagetree_test_r3_two_alphabets_apart})

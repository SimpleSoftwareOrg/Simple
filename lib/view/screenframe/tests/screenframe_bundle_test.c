#include "ctest/ctest.h"
#include "lib/view/screenframe/screenframe.h"

enum { BUNDLE_TEXT_BYTES = 1024 };

static const char bundle_core[] = "c3001679d049a2bffa7a8a49d37f5e06fea24638f793241bd515bf8de723133d  jui.wasm\n";
static const char bundle_protocol[] = "432d7f3c6b6b18b360713153bb0db5a5f8cc1df18f525555bf4b43165a6d8f4a  protocol.wasm\n";
static const char bundle_fonts[] = "f17d77ce697ca663f0e32f0d6cdfe384575e20b64b8db916ac57559c038bcd1a  fonts/fonts.json\n";
static const char bundle_site[] = "8639f776c5352916922fb486daab02c225708dbce235e0fccb7df01ff99a48d2  catalogs/site.json\n";
static const char bundle_other[] = "0000000000000000000000000000000000000000000000000000000000000000";
static const char bundle_name[] = "608e96d6c10d6c0b50fcadced95817ffc9b481144b22dd128b11c474b115c6d9";
static screenframe_bundle bundle_got;

static bool bundle_of(const char *first, const char *second, const char *third, const char *fourth) {
    static char bytes[BUNDLE_TEXT_BYTES];
    core_buf_t text;
    (void)core_buf_init(&text, bytes, sizeof bytes);
    core_buf_put_str(&text, core_str_from_cstr(first));
    core_buf_put_str(&text, core_str_from_cstr(second));
    core_buf_put_str(&text, core_str_from_cstr(third));
    core_buf_put_str(&text, core_str_from_cstr(fourth));
    return screenframe_bundle_read(&bundle_got, (core_str_t){.ptr = bytes, .len = core_buf_len(&text)});
}

static bool bundle_is(const char *told) {
    return screenframe_bundle_is(&bundle_got, core_str_from_cstr(told));
}

static void t_the_name_is_made_from_the_four_files_that_draw(ctest_t *test) {
    CHECK(test, bundle_of(bundle_site, bundle_fonts, bundle_core, bundle_protocol));
    CHECK(test, bundle_is(bundle_name));
    CHECK(test, bundle_of(bundle_protocol, bundle_fonts, bundle_site, bundle_core));
    CHECK(test, bundle_is(bundle_name));
}

static void t_a_page_with_one_other_file_has_another_name(ctest_t *test) {
    static const char *const files[] = {"  jui.wasm\n", "  protocol.wasm\n", "  fonts/fonts.json\n", "  catalogs/site.json\n"};
    static const char *const own[] = {bundle_core, bundle_protocol, bundle_fonts, bundle_site};
    for (size_t index = 0; index < 4; index++) {
        static char bytes[BUNDLE_TEXT_BYTES];
        core_buf_t line;
        (void)core_buf_init(&line, bytes, sizeof bytes);
        core_buf_put_str(&line, core_str_from_cstr(bundle_other));
        core_buf_put_str(&line, core_str_from_cstr(files[index]));
        CHECK(test, bundle_of(core_buf_cstr(&line), own[(index + 1) % 4], own[(index + 2) % 4], own[(index + 3) % 4]));
        CHECK(test, !bundle_is(bundle_name));
    }
}

static void t_only_the_whole_name_counts(ctest_t *test) {
    CHECK(test, bundle_of(bundle_core, bundle_protocol, bundle_fonts, bundle_site));
    CHECK(test, !bundle_is(""));
    CHECK(test, !bundle_is("43def93c110e"));
    CHECK(test, !bundle_is("/ui/43def93c110e/"));
    CHECK(test, !screenframe_bundle_is(&bundle_got, (core_str_t){.ptr = bundle_name, .len = SCREENFRAME_BUNDLE_NAME - 1}));
    CHECK(test, !screenframe_bundle_is(&bundle_got, (core_str_t){0}));
}

static void t_a_list_that_is_not_whole_gives_no_name(ctest_t *test) {
    static const char *const lists[][4] = {
        {"", "", "", ""},
        {"", "", "", bundle_fonts},
        {bundle_core, bundle_protocol, bundle_fonts, ""},
        {bundle_core, bundle_protocol, "", bundle_site},
        {bundle_core, bundle_protocol, bundle_core, bundle_site},
        {bundle_core, bundle_protocol, "F17D77CE697CA663F0E32F0D6CDFE384575E20B64B8DB916AC57559C038BCD1A  fonts/fonts.json\n", bundle_site},
        {bundle_core, bundle_protocol, "f17d77ce  fonts/fonts.json\n", bundle_site},
    };
    for (size_t index = 0; index < sizeof lists / sizeof *lists; index++) {
        CHECK(test, !bundle_of(lists[index][0], lists[index][1], lists[index][2], lists[index][3]));
        CHECK(test, !bundle_is(bundle_name));
        CHECK(test, !screenframe_bundle_is(&bundle_got, (core_str_t){.ptr = bundle_got.name, .len = SCREENFRAME_BUNDLE_NAME}));
    }
    static char again[BUNDLE_TEXT_BYTES];
    core_buf_t twice;
    (void)core_buf_init(&twice, again, sizeof again);
    core_buf_put_str(&twice, core_str_from_cstr(bundle_fonts));
    core_buf_put_str(&twice, core_str_from_cstr(bundle_fonts));
    CHECK(test, !bundle_of(bundle_core, bundle_protocol, core_buf_cstr(&twice), bundle_site));
}

CTEST_SUITE("screenframe_bundle",
            {"the_name_is_made_from_the_four_files_that_draw", t_the_name_is_made_from_the_four_files_that_draw},
            {"a_page_with_one_other_file_has_another_name", t_a_page_with_one_other_file_has_another_name},
            {"only_the_whole_name_counts", t_only_the_whole_name_counts},
            {"a_list_that_is_not_whole_gives_no_name", t_a_list_that_is_not_whole_gives_no_name})

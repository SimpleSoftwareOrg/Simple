#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screenframe/tests/screenframe_kit.h"

enum { SIGNS_TEXT_BYTES = 131072 };

static screenframe_signs signs_list;

static bool signs_take(const char *file) {
    return screenframe_kit_read(&signs_list, core_str_from_cstr(file));
}

static bool signs_refused(const char *file) {
    static const screenframe_signs nothing;
    memset(&signs_list, 0x5A, sizeof signs_list);
    return !signs_take(file) && memcmp(&signs_list, &nothing, sizeof nothing) == 0;
}

static void signs_put(core_buf_t *room, const char *words) {
    core_buf_put_str(room, core_str_from_cstr(words));
}

static const char *signs_with(const char *faces) {
    static char file[SIGNS_TEXT_BYTES];
    core_buf_t room;
    (void)core_buf_init(&room, file, sizeof file);
    signs_put(&room, "{\"version\":1,\"drawnAsSpace\":[],\"drawnAsNothing\":[],\"drawnOnlyAtBreaks\":[],\"faces\":[");
    signs_put(&room, faces);
    signs_put(&room, "]}");
    return core_buf_cstr(&room);
}

static const char *signs_face_with(const char *ranges, const char *kerning) {
    static char face[SIGNS_TEXT_BYTES / 2];
    core_buf_t room;
    (void)core_buf_init(&room, face, sizeof face);
    signs_put(&room, "{\"family\":\"plain\",\"weight\":\"regular\",\"unitsPerEm\":1000,\"ranges\":[");
    signs_put(&room, ranges);
    signs_put(&room, "],\"maxKerning\":[");
    signs_put(&room, kerning);
    signs_put(&room, "]}");
    return signs_with(core_buf_cstr(&room));
}

static const char *signs_ranges(const char *ranges) {
    return signs_face_with(ranges, "");
}

static const char *signs_kerning(const char *kerning) {
    return signs_face_with("{\"first\":65,\"advances\":[500,0,4000]}", kerning);
}

static void t_the_list_is_read_whole(ctest_t *test) {
    CHECK(test, signs_take(screenframe_kit_file()));
    CHECK_EQ_U64(test, signs_list.face_count, 2);
    CHECK_EQ_U64(test, signs_list.blank_count, 10);
    CHECK_EQ_U64(test, signs_list.space_count, 4);
    CHECK_EQ_U64(test, signs_list.faces[0].span_count + signs_list.faces[1].span_count, signs_list.span_count);
}

static void t_widths_are_never_too_small(ctest_t *test) {
    static const char face[] = "{\"family\":\"plain\",\"weight\":\"regular\",\"unitsPerEm\":2048,"
                               "\"ranges\":[{\"first\":65,\"advances\":[1,2048,8192,0]}],\"maxKerning\":[]}";
    CHECK(test, signs_take(signs_with(face)));
    CHECK_EQ_U64(test, signs_list.widths[0], 5 + 20);
    CHECK_EQ_U64(test, signs_list.widths[1], 10000 + 20);
    CHECK_EQ_U64(test, signs_list.widths[2], 40000 + 20);
    CHECK_EQ_U64(test, signs_list.widths[3], 0);
}

static void t_kerning_makes_a_sign_wider(ctest_t *test) {
    CHECK(test, signs_take(signs_kerning("[65,30],[66,30],[67,1000]")));
    CHECK_EQ_U64(test, signs_list.widths[0], 5000 + 20 + 300);
    CHECK_EQ_U64(test, signs_list.widths[1], 0);
    CHECK_EQ_U64(test, signs_list.widths[2], 40000 + 20 + 10000);
}

static void t_kerning_must_be_sound(ctest_t *test) {
    static const char bare[] = "{\"family\":\"plain\",\"weight\":\"regular\",\"unitsPerEm\":1000,\"ranges\":[{\"first\":65,\"advances\":[500]}]}";
    CHECK(test, signs_take(signs_kerning("")));
    CHECK(test, signs_refused(signs_with(bare)));
    CHECK(test, signs_refused(signs_kerning("65")));
    CHECK(test, signs_refused(signs_kerning("[65]")));
    CHECK(test, signs_refused(signs_kerning("[65,-1]")));
    CHECK(test, signs_refused(signs_kerning("[65,1001]")));
    CHECK(test, signs_refused(signs_kerning("[64,30]")));
    CHECK(test, signs_refused(signs_kerning("[68,30]")));
    CHECK(test, signs_refused(signs_kerning("[67,1000],[67,1000]")));
}

static void t_a_file_cut_short_gives_no_list(ctest_t *test) {
    static const screenframe_signs nothing;
    const char *file = screenframe_kit_file();
    size_t whole = strlen(file) - 1;
    for (size_t count = 0; count < whole; count += 7) {
        CHECK(test, !screenframe_kit_read(&signs_list, (core_str_t){.ptr = file, .len = count}));
        CHECK(test, memcmp(&signs_list, &nothing, sizeof nothing) == 0);
    }
}

static const char signs_one_face[] = "\"faces\":[{\"family\":\"plain\",\"weight\":\"regular\",\"unitsPerEm\":1000,"
                                     "\"ranges\":[{\"first\":65,\"advances\":[500]}],\"maxKerning\":[]}]}";

static const char *signs_headed(const char *head) {
    static char file[512];
    core_buf_t room;
    (void)core_buf_init(&room, file, sizeof file);
    signs_put(&room, "{");
    signs_put(&room, head);
    signs_put(&room, signs_one_face);
    return core_buf_cstr(&room);
}

static void t_another_version_gives_no_list(ctest_t *test) {
    static const char *const versions[] = {"", "\"version\":0,", "\"version\":2,", "\"version\":\"1\",", "\"version\":1.0,", "\"version\":4294967297,"};
    static char head[256];
    core_buf_t room;
    CHECK(test, signs_take(signs_headed("\"version\":1,\"drawnAsSpace\":[],\"drawnAsNothing\":[],\"drawnOnlyAtBreaks\":[],")));
    for (size_t index = 0; index < sizeof versions / sizeof *versions; index++) {
        (void)core_buf_init(&room, head, sizeof head);
        signs_put(&room, versions[index]);
        signs_put(&room, "\"drawnAsSpace\":[],\"drawnAsNothing\":[],\"drawnOnlyAtBreaks\":[],");
        CHECK(test, signs_refused(signs_headed(core_buf_cstr(&room))));
    }
}

static void t_all_three_lists_of_blanks_must_be_there(ctest_t *test) {
    static const char *const heads[] = {
        "\"version\":1,\"drawnAsNothing\":[],\"drawnOnlyAtBreaks\":[],",
        "\"version\":1,\"drawnAsSpace\":[],\"drawnOnlyAtBreaks\":[],",
        "\"version\":1,\"drawnAsSpace\":[],\"drawnAsNothing\":[],",
        "\"version\":1,\"drawnAsSpace\":[],\"drawnAsNothing\":{},\"drawnOnlyAtBreaks\":[],",
        "\"version\":1,\"drawnAsSpace\":[],\"drawnAsNothing\":[[2,1]],\"drawnOnlyAtBreaks\":[],",
        "\"version\":1,\"drawnAsSpace\":[],\"drawnAsNothing\":[[1]],\"drawnOnlyAtBreaks\":[],",
        "\"version\":1,\"drawnAsSpace\":[],\"drawnAsNothing\":[[1,2,3]],\"drawnOnlyAtBreaks\":[],",
        "\"version\":1,\"drawnAsSpace\":[],\"drawnAsNothing\":[7],\"drawnOnlyAtBreaks\":[],",
        "\"version\":1,\"drawnAsSpace\":[],\"drawnAsNothing\":[],\"drawnOnlyAtBreaks\":[[1,1114112]],",
    };
    for (size_t index = 0; index < sizeof heads / sizeof *heads; index++) CHECK(test, signs_refused(signs_headed(heads[index])));
}

static void t_faces_must_be_sound(ctest_t *test) {
    static const char *const faces[] = {
        "",
        "{\"weight\":\"regular\",\"unitsPerEm\":1000,\"ranges\":[{\"first\":65,\"advances\":[500]}],\"maxKerning\":[]}",
        "{\"family\":\"\",\"weight\":\"regular\",\"unitsPerEm\":1000,\"ranges\":[{\"first\":65,\"advances\":[500]}],\"maxKerning\":[]}",
        "{\"family\":\"plain\",\"unitsPerEm\":1000,\"ranges\":[{\"first\":65,\"advances\":[500]}],\"maxKerning\":[]}",
        "{\"family\":\"plain\",\"weight\":400,\"unitsPerEm\":1000,\"ranges\":[{\"first\":65,\"advances\":[500]}],\"maxKerning\":[]}",
        "{\"family\":\"plain\",\"weight\":\"regular\",\"unitsPerEm\":0,\"ranges\":[{\"first\":65,\"advances\":[0]}],\"maxKerning\":[]}",
        "{\"family\":\"plain\",\"weight\":\"regular\",\"unitsPerEm\":1000,\"ranges\":[],\"maxKerning\":[]}",
        ("{\"family\":\"plain\",\"weight\":\"regular\",\"unitsPerEm\":1000,\"ranges\":[{\"first\":65,\"advances\":[500]}],\"maxKerning\":[]},"
         "{\"family\":\"plain\",\"weight\":\"regular\",\"unitsPerEm\":1000,\"ranges\":[{\"first\":66,\"advances\":[500]}],\"maxKerning\":[]}"),
    };
    for (size_t index = 0; index < sizeof faces / sizeof *faces; index++) CHECK(test, signs_refused(signs_with(faces[index])));
}

static void t_ranges_must_be_in_order(ctest_t *test) {
    static const char *const wrong[] = {
        "{\"first\":65,\"advances\":[500,500]},{\"first\":66,\"advances\":[500]}",
        "{\"first\":67,\"advances\":[500]},{\"first\":65,\"advances\":[500]}",
        "{\"first\":65,\"advances\":[]}",
        "{\"first\":65,\"advances\":[-1]}",
        "{\"first\":65,\"advances\":[4001]}",
        "{\"first\":65,\"advances\":500}",
        "{\"first\":1114111,\"advances\":[500,500]}",
        "{\"first\":1114112,\"advances\":[500]}",
    };
    CHECK(test, signs_take(signs_ranges("{\"first\":65,\"advances\":[500,500]},{\"first\":67,\"advances\":[500]}")));
    CHECK(test, signs_take(signs_ranges("{\"first\":1114111,\"advances\":[500]}")));
    for (size_t index = 0; index < sizeof wrong / sizeof *wrong; index++) CHECK(test, signs_refused(signs_ranges(wrong[index])));
}

static const char *signs_many(size_t count) {
    static char ranges[SIGNS_TEXT_BYTES / 2];
    core_buf_t room;
    (void)core_buf_init(&room, ranges, sizeof ranges);
    signs_put(&room, "{\"first\":65,\"advances\":[500");
    for (size_t index = 1; index < count; index++) signs_put(&room, ",500");
    signs_put(&room, "]}");
    return signs_ranges(core_buf_cstr(&room));
}

static void t_more_signs_than_room_give_no_list(ctest_t *test) {
    CHECK(test, signs_take(signs_many(SCREENFRAME_WIDTHS_MAX)));
    CHECK_EQ_U64(test, signs_list.width_count, SCREENFRAME_WIDTHS_MAX);
    CHECK(test, signs_refused(signs_many(SCREENFRAME_WIDTHS_MAX + 1)));
}

static void t_letters_are_known_only_for_this_page(ctest_t *test) {
    screenframe_letters letters = screenframe_kit_letters("regular");
    CHECK(test, screenframe_letters_known(&letters));
    letters.of_this_page = false;
    CHECK(test, !screenframe_letters_known(&letters));
    letters = screenframe_kit_letters("medium");
    CHECK(test, !screenframe_letters_known(&letters));
    letters = screenframe_kit_letters("regular");
    letters.family = core_str_from_cstr("plai");
    CHECK(test, !screenframe_letters_known(&letters));
    CHECK(test, !screenframe_letters_known(&(screenframe_letters){0}));
}

CTEST_SUITE("screenframe_signs", {"the_list_is_read_whole", t_the_list_is_read_whole},
            {"widths_are_never_too_small", t_widths_are_never_too_small},
            {"kerning_makes_a_sign_wider", t_kerning_makes_a_sign_wider},
            {"kerning_must_be_sound", t_kerning_must_be_sound},
            {"a_file_cut_short_gives_no_list", t_a_file_cut_short_gives_no_list},
            {"another_version_gives_no_list", t_another_version_gives_no_list},
            {"all_three_lists_of_blanks_must_be_there", t_all_three_lists_of_blanks_must_be_there},
            {"faces_must_be_sound", t_faces_must_be_sound},
            {"ranges_must_be_in_order", t_ranges_must_be_in_order},
            {"more_signs_than_room_give_no_list", t_more_signs_than_room_give_no_list},
            {"letters_are_known_only_for_this_page", t_letters_are_known_only_for_this_page})

#include "ctest/ctest.h"
#include "lib/view/findlist/tests/findlist_kit.h"

typedef struct typed_line {
    const char *typed;
    const char *rows;
} typed_line;

static const typed_line typed_lines[] = {
    {"stop rel", "Stop the release"},
    {"stop", "Stop the release, Stop a run, Pause the line"},
    {"STOP A RUN", "Stop a run"},
    {"rel", "Release to everybody, Stop the release, Send the release back"},
    {"release notes", "Release notes"},
    {"deploy", "Stop the release, Release to everybody"},
    {"back", "Send the release back"},
    {"re del", "Delete a request"},
    {"ma", "Machines"},
    {"m", "Machines, Cost"},
    {"überna", "Nachtschicht starten"},
    {"uber", "Nachtschicht starten, Übersicht Köln"},
    {"PRUF", "Abschluss prüfen"},
    {"strasse", "Straße sperren"},
    {"grös", "Größen"},
    {"koln übers", "Übersicht Köln"},
    {"СТОП", "Спри машината"},
    {"маши", "Спри машината, Машини"},
    {"емк", "Провери наличността"},
    {"каса", "Каса"}};

enum { TYPED_LINES = sizeof typed_lines / sizeof typed_lines[0] };

static bool typed_hits(const char *typed, const char *title) {
    findlist_action action = {.name = findlist_kit_text("one"), .title = findlist_kit_text(title), .right = FINDLIST_KIT_LEAD};
    findlist_lists lists = findlist_kit_actions(&action, 1);
    return findlist_kit_find(&lists, typed) && findlist_kit_rows.count == 1;
}

static void t_twenty_typed_texts_have_these_first_rows(ctest_t *test) {
    findlist_lists lists = findlist_kit_lists(&findlist_kit_lead);
    CHECK_EQ_U64(test, TYPED_LINES, 20);
    for (uint32_t index = 0; index < TYPED_LINES; index++) {
        CHECK(test, findlist_kit_find(&lists, typed_lines[index].typed));
        CHECK_EQ_STR(test, findlist_kit_titles(3), typed_lines[index].rows);
    }
}

static void t_only_the_beginning_of_a_word_counts(ctest_t *test) {
    CHECK(test, typed_hits("st", "Stop the release"));
    CHECK(test, typed_hits("lease", "Stop the lease"));
    CHECK(test, !typed_hits("lease", "Stop the release"));
    CHECK(test, !typed_hits("stops", "Stop the release"));
    CHECK(test, !typed_hits("stopthe", "Stop the release"));
}

static void t_every_typed_word_must_be_there(ctest_t *test) {
    CHECK(test, typed_hits("the st rel", "Stop the release"));
    CHECK(test, !typed_hits("stop rel now", "Stop the release"));
    CHECK(test, !typed_hits("now stop rel", "Stop the release"));
}

static void t_typed_words_may_begin_alike(ctest_t *test) {
    CHECK(test, typed_hits("rel re release r", "Release"));
    CHECK(test, typed_hits("stops stock sto", "Stock stops"));
    CHECK(test, !typed_hits("stop stock", "Stops"));
    CHECK(test, !typed_hits("stop stock", "Stock"));
    CHECK(test, !typed_hits("re rel", "Return"));
}

static void t_title_and_other_names_may_share_the_typed_words(ctest_t *test) {
    findlist_lists lists = findlist_kit_lists(&findlist_kit_lead);
    CHECK(test, findlist_kit_find(&lists, "cancel stop"));
    CHECK_EQ_STR(test, findlist_kit_titles(3), "Stop a run");
}

static void t_signs_part_words_and_do_not_count(ctest_t *test) {
    CHECK(test, typed_hits("  stop,rel ", "Stop: (the) release"));
    CHECK(test, typed_hits("mail", "E-Mail"));
    CHECK(test, typed_hits("cost", "Night\xE2\x80\x93" "cost"));
    CHECK(test, typed_hits("cost", "Night\xC2\xA0" "cost"));
    CHECK(test, typed_hits("cost", "Night\xE3\x80\x80" "cost"));
    CHECK(test, typed_hits("fire", "\xF0\x9F\x94\xA5" "fire"));
    CHECK(test, typed_hits("4", "Size 3\xC3\x97" "4"));
}

static void t_capitals_and_accents_make_no_difference(ctest_t *test) {
    static const typed_line same[] = {
        {"ЁЖ", "еж"},
        {"їжак", "ІЖАК"},
        {"ѝ", "Й"},
        {"Ѓ", "г"},
        {"Ќ", "к"},
        {"Ў", "у"},
        {"Љ", "љ"},
        {"Я", "я"},
        {"łódź", "Lodz"},
        {"ĳssel", "IJssel"},
        {"cœur", "COEUR"},
        {"ærø", "Aero"},
        {"þing", "THING"},
        {"STRA\xE1\xBA\x9E" "E", "Straße"},
        {"ștergeț", "sterget"},
        {"žluťoučký", "ZLUTOUCKY"}};
    for (uint32_t index = 0; index < sizeof same / sizeof same[0]; index++) {
        CHECK_EQ_STR(test, typed_hits(same[index].typed, same[index].rows) ? same[index].rows : "", same[index].rows);
    }
}

static void t_every_letter_has_its_plain_one(ctest_t *test) {
    static const typed_line same[] = {
        {"ÀÁÂÃÄÅÆÇÈÉÊËÌÍÎÏÐÑÒÓÔÕÖØÙÚÛÜÝÞßàáâãäåæçèéêëìíîïð",
         "aaaaaaaeceeeeiiiidnoooooouuuuythssaaaaaaaeceeeeiiiid"},
        {"ñòóôõöøùúûüýþÿĀāĂăĄąĆćĈĉĊċČčĎďĐđĒēĔĕĖėĘęĚěĜĝĞğĠġ",
         "noooooouuuuythyaaaaaaccccccccddddeeeeeeeeeegggggg"},
        {"ĢģĤĥĦħĨĩĪīĬĭĮįİıĲĳĴĵĶķĸĹĺĻļĽľĿŀŁłŃńŅņŇňŉŊŋŌōŎŏŐő",
         "gghhhhiiiiiiiiiiijijjjkkkllllllllllnnnnnnnnnoooooo"},
        {"ŒœŔŕŖŗŘřŚśŜŝŞşŠšŢţŤťŦŧŨũŪūŬŭŮůŰűŲųŴŵŶŷŸŹźŻżŽžſ",
         "oeoerrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs"},
        {"ЀЁЂЃЄЅІЇЈЉЊЋЌЍЎЏАБВГДЕЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ",
         "ееђгєѕііјљњћкиуџабвгдежзииклмнопрстуфхцчшщъыьэюя"},
        {"абвгдежзийклмнопрстуфхцчшщъыьэюяѐёђѓєѕіїјљњћќѝўџ",
         "абвгдежзииклмнопрстуфхцчшщъыьэюяееђгєѕііјљњћкиуџ"}};
    for (uint32_t index = 0; index < sizeof same / sizeof same[0]; index++) {
        CHECK(test, typed_hits(same[index].typed, same[index].rows));
        CHECK(test, typed_hits(same[index].rows, same[index].typed));
    }
}

static void t_a_letter_and_its_mark_may_come_apart(ctest_t *test) {
    CHECK(test, typed_hits("ko\xCC\x88ln", "Köln"));
    CHECK(test, typed_hits("Köln", "KO\xCC\x88LN"));
    CHECK(test, typed_hits("кра\xD0\xB8\xCC\x86", "край"));
    CHECK(test, typed_hits("abschluss", "Ab\xC2\xAD" "schluss"));
}

static void t_a_sharp_s_can_be_typed_in_halves(ctest_t *test) {
    CHECK(test, typed_hits("stras", "Straße"));
    CHECK(test, typed_hits("straß", "Strasse"));
    CHECK(test, !typed_hits("straß", "Strase"));
}

static void t_broken_bytes_match_no_letter(ctest_t *test) {
    CHECK(test, !typed_hits("s\xC3", "Stop"));
    CHECK(test, !typed_hits("\xFF", "Stop"));
    CHECK(test, !typed_hits("st\xD0op", "Stop"));
}

static void t_other_letters_stay_apart(ctest_t *test) {
    CHECK(test, !typed_hits("stop", "стоп"));
    CHECK(test, !typed_hits("и", "ы"));
    CHECK(test, typed_hits("λόγος", "λόγος"));
}

CTEST_SUITE("findlist_typed", {"twenty_typed_texts_have_these_first_rows", t_twenty_typed_texts_have_these_first_rows},
            {"only_the_beginning_of_a_word_counts", t_only_the_beginning_of_a_word_counts},
            {"every_typed_word_must_be_there", t_every_typed_word_must_be_there},
            {"typed_words_may_begin_alike", t_typed_words_may_begin_alike},
            {"title_and_other_names_may_share_the_typed_words", t_title_and_other_names_may_share_the_typed_words},
            {"signs_part_words_and_do_not_count", t_signs_part_words_and_do_not_count},
            {"capitals_and_accents_make_no_difference", t_capitals_and_accents_make_no_difference},
            {"every_letter_has_its_plain_one", t_every_letter_has_its_plain_one},
            {"a_letter_and_its_mark_may_come_apart", t_a_letter_and_its_mark_may_come_apart},
            {"a_sharp_s_can_be_typed_in_halves", t_a_sharp_s_can_be_typed_in_halves},
            {"broken_bytes_match_no_letter", t_broken_bytes_match_no_letter},
            {"other_letters_stay_apart", t_other_letters_stay_apart})

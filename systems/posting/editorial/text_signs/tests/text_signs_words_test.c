#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/text_signs/text_signs.h"

static const char *const WORDS_REFUSED[][2] = {
    {"line 1\r\nx\nDoors 22:00\xe2\x80\xa8" "Entry",
     "in line 3 after \"Doors 22:00\" (U+2028, a line break of another kind)."},
    {"ab\xe2\x80\x8b" "cd\xe2\x80\x8b\xe2\x80\x8e",
     "in line 1 after \"ab\" (U+200B, it shows as nothing), and 2 more after it."},
    {"a\n\xef\xbb\xbf" "b",
     "at the start of line 2 (U+FEFF, it shows as nothing)."},
    {"a\rb",
     "in line 1 after \"a\" (U+000D, a line break of an old kind)."},
    {"a\x07" "b",
     "in line 1 after \"a\" (U+0007, a control character)."},
    {"a\xc2\x85" "b",
     "in line 1 after \"a\" (U+0085, a line break of another kind)."},
    {"a\xc2\x9f" "b",
     "in line 1 after \"a\" (U+009F, a control character)."},
    {"a\xc2\xad" "b",
     "in line 1 after \"a\" (U+00AD, a soft hyphen)."},
    {"a\xe2\x80\xae" "b",
     "in line 1 after \"a\" (U+202E, it turns the reading direction)."},
    {"a\xe2\x81\xa9" "b",
     "in line 1 after \"a\" (U+2069, it turns the reading direction)."},
    {"a\xe2\x80\x8f" "b",
     "in line 1 after \"a\" (U+200F, it turns the reading direction)."},
    {"a\xe2\xa0\x80" "b",
     "in line 1 after \"a\" (U+2800, an empty braille sign)."},
    {"a\xe2\x80\xa9" "b",
     "in line 1 after \"a\" (U+2029, a line break of another kind)."},
    {"\xff" "a\xe2\x80\x8b" "b",
     "in line 1 after \"a\" (U+200B, it shows as nothing)."},
    {"\xff\xe2\x80\x8b" "b",
     "at the start of line 1 (U+200B, it shows as nothing)."},
    {"a\xf3\xa0\x81\xa7" "b",
     "in line 1 after \"a\" (U+E0067, it shows as nothing)."},
    {"a\tb\xe2\x80\x8b" "c",
     "in line 1 after \"a b\" (U+200B, it shows as nothing)."},
    {"0123456789abcdefghijklmnopqrstuvwxyz\xe2\x80\x8b",
     "in line 1 after \"cdefghijklmnopqrstuvwxyz\" (U+200B, it shows as nothing)."},
    {"\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96"
     "\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96"
     "\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xe2\x80\x8b",
     "in line 1 after "
     "\"\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96"
     "\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\xd0\x96\" (U+200B, it shows as nothing)."},
    {"go \xe2\x9d\xa4\xef\xb8\x8f\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x92\xbb\xe2\x80\xa8",
     "in line 1 after \"go \xe2\x9d\xa4\xf0\x9f\x91\xa9\xf0\x9f\x92\xbb\" (U+2028, a line break of another kind)."}};

static const char *const WORDS_UNSEEN[][2] = {
    {"plain\ntext",
     ""},
    {"a\nDress code\tblack\r\n\xe2\x80\x8b",
     "unseen: a tab in line 2 after \"Dress code\", and 2 more; they go out as they are. To take them out, call edit with the text without them.\n"},
    {"\tblack",
     "unseen: a tab at the start of line 1; it goes out as it is. To take it out, call edit with the text without it.\n"},
    {"a\r\nb",
     "unseen: a line end CR LF in line 1 after \"a\"; it goes out as it is. To take it out, call edit with the text without it.\n"},
    {"a\xe2\x80\xa8" "b\tc",
     "unseen: a sign nobody can see (U+2028, a line break of another kind) in line 1 after \"a\", and 1 more; they go out as they "
     "are. To take them out, call edit with the text without them.\n"}};

static const char *const WORDS_CHANGED[][2] = {
    {"a",
     ""},
    {"a\tb",
     "changed: 1 tab became a space.\n"},
    {"a\t\tb",
     "changed: 2 tabs became spaces.\n"},
    {"a\r\nb",
     "changed: 1 line end CR LF became a line break.\n"},
    {"a\tb\r\n\r\n",
     "changed: 1 tab became a space, 2 line ends CR LF became line breaks.\n"}};

static const char WORDS_LEAD[] = "Refused: the text has a sign that nobody can see, ";
static const char WORDS_HOW[] =
    " Nothing is stored. To get rid of it, delete the characters around that place, type them again by hand and send the text "
     "again; put a normal line break or a space where one is missing.";

static char words_room[1024];

static posting_view_buf words_open(void) {
    memset(words_room, 0, sizeof words_room);
    return (posting_view_buf){.data = words_room, .cap = sizeof words_room - 1u};
}

static void t_words_name_the_place_and_the_sign(ctest_t *test) {
    for (size_t row = 0; row < sizeof WORDS_REFUSED / sizeof WORDS_REFUSED[0]; row++) {
        const core_str_t text = core_str_from_cstr(WORDS_REFUSED[row][0]);
        const text_signs_found found = text_signs_look(text);
        const size_t lead = sizeof WORDS_LEAD - 1u;
        const size_t middle = strlen(WORDS_REFUSED[row][1]);
        posting_view_buf buf = words_open();
        text_signs_say_refused(&buf, text, &found);
        CHECK_EQ_U64(test, buf.used, lead + middle + sizeof WORDS_HOW - 1u);
        CHECK(test, memcmp(words_room, WORDS_LEAD, lead) == 0);
        CHECK_EQ_STR(test, words_room + lead + middle, WORDS_HOW);
        words_room[lead + middle] = '\0';
        CHECK_EQ_STR(test, words_room + lead, WORDS_REFUSED[row][1]);
        CHECK_EQ_U64(test, text_signs_look((core_str_t){words_room, lead + middle}).refused, 0u);
    }
}

static void t_words_of_a_stored_text(ctest_t *test) {
    for (size_t row = 0; row < sizeof WORDS_UNSEEN / sizeof WORDS_UNSEEN[0]; row++) {
        posting_view_buf buf = words_open();
        text_signs_say_unseen(&buf, core_str_from_cstr(WORDS_UNSEEN[row][0]));
        CHECK_EQ_STR(test, words_room, WORDS_UNSEEN[row][1]);
    }
}

static void t_words_of_a_changed_text(ctest_t *test) {
    for (size_t row = 0; row < sizeof WORDS_CHANGED / sizeof WORDS_CHANGED[0]; row++) {
        const text_signs_found found = text_signs_look(core_str_from_cstr(WORDS_CHANGED[row][0]));
        posting_view_buf buf = words_open();
        text_signs_say_changed(&buf, &found);
        CHECK_EQ_STR(test, words_room, WORDS_CHANGED[row][1]);
        text_signs_say_refused(&buf, core_str_from_cstr(WORDS_CHANGED[row][0]), &found);
        CHECK_EQ_STR(test, words_room, WORDS_CHANGED[row][1]);
    }
}

static void t_words_show_the_stored_text_whole_or_not_at_all(ctest_t *test) {
    posting_view_buf buf = words_open();
    buf.cap = 25u;
    text_signs_put_stored(&buf, core_str_from_cstr("a\nb c"));
    CHECK_EQ_STR(test, words_room, "The text as stored:\na\nb c");
    buf = words_open();
    buf.cap = 24u;
    text_signs_put_stored(&buf, core_str_from_cstr("a\nb c"));
    CHECK(test, buf.overflow && strstr(words_room, "as stored:") == NULL);
    buf = words_open();
    buf.overflow = true;
    text_signs_put_stored(&buf, core_str_from_cstr("a"));
    CHECK_EQ_STR(test, words_room, "The text as stored is too long for this answer: call show to read it.");
    buf = words_open();
    text_signs_put_stored(&buf, (core_str_t){WORDS_HOW, sizeof words_room});
    CHECK_EQ_STR(test, words_room, "The text as stored is too long for this answer: call show to read it.");
}

static void t_words_that_do_not_fit_say_so(ctest_t *test) {
    char small[8];
    posting_view_buf buf = {.data = small, .cap = sizeof small};
    text_signs_say_unseen(&buf, core_str_from_cstr("a\tb"));
    CHECK(test, buf.overflow && buf.used <= sizeof small);
}

CTEST_SUITE("text_signs_words",
            {"name_the_place_and_the_sign", t_words_name_the_place_and_the_sign},
            {"of_a_stored_text", t_words_of_a_stored_text},
            {"of_a_changed_text", t_words_of_a_changed_text},
            {"show_the_stored_text_whole_or_not_at_all", t_words_show_the_stored_text_whole_or_not_at_all},
            {"that_do_not_fit_say_so", t_words_that_do_not_fit_say_so})

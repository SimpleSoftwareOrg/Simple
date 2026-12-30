#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/rootanswer/rootanswer.h"
#include "lib/drv/rootanswer/tests/examples.h"

enum { EXAMPLES_LEAST = 10 };

static const char DIGEST[] = "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff";
static const char SERVED[] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
static const char WRITER[] = "ffeeddccbbaa99887766554433221100ffeeddccbbaa99887766554433221100";
static const char WHOLE[] = "application 1\nrunning 00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\n"
                            "served 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\nnumber 7\ntries 2\nends 1\nbegun 4096 12 77 "
                            "ffeeddccbbaa99887766554433221100ffeeddccbbaa99887766554433221100\nplace 1024 5 6 "
                            "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\nstate refused\nskipped 12\nsaid it holds no application\n";

static bool is_read(const char *text) {
    static rootanswer answer;
    return rootanswer_read(core_str_from_cstr(text), &answer);
}

static const char *written(const rootanswer *answer) {
    static char text[ROOTANSWER_TEXT_BYTES];
    core_buf_t line;
    memset(text, 0, sizeof text);
    if (!core_buf_init(&line, text, sizeof text)) return "";
    rootanswer_write(answer, &line);
    return text;
}

static void t_what_is_written_is_read(ctest_t *test) {
    static rootanswer answer;
    CHECK(test, rootanswer_read(core_str_from_cstr(WHOLE), &answer));
    CHECK_EQ_STR(test, answer.running, DIGEST);
    CHECK_EQ_STR(test, answer.served, SERVED);
    CHECK_EQ_U64(test, answer.skipped, 12);
    CHECK_EQ_U64(test, answer.number, 7);
    CHECK_EQ_U64(test, answer.tries, 2);
    CHECK_EQ_U64(test, answer.ends, 1);
    CHECK_EQ_U64(test, answer.begun.offset, 4096);
    CHECK_EQ_U64(test, answer.begun.group, 12);
    CHECK_EQ_U64(test, answer.begun.crc, 77);
    CHECK_EQ_STR(test, answer.begun.digest, WRITER);
    CHECK_EQ_U64(test, answer.place.offset, 1024);
    CHECK_EQ_STR(test, answer.place.digest, SERVED);
    CHECK_EQ_I64(test, answer.state, ROOTANSWER_REFUSED);
    CHECK_EQ_STR(test, answer.sentence, "it holds no application");
    CHECK_EQ_STR(test, written(&answer), WHOLE);
}

static void t_nothing_runs_yet(ctest_t *test) {
    static const char EMPTY[] = "application 1\nrunning none\nserved none\nnumber 0\ntries 0\nends 0\nbegun none\nplace none\nstate none\nskipped 0\nsaid \n";
    static rootanswer answer;
    CHECK_EQ_STR(test, written(&answer), EMPTY);
    CHECK(test, rootanswer_read(core_str_from_cstr(EMPTY), &answer));
    CHECK_EQ_STR(test, answer.running, "");
}

static void t_what_is_not_whole_is_not_read(ctest_t *test) {
    static const char *const broken[] = {
        "", "application 2\nrunning none\nserved none\nnumber 0\ntries 0\nends 0\nbegun none\nplace none\nstate none\nskipped 0\nsaid \n",
        "application 1\nrunning 00\nserved none\nnumber 0\ntries 0\nends 0\nbegun none\nplace none\nstate none\nskipped 0\nsaid \n",
        "application 1\nrunning none\nserved none\nnumber x\ntries 0\nends 0\nbegun none\nplace none\nstate none\nskipped 0\nsaid \n",
        "application 1\nrunning none\nserved none\nnumber 0\ntries\nends 0\nbegun none\nplace none\nstate none\nskipped 0\nsaid \n",
        "application 1\nrunning none\nserved none\nnumber 0\ntries 0\nends 0\nbegun none\nplace none\nstate odd\nskipped 0\nsaid \n",
        "application 1\nrunning none\nserved none\nnumber 0\ntries 0\nends 0\nbegun none\nplace none\nstate none\nskipped 0\nsaid \nmore\n",
        "application 1\nrunning none\nserved none\nnumber 0\ntries 0\nends 0\nbegun none\nplace none\nstate none\nskipped 0\nsaid ",
        "application 1\nrunning none\nserved none\nnumber 0\ntries 0\nends 0\nstate none\nskipped 0\nsaid \n",
        "application 1\nrunning none\nserved none\nnumber 0\ntries 0\nends 0\nbegun 4096\nplace none\nstate none\nskipped 0\nsaid \n",
        "application 1\nrunning none\nserved none\nnumber 0\ntries 0\nends 0\nbegun 4096 12\nplace none\nstate none\nskipped 0\nsaid \n",
        "application 1\nrunning none\nserved none\nnumber 0\ntries 0\nends 0\nbegun 4096 12 4294967296 "
        "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\nplace none\nstate none\nskipped 0\nsaid \n",
        "application 1\nrunning none\nserved none\nnumber 0\ntries 0\nends 0\nbegun 0 0 0 "
        "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\nplace none\nstate none\nskipped 0\nsaid \n",
        "application 1\nrunning none\nserved none\nnumber 0\ntries 0\nends 0\nbegun 4096 12 77\nplace none\nstate none\nskipped 0\nsaid \n",
        "application 1\nrunning none\nserved none\nnumber 0\ntries 0\nends 0\nbegun 4096 12 77 0011\nplace none\nstate none\nskipped 0\nsaid \n",
        "application 1\nrunning none\nnumber 0\ntries 0\nends 0\nbegun none\nplace none\nstate none\nskipped 0\nsaid \n",
        "application 1\nrunning none\nserved 00\nnumber 0\ntries 0\nends 0\nbegun none\nplace none\nstate none\nskipped 0\nsaid \n",
        "application 1\nrunning none\nserved none\nnumber 0\ntries 0\nends 0\nbegun none\nplace none\nstate none\nsaid \n",
        "application 1\nrunning none\nserved none\nnumber 0\ntries 0\nends 0\nbegun none\nplace none\nstate none\nskipped x\nsaid \n",
        "application 1\nrunning none\nserved none\nnumber 0\ntries 0\nends 0\nbegun none\nstate none\nskipped 0\nsaid \n",
        "application 1\nrunning none\nserved none\nnumber 0\ntries 0\nbegun none\nplace none\nstate none\nskipped 0\nsaid \n"};
    for (size_t index = 0; index < sizeof broken / sizeof broken[0]; index++) CHECK(test, !is_read(broken[index]));
}

static void t_a_sentence_stays_on_its_line(ctest_t *test) {
    static char sentence[ROOTANSWER_SENTENCE_BYTES * 2];
    static rootanswer answer = {.number = 1};
    rootanswer_say(&answer, "one\ntwo");
    CHECK_EQ_STR(test, answer.sentence, "one two");
    memset(sentence, 'x', sizeof sentence - 1u);
    rootanswer_say(&answer, sentence);
    CHECK_EQ_U64(test, strlen(answer.sentence), ROOTANSWER_SENTENCE_BYTES - 1u);
    CHECK(test, is_read(written(&answer)));
}

static void t_the_examples_are_read_as_they_say(ctest_t *test) {
    static rootanswer answer;
    example one;
    uint32_t place = 0;
    uint32_t count = 0;
    for (; example_next(&place, "answer", &one); count++) {
        CHECK_EQ_I64(test, rootanswer_read(one.text, &answer), one.good);
        CHECK(test, !one.good || core_str_eq(core_str_from_cstr(written(&answer)), one.text));
    }
    CHECK(test, count >= EXAMPLES_LEAST);
}

CTEST_SUITE("rootanswer",
            {"what_is_written_is_read", t_what_is_written_is_read},
            {"nothing_runs_yet", t_nothing_runs_yet},
            {"what_is_not_whole_is_not_read", t_what_is_not_whole_is_not_read},
            {"a_sentence_stays_on_its_line", t_a_sentence_stays_on_its_line},
            {"the_examples_are_read_as_they_say", t_the_examples_are_read_as_they_say})

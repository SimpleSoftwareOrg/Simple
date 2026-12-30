#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/projectarg/projectarg.h"

enum { ROOM = 16384, WORDS = 1024, SECOND = 2, UNKNOWN = 7 };

typedef struct arg_case {
    const char *arguments;
    uint32_t project;
    const char *failure;
} arg_case;

static const char wrong[] = "project must be the name of a project or its number, from 1 to 999; leave it out for project 1";
static const char unknown[] = "there is no such project; the projects are: Clock (1), Kettle (2)";

static const arg_case known_cases[] = {
    {"{}", PROJECTARG_FIRST, ""},
    {"{\"project\":2}", SECOND, ""},
    {"{\"project\":\"Kettle\"}", SECOND, ""},
    {"{\"project\":\"Clock\"}", PROJECTARG_FIRST, ""},
    {"{\"project\":7}", UNKNOWN, unknown},
    {"{\"project\":\"Cup\"}", 0, unknown},
    {"{\"project\":\"\"}", 0, unknown},
    {"{\"project\":0}", PROJECTARG_FIRST, wrong},
    {"{\"project\":1000}", PROJECTARG_FIRST, wrong},
    {"{\"project\":[2]}", PROJECTARG_FIRST, wrong},
};

static _Alignas(16) unsigned char arena_room[ROOM];
static char words[WORDS];
static project_book book;
static core_arena_t arena;
static core_buf_t text;
static uint32_t project;

static void add(uint32_t number, const char *name) {
    project_row *row = &book.rows[book.count];
    row->facts = (project_set){.project = number, .name_bytes = strlen(name) & UINT16_MAX, .state = PROJECT_OPEN};
    memcpy(row->name, name, row->facts.name_bytes);
    book.count++;
}

static void two_projects(void) {
    memset(&book, 0, sizeof book);
    add(PROJECTARG_FIRST, "Clock");
    add(SECOND, "Kettle");
}

static const project_row *read_from(const char *arguments, const project_book *projects) {
    args_reader reader;
    project = UINT32_MAX;
    (void)core_arena_init(&arena, arena_room, sizeof arena_room);
    (void)core_buf_init(&text, words, sizeof words);
    if (!args_open(&reader, &arena, core_str_from_cstr(arguments), &text)) return NULL;
    return projectarg_read(&reader, projects, &project);
}

static void t_a_name_or_a_number_finds_the_project(ctest_t *test) {
    two_projects();
    for (size_t index = 0; index < sizeof known_cases / sizeof known_cases[0]; index++) {
        const arg_case *one = &known_cases[index];
        const project_row *row = read_from(one->arguments, &book);
        CHECK_EQ_STR(test, core_buf_cstr(&text), one->failure);
        if (one->failure[0] != 0) continue;
        CHECK(test, row != NULL && row->facts.project == one->project);
        CHECK_EQ_U64(test, project, one->project);
    }
}

static void t_an_empty_book_takes_each_number_and_no_name(ctest_t *test) {
    memset(&book, 0, sizeof book);
    CHECK(test, read_from("{\"project\":7}", &book) == NULL && project == UNKNOWN);
    CHECK_EQ_STR(test, core_buf_cstr(&text), "");
    CHECK(test, read_from("{\"project\":7}", NULL) == NULL && project == UNKNOWN);
    CHECK_EQ_STR(test, core_buf_cstr(&text), "");
    (void)read_from("{\"project\":\"Clock\"}", &book);
    CHECK_EQ_STR(test, core_buf_cstr(&text), "there is no such project");
}

static void t_a_closed_project_is_said_to_be_closed(ctest_t *test) {
    static const char closed[] = "the project Kettle (2) is closed; only its number names it now";
    two_projects();
    book.rows[1].facts.state = PROJECT_CLOSED;
    CHECK(test, read_from("{\"project\":\"Kettle\"}", &book) == NULL);
    CHECK_EQ_STR(test, core_buf_cstr(&text), closed);
    CHECK(test, read_from("{\"project\":\"kETTLE\"}", &book) == NULL);
    CHECK_EQ_STR(test, core_buf_cstr(&text), closed);
    CHECK(test, read_from("{\"project\":2}", &book) == &book.rows[1]);
    CHECK_EQ_STR(test, core_buf_cstr(&text), "");
    CHECK(test, read_from("{\"project\":\"Cup\"}", &book) == NULL);
    CHECK_EQ_STR(test, core_buf_cstr(&text), "there is no such project; the projects are: Clock (1), Kettle (2, closed)");
    add(UNKNOWN, "Kettle");
    CHECK(test, read_from("{\"project\":\"Kettle\"}", &book) == &book.rows[2]);
    CHECK_EQ_U64(test, project, UNKNOWN);
}

static void t_hidden_characters_of_a_name_are_shown(ctest_t *test) {
    two_projects();
    add(UNKNOWN, "Cu\np\x1b[2J\xe2\x80\xae\x7f");
    (void)read_from("{\"project\":9}", &book);
    CHECK_EQ_STR(test, core_buf_cstr(&text), "there is no such project; the projects are: Clock (1), Kettle (2), Cu?p?[2J???? (7)");
}

CTEST_SUITE("projectarg",
            {"a_closed_project_is_said_to_be_closed", t_a_closed_project_is_said_to_be_closed},
            {"hidden_characters_of_a_name_are_shown", t_hidden_characters_of_a_name_are_shown},
            {"a_name_or_a_number_finds_the_project", t_a_name_or_a_number_finds_the_project},
            {"an_empty_book_takes_each_number_and_no_name", t_an_empty_book_takes_each_number_and_no_name})

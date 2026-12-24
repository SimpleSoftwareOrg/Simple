#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/agentrow/agentrow.h"

#define TEST_PROMPT                                                                                                \
    "Your task is in the file /work/brief.md. Read all of it with your file tool first, then do exactly what it " \
    "says."

enum { TEST_WORDS = 16 };

typedef struct agentrow_wanted {
    const char *name;
    const char *program;
    const char *start[TEST_WORDS];
    const char *go_on[TEST_WORDS];
    const char *environment[TEST_WORDS];
} agentrow_wanted;

static const agentrow_wanted test_wanted[] = {
    {
        "Claude Code",
        "claude",
        {"-p", TEST_PROMPT, "--verbose", "--output-format", "stream-json", "--permission-mode", "dontAsk", "--model",
         "maker/model:1", "--settings", "/work/settings.json"},
        {"-p", TEST_PROMPT, "--verbose", "--output-format", "stream-json", "--permission-mode", "dontAsk", "--model",
         "maker/model:1", "--settings", "/work/settings.json", "--resume", "session_7"},
        {NULL},
    },
    {
        "Antigravity",
        "agy",
        {"-p", TEST_PROMPT, "--output-format", "stream-json", "--no-server", "--dangerously-skip-permissions",
         "--settings", "/work/settings.json", "--model", "maker/model:1"},
        {"-p", TEST_PROMPT, "--output-format", "stream-json", "--no-server", "--dangerously-skip-permissions",
         "--settings", "/work/settings.json", "--model", "maker/model:1", "--conversation", "session_7"},
        {NULL},
    },
    {
        "OpenCode",
        "opencode",
        {"run", "--standalone", "--auto", "--format", "json", "-m", "maker/model:1", TEST_PROMPT},
        {"run", "--standalone", "--auto", "--format", "json", "-m", "maker/model:1", "-s", "session_7", TEST_PROMPT},
        {"OPENCODE_CONFIG=/work/settings.json"},
    },
};

static const char *const test_slots[] = {"{prompt}", "{model}", "{settings}", "{session}"};
static char test_room[AGENTROW_LIST_MAX];
static char test_long[AGENTROW_VALUE_MAX + 1];
static core_buf_t test_buf;

static agentrow_job agentrow_test_job(bool go_on) {
    return (agentrow_job){
        .brief = core_str_from_cstr("/work/brief.md"),
        .model = core_str_from_cstr("maker/model:1"),
        .settings = core_str_from_cstr("/work/settings.json"),
        .session = core_str_from_cstr(go_on ? "session_7" : ""),
        .go_on = go_on,
    };
}

static core_str_t *agentrow_test_value(agentrow_job *job, uint32_t place) {
    core_str_t *values[] = {&job->brief, &job->model, &job->settings, &job->session};
    return values[place];
}

static bool agentrow_test_words(const agentrow *row, const agentrow_job *job) {
    return core_buf_init(&test_buf, test_room, sizeof test_room) && agentrow_words(&test_buf, row, job);
}

static bool agentrow_test_environment(const agentrow *row, const agentrow_job *job) {
    return core_buf_init(&test_buf, test_room, sizeof test_room) && agentrow_environment(&test_buf, row, job);
}

static void agentrow_test_same(ctest_t *test, const char *const *wanted) {
    core_str_t list = core_buf_str(&test_buf);
    size_t used = 0;
    for (uint32_t place = 0; place < TEST_WORDS && wanted[place] != NULL; place++) {
        CHECK(test, used < list.len);
        CHECK_EQ_STR(test, list.ptr + used, wanted[place]);
        used += strlen(list.ptr + used) + 1u;
    }
    CHECK_EQ_U64(test, used, list.len);
}

static void agentrow_test_expected(ctest_t *test) {
    agentrow_job start = agentrow_test_job(false);
    agentrow_job go_on = agentrow_test_job(true);
    uint32_t place = 0;
    for (; place < sizeof test_wanted / sizeof test_wanted[0]; place++) {
        const agentrow *row = agentrow_at(place);
        const agentrow_wanted *wanted = &test_wanted[place];
        CHECK(test, row != NULL);
        if (!(row != NULL)) {
            return;
        }
        CHECK_EQ_STR(test, row->name, wanted->name);
        CHECK_EQ_STR(test, row->program, wanted->program);
        CHECK(test, agentrow_test_words(row, &start));
        agentrow_test_same(test, wanted->start);
        CHECK(test, agentrow_test_words(row, &go_on));
        agentrow_test_same(test, wanted->go_on);
        CHECK(test, agentrow_test_environment(row, &start));
        agentrow_test_same(test, wanted->environment);
        CHECK(test, agentrow_test_environment(row, &go_on));
        agentrow_test_same(test, wanted->environment);
    }
    CHECK(test, agentrow_at(place) == NULL);
}

static void agentrow_test_refused(ctest_t *test) {
    static const char *const bad[] = {
        "-", "-x", "--settings=/x", "${x}", "$HOME", "{model}", "a b", " a", "a\nb", "a\n", "a=b", "a;b", "a\"b", "",
    };
    memset(test_long, 'a', sizeof test_long);
    for (uint32_t place = 0; place < 4u; place++) {
        agentrow_job job = agentrow_test_job(true);
        for (size_t row = 0; row < sizeof bad / sizeof bad[0]; row++) {
            *agentrow_test_value(&job, place) = core_str_from_cstr(bad[row]);
            CHECK(test, !agentrow_test_words(agentrow_at(0), &job));
            CHECK(test, !agentrow_test_environment(agentrow_at(2), &job));
        }
        *agentrow_test_value(&job, place) = (core_str_t){test_long, AGENTROW_VALUE_MAX + 1u};
        CHECK(test, !agentrow_test_words(agentrow_at(0), &job));
        *agentrow_test_value(&job, place) = (core_str_t){test_long, AGENTROW_VALUE_MAX};
        CHECK(test, agentrow_test_words(agentrow_at(0), &job));
        *agentrow_test_value(&job, place) = (core_str_t){NULL, 1};
        CHECK(test, !agentrow_test_words(agentrow_at(0), &job));
    }
}

static void agentrow_test_every_byte(ctest_t *test) {
    static const char plain[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._/:-";
    agentrow_job job = agentrow_test_job(false);
    char value[2] = {'a', '\0'};
    job.model = (core_str_t){value, sizeof value};
    for (uint32_t byte = 0; byte < 256u; byte++) {
        bool wanted = byte != 0u && strchr(plain, (int)byte) != NULL;
        value[1] = (char)(uint8_t)byte;
        CHECK_EQ_I64(test, agentrow_test_words(agentrow_at(0), &job), wanted);
    }
}

static void agentrow_test_no_session(ctest_t *test) {
    for (uint32_t place = 0; agentrow_at(place) != NULL; place++) {
        agentrow_job job = agentrow_test_job(false);
        job.go_on = true;
        CHECK(test, !agentrow_test_words(agentrow_at(place), &job));
        CHECK(test, !agentrow_test_environment(agentrow_at(place), &job));
    }
}

static void agentrow_test_forgotten_session(ctest_t *test) {
    for (uint32_t place = 0; agentrow_at(place) != NULL; place++) {
        agentrow_job job = agentrow_test_job(true);
        job.go_on = false;
        CHECK(test, !agentrow_test_words(agentrow_at(place), &job));
    }
}

static size_t agentrow_test_slot(const char *text) {
    for (size_t place = 0; place < sizeof test_slots / sizeof test_slots[0]; place++) {
        if (strncmp(text, test_slots[place], strlen(test_slots[place])) == 0) {
            return strlen(test_slots[place]);
        }
    }
    return 0;
}

static bool agentrow_test_list_holds(const char *const *list, const char *slot) {
    bool holds = false;
    for (size_t place = 0; list[place] != NULL; place++) {
        holds = holds || strstr(list[place], slot) != NULL;
    }
    return holds;
}

static void agentrow_test_known_slots(ctest_t *test, const char *const *list) {
    CHECK(test, list != NULL);
    if (!(list != NULL)) {
        return;
    }
    for (size_t place = 0; list[place] != NULL; place++) {
        const char *open = strchr(list[place], '{');
        CHECK(test, list[place][0] != '\0');
        while (open != NULL) {
            size_t length = agentrow_test_slot(open);
            CHECK(test, length > 0u);
            open = strchr(open + (length > 0u ? length : 1u), '{');
        }
    }
}

static void agentrow_test_longest(ctest_t *test, const agentrow *row) {
    core_str_t value = {test_long, AGENTROW_VALUE_MAX};
    agentrow_job job = {value, value, value, value, true};
    CHECK(test, agentrow_test_words(row, &job));
    CHECK(test, agentrow_test_environment(row, &job));
}

static bool agentrow_test_named(const agentrow *row) {
    return row->name != NULL && row->name[0] != '\0' && row->program != NULL && row->program[0] != '\0';
}

static void agentrow_test_complete(ctest_t *test) {
    memset(test_long, 'a', sizeof test_long);
    for (uint32_t place = 0; agentrow_at(place) != NULL; place++) {
        const agentrow *row = agentrow_at(place);
        CHECK(test, agentrow_test_named(row));
        agentrow_test_known_slots(test, row->start);
        agentrow_test_known_slots(test, row->go_on);
        agentrow_test_known_slots(test, row->environment);
        CHECK(test, agentrow_test_list_holds(row->start, "{prompt}"));
        CHECK(test, agentrow_test_list_holds(row->go_on, "{prompt}"));
        CHECK(test, agentrow_test_list_holds(row->go_on, "{session}"));
        CHECK(test, !agentrow_test_list_holds(row->start, "{session}"));
        agentrow_test_longest(test, row);
    }
}

static void agentrow_test_unknown_slot(ctest_t *test) {
    static const char *const bad[] = {"{brief}", "{", "{model", "{}", "{Model}", "x{model}{other}"};
    agentrow_job job = agentrow_test_job(true);
    for (size_t place = 0; place < sizeof bad / sizeof bad[0]; place++) {
        const char *list[] = {"first", bad[place], NULL};
        agentrow row = {.name = "any", .program = "any", .start = list, .go_on = list, .environment = list};
        CHECK(test, !agentrow_test_words(&row, &job));
        CHECK(test, !agentrow_test_environment(&row, &job));
        CHECK_EQ_U64(test, core_buf_len(&test_buf), 0);
    }
}

static void agentrow_test_short_room(ctest_t *test) {
    agentrow_job job = agentrow_test_job(true);
    size_t length;
    CHECK(test, agentrow_test_words(agentrow_at(0), &job));
    length = core_buf_len(&test_buf);
    for (size_t room = 2; room < length + 2u; room++) {
        CHECK(test, core_buf_init(&test_buf, test_room, room));
        core_buf_put_char(&test_buf, 'x');
        CHECK(test, !agentrow_words(&test_buf, agentrow_at(0), &job));
        CHECK_EQ_STR(test, core_buf_cstr(&test_buf), "x");
        CHECK(test, core_buf_len(&test_buf) == 1u && !core_buf_overflow(&test_buf));
    }
    CHECK(test, core_buf_init(&test_buf, test_room, length + 2u));
    core_buf_put_char(&test_buf, 'x');
    CHECK(test, agentrow_words(&test_buf, agentrow_at(0), &job));
    CHECK_EQ_U64(test, core_buf_len(&test_buf), length + 1u);
}

static void agentrow_test_nothing_given(ctest_t *test) {
    agentrow_job job = agentrow_test_job(false);
    CHECK(test, !agentrow_words(NULL, agentrow_at(0), &job));
    CHECK(test, !agentrow_test_words(NULL, &job));
    CHECK(test, !agentrow_test_words(agentrow_at(0), NULL));
    CHECK(test, !agentrow_environment(NULL, agentrow_at(0), &job));
    CHECK(test, !agentrow_test_environment(NULL, &job));
    CHECK(test, !agentrow_test_environment(agentrow_at(0), NULL));
}

CTEST_SUITE(
    "agentrow_words",
    {"every_row_gives_the_expected_words", agentrow_test_expected},
    {"a_value_that_could_be_an_option_or_a_variable_is_refused", agentrow_test_refused},
    {"only_the_named_bytes_are_accepted", agentrow_test_every_byte},
    {"going_on_without_a_session_is_refused", agentrow_test_no_session},
    {"a_session_without_going_on_is_refused", agentrow_test_forgotten_session},
    {"rows_are_complete", agentrow_test_complete},
    {"an_unknown_slot_is_refused", agentrow_test_unknown_slot},
    {"a_list_that_does_not_fit_changes_nothing", agentrow_test_short_room},
    {"nothing_given_is_refused", agentrow_test_nothing_given})

#include <stdio.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/handback/handback.h"
#include "apps/factory/handback/src/handback_facts.h"
#include "ctest/ctest.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"

extern FILE *fmemopen(void *room, size_t bytes, const char *mode);

enum { SAY_TEXT = 4096, SAY_COUNT = 7 };

static char said[SAY_TEXT];
static evhandback_report report;
static const evhost_skip_kind say_skip = {.system = FACTORY_TASK, .kind = SCREEN_PRESSED};
static run_ledger_book ledger;
static task_book tasks;
static evhandback_answer first;
static evhandback_answer second;

static const char *held_words = "";

static bool say(const handback_plan *plan) {
    FILE *file = fmemopen(NULL, sizeof said, "w+");
    size_t used;
    if (file == NULL || !handback_say(file, plan, &report, held_words)) return false;
    rewind(file);
    used = fread(said, 1, sizeof said - 1u, file);
    said[used] = '\0';
    return fclose(file) == 0;
}

static void skipped_words(ctest_t *test) {
    handback_plan plan = handback_today;
    report.verdict = EVHANDBACK_CAN_GO_BACK;
    report.skipped_kind_count = 1;
    report.skipped_kinds[0] = (evhost_skipped){.system = FACTORY_TASK, .kind = SCREEN_PRESSED, .count = SAY_COUNT};
    CHECK(test, say(&plan));
    CHECK(test, strstr(said, "screen.pressed") != NULL && strstr(said, ": 7 records, NOT ALLOWED to be skipped") != NULL);
    plan.skips = &say_skip;
    plan.skip_count = 1;
    CHECK(test, say(&plan));
    CHECK(test, strstr(said, ": 7 records, may be skipped") != NULL && strstr(said, "NOT ALLOWED") == NULL);
}

static bool says_first(const char *words) {
    const char *found = strstr(said, words);
    const char *line = strchr(said, 0x0A);
    return found != NULL && line != NULL && found < line;
}

static void advice_words(ctest_t *test) {
    held_words = "project 1 JUI is held by a person";
    report.verdict = EVHANDBACK_DIFFERENT;
    report.question = HANDBACK_LEDGER;
    CHECK(test, say(&handback_today) && says_first("; project 1 JUI is held by a person: open it and lift every hold first"));
    report.question = HANDBACK_TASKS;
    CHECK(test, say(&handback_today) && strstr(said, "lift every hold") == NULL);
    report.question = HANDBACK_LEDGER;
    report.verdict = EVHANDBACK_CANNOT_READ;
    CHECK(test, say(&handback_today) && strstr(said, "lift every hold") == NULL);
    held_words = "";
    report.verdict = EVHANDBACK_DIFFERENT;
    CHECK(test, say(&handback_today) && strstr(said, "lift every hold") == NULL);
}

static bool answers_as_open(const project_book *book) {
    evhandback_answer open;
    evhandback_answer now;
    memset(&open, 0, sizeof open);
    memset(&now, 0, sizeof now);
    return handback_ledger(&ledger, NULL, &open) && handback_ledger(&ledger, book, &now) && memcmp(&open, &now, sizeof open) == 0;
}

static void every_hold_counts(ctest_t *test) {
    static project_book book;
    memset(&book, 0, sizeof book);
    book.count = 3;
    for (uint32_t row = 0; row < book.count; row++) {
        book.rows[row].facts.project = row + 1u;
        book.rows[row].facts.state = PROJECT_OPEN;
    }
    CHECK(test, answers_as_open(&book));
    for (uint32_t place = 0; place < book.count * PROJECT_HOLDERS; place++) {
        project_hold *hold = &book.rows[place / PROJECT_HOLDERS].holds[place % PROJECT_HOLDERS];
        hold->held = 1;
        CHECK(test, !answers_as_open(&book));
        hold->held = 0;
    }
    for (uint32_t row = 0; row < book.count; row++) {
        book.rows[row].facts.state = PROJECT_CLOSED;
        CHECK(test, !answers_as_open(&book));
        book.rows[row].facts.state = PROJECT_OPEN;
    }
    CHECK(test, answers_as_open(&book));
}

static void held_projects(ctest_t *test) {
    static project_book book;
    static char words[SAY_TEXT];
    CHECK(test, !handback_held(NULL, words, sizeof words));
    CHECK(test, handback_held(&book, words, sizeof words) && words[0] == 0);
    book.count = 2;
    for (uint32_t row = 0; row < book.count; row++) {
        book.rows[row].facts.project = row + 1u;
        book.rows[row].facts.state = PROJECT_OPEN;
        book.rows[row].facts.name_bytes = 1;
        book.rows[row].name[0] = 'a';
    }
    CHECK(test, handback_held(&book, words, sizeof words) && words[0] == 0);
    book.rows[1].holds[PROJECT_BY_RELEASE - 1].held = 1;
    book.rows[1].holds[PROJECT_BY_LIMIT - 1].held = 1;
    CHECK(test, handback_held(&book, words, sizeof words));
    CHECK_EQ_STR(test, words, "project 2 a is held by the release and by a limit");
    book.rows[0].facts.state = PROJECT_CLOSED;
    book.rows[0].holds[PROJECT_BY_PERSON - 1].held = 1;
    CHECK(test, handback_held(&book, words, sizeof words));
    CHECK_EQ_STR(test, words, "project 1 a is closed in the list of projects and held by a person; project 2 a is held by the release and by a limit");
    CHECK(test, !handback_held(&book, words, 4));
}

static bool ledger_differs(void) {
    return handback_ledger(&ledger, NULL, &second) && memcmp(first.data, second.data, sizeof first.data) != 0;
}

static void ledger_facts(ctest_t *test) {
    ledger.used = 1;
    CHECK(test, handback_ledger(&ledger, NULL, &first));
    CHECK_EQ_U64(test, first.value, 1);
    ledger.limit++;
    CHECK(test, ledger_differs());
    ledger.limit--;
    CHECK(test, !ledger_differs());
    ledger.rows[0].base[0] = 'a';
    CHECK(test, ledger_differs());
    ledger.rows[0].base[0] = '\0';
    ledger.rows[0].exit_code = -1;
    CHECK(test, ledger_differs());
    ledger.rows[0].exit_code = 0;
    ledger.rows[0].merge = 1;
    CHECK(test, ledger_differs());
}

static void task_facts(ctest_t *test) {
    tasks.count = 1;
    CHECK(test, handback_tasks(&tasks, &first));
    CHECK_EQ_U64(test, first.value, 1);
    tasks.rows[0].title_bytes = 1;
    tasks.rows[0].title[0] = 'a';
    CHECK(test, handback_tasks(&tasks, &second));
    CHECK(test, memcmp(first.data, second.data, sizeof first.data) != 0);
}

CTEST_SUITE("handback_say",
            {"a_held_project_is_named_as_what_to_open_first", advice_words},
            {"each_held_or_closed_project_is_named_with_its_holders", held_projects},
            {"every_project_and_every_holder_changes_the_answer", every_hold_counts},
           {"the_output_names_a_skipped_kind_and_says_whether_it_may_be", skipped_words},
           {"the_ledger_answer_is_made_of_its_fields", ledger_facts},
           {"the_task_answer_is_made_of_its_rows", task_facts})

#include <stdio.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/handback/handback.h"
#include "apps/factory/handback/src/handback_facts.h"
#include "ctest/ctest.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"

enum { SAY_TEXT = 4096, SAY_COUNT = 7 };

static char said[SAY_TEXT];
static evhandback_report report;
static const evhost_skip_kind say_skip = {.system = FACTORY_TASK, .kind = SCREEN_PRESSED};
static run_ledger_book ledger;
static task_book tasks;
static evhandback_answer first;
static evhandback_answer second;

static bool say(const handback_plan *plan) {
    FILE *file = tmpfile();
    size_t used;
    if (file == NULL || !handback_say(file, plan, &report)) return false;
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

static bool ledger_differs(void) {
    return handback_ledger(&ledger, &second) && memcmp(first.data, second.data, sizeof first.data) != 0;
}

static void ledger_facts(ctest_t *test) {
    ledger.used = 1;
    CHECK(test, handback_ledger(&ledger, &first));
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
           {"the_output_names_a_skipped_kind_and_says_whether_it_may_be", skipped_words},
           {"the_ledger_answer_is_made_of_its_fields", ledger_facts},
           {"the_task_answer_is_made_of_its_rows", task_facts})

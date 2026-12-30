#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/handback/handback.h"
#include "apps/factory/handback/src/handback_facts.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/factory_work/screen/screen_press/screen_press.h"

enum { FACTS_BYTES = 131072, FACTS_BASE = 16, FACTS_HIGH = 4, FACTS_LOW = 15 };

static char facts_text[FACTS_BYTES];

static const void *state_of(const evhost *host, const char *name, uint32_t size) {
    uint32_t bytes = 0;
    const void *state = evhost_state(host, FACTORY_TASK, evhost_selector(host, FACTORY_TASK, name), &bytes);
    return bytes == size ? state : NULL;
}

static void put_number(core_buf_t *text, uint64_t value) {
    core_buf_put_u64(text, value);
    core_buf_put_char(text, ' ');
}

static void put_hash(core_buf_t *text, const uint8_t *hash, uint32_t bytes) {
    static const char digits[FACTS_BASE + 1] = "0123456789abcdef";
    for (uint32_t index = 0; index < bytes; index++) {
        core_buf_put_char(text, digits[hash[index] >> FACTS_HIGH]);
        core_buf_put_char(text, digits[hash[index] & FACTS_LOW]);
    }
    core_buf_put_char(text, ' ');
}

static void put_time(core_buf_t *text, int64_t value) {
    if (value < 0) core_buf_put_char(text, '-');
    put_number(text, value < 0 ? (uint64_t)(-(value + 1)) + 1u : (uint64_t)value);
}

static void put_work(core_buf_t *text, const run_ledger_row *row) {
    put_number(text, row->run_id);
    put_number(text, row->issue);
    put_number(text, row->parent);
    put_number(text, row->tries);
    put_number(text, row->place);
    put_number(text, row->source);
    put_number(text, row->wall_limit_ms);
    put_number(text, row->step_limit);
    put_time(text, row->asked_us);
    put_time(text, row->started_us);
    put_time(text, row->ended_us);
    core_buf_put(text, row->base, sizeof row->base);
    core_buf_put(text, row->title, row->title_bytes <= sizeof row->title ? row->title_bytes : 0u);
}

static void put_ending(core_buf_t *text, const run_ledger_row *row) {
    put_number(text, row->phase);
    put_number(text, row->outcome);
    put_number(text, row->cause);
    put_number(text, row->stage);
    put_number(text, row->reason);
    put_number(text, row->refused);
    put_number(text, row->halt);
    put_number(text, row->by_hand);
    put_number(text, row->beside);
    put_time(text, row->exit_code);
    for (uint32_t kind = 0; kind < RUN_AGENT_TOKEN_KINDS; kind++) put_number(text, row->tokens[kind]);
    put_number(text, row->cost_micro);
}

static void put_result(core_buf_t *text, const run_ledger_row *row) {
    put_number(text, row->verdict);
    put_number(text, row->files);
    put_number(text, row->added);
    put_number(text, row->removed);
    put_number(text, row->patch_bytes);
    put_hash(text, row->patch, sizeof row->patch);
    put_number(text, row->has_report);
    put_hash(text, row->report, sizeof row->report);
    put_number(text, row->met);
    put_number(text, row->not_met);
    put_number(text, row->not_checked);
}

static void put_words(core_buf_t *text, const run_ledger_row *row) {
    put_number(text, row->pull);
    put_number(text, row->pull_state);
    put_number(text, row->merge);
    put_number(text, row->total);
    put_number(text, row->passed);
    put_number(text, row->failed);
    put_number(text, row->said.bytes);
    put_number(text, row->said.commands);
    put_number(text, row->said.failed);
    put_number(text, row->said.status);
    put_number(text, row->said.message);
    put_hash(text, row->said.hash, sizeof row->said.hash);
    core_buf_put_char(text, '\n');
}

static bool close_answer(const core_buf_t *text, uint64_t value, evhandback_answer *answer) {
    core_str_t all = core_buf_str(text);
    answer->value = value;
    answer->bytes = SHA256_BYTES;
    return !core_buf_overflow(text) && sha256_of(all.ptr, all.len, answer->data);
}

static void put_projects(core_buf_t *text, const project_book *book) {
    for (uint32_t row = 0; book != NULL && row < book->count && row < PROJECT_MOST; row++) {
        if (project_may_start(&book->rows[row])) continue;
        core_buf_put_str(text, core_str_from_cstr("starts nothing in project "));
        put_number(text, book->rows[row].facts.project);
    }
}

bool handback_ledger(const run_ledger_book *book, const project_book *projects, evhandback_answer *answer) {
    core_buf_t text;
    if (book == NULL || book->used > RUN_LEDGER_ROWS || !core_buf_init(&text, facts_text, sizeof facts_text)) return false;
    put_number(&text, book->evicted);
    put_number(&text, book->limit);
    put_time(&text, book->moved_us);
    for (uint32_t row = 0; row < book->used; row++) {
        put_work(&text, &book->rows[row]);
        put_ending(&text, &book->rows[row]);
        put_result(&text, &book->rows[row]);
        put_words(&text, &book->rows[row]);
    }
    put_projects(&text, projects);
    return close_answer(&text, book->used, answer);
}

static void put_task(core_buf_t *text, const task_row *row) {
    put_number(text, row->task_id);
    core_buf_put(text, row->issue, row->issue_bytes <= sizeof row->issue ? row->issue_bytes : 0u);
    core_buf_put_char(text, ' ');
    core_buf_put(text, row->title, row->title_bytes <= sizeof row->title ? row->title_bytes : 0u);
    core_buf_put_char(text, '\n');
}

bool handback_tasks(const task_book *book, evhandback_answer *answer) {
    core_buf_t text;
    if (book == NULL || book->count > TASK_KEEP_ROWS || !core_buf_init(&text, facts_text, sizeof facts_text)) return false;
    put_number(&text, book->refused);
    put_number(&text, book->last_id);
    for (uint32_t row = 0; row < book->count; row++) put_task(&text, &book->rows[row]);
    return close_answer(&text, book->count, answer);
}

static bool presses_answer(const evhost *host, evhandback_answer *answer) {
    const screen_count *count = state_of(host, "screen.count", sizeof(screen_count));
    if (count == NULL || count->presses < 0) return false;
    answer->value = (uint64_t)count->presses;
    answer->bytes = 0;
    return true;
}

const project_book *handback_projects(const evhost *host) {
    return state_of(host, "projects.book", sizeof(project_book));
}

static bool ledger_answer(const evhost *host, evhandback_answer *answer) {
    const project_book *projects = handback_projects(host);
    return projects != NULL && handback_ledger(state_of(host, "run.ledger", sizeof(run_ledger_book)), projects, answer);
}

bool handback_answer(const evhost *host, uint16_t question, evhandback_answer *answer) {
    memset(answer, 0, sizeof *answer);
    if (question == HANDBACK_LEDGER) return ledger_answer(host, answer);
    if (question == HANDBACK_TASKS) return handback_tasks(state_of(host, "task.book", sizeof(task_book)), answer);
    return question == HANDBACK_PRESSES && presses_answer(host, answer);
}

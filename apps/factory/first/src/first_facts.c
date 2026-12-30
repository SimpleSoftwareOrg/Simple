#include <string.h>

#include "apps/factory/first/first.h"
#include "lib/base/core/buf.h"
#include "lib/mod/project/catalog/project_book.h"
#include "rt/require.h"

enum { FACTS_SECOND_US = 1000000, FACTS_GOOD_S = 3600, FACTS_NAME_ROOM = 48, FACTS_SAYS_ROOM = 256 };

static const char facts_no_report[] = "No report of the agent is known here.";

typedef struct facts_place {
    uint32_t rows[RUN_LEDGER_ROWS];
    uint32_t count;
} facts_place;

typedef bool (*facts_wanted_fn)(const first_from *from, const run_ledger_row *row);

static uint64_t facts_seconds(int64_t micros) {
    return micros > 0 ? (uint64_t)micros / FACTS_SECOND_US : 0;
}

static uint64_t facts_now(const first_from *from) {
    return from->sight->screen == NULL ? 0 : facts_seconds(from->sight->screen->now_us);
}

static uint32_t facts_used(const run_ledger_book *book) {
    return book->used < RUN_LEDGER_ROWS ? book->used : RUN_LEDGER_ROWS;
}

static int64_t facts_since(const run_ledger_row *row) {
    if (run_ledger_works(row)) return row->started_us > 0 ? row->started_us : row->asked_us;
    return row->ended_us;
}

static void facts_head(panel_head *head, const first_from *from, uint32_t total) {
    uint64_t now_s = facts_now(from);
    head->now_s = now_s == 0 ? 1 : now_s;
    head->heard_s = from->sight->ledger == NULL ? 0 : now_s;
    head->good_for_s = FACTS_GOOD_S;
    head->total = total;
    head->scope = PANEL_SCOPE_EVERY;
    head->plain = true;
}

static bool facts_goes_on(const run_ledger_book *book, const run_ledger_row *row) {
    for (uint32_t index = 0; index < facts_used(book); index++) {
        const run_ledger_row *later = &book->rows[index];
        bool counts = run_ledger_worth_a_look(later) || run_ledger_works(later) || run_ledger_in_flight(later) || later->pull != 0;
        if (later != row && counts && run_ledger_went_on_from(book, later, row->run_id)) return true;
    }
    return false;
}

static bool facts_waits(const first_from *from, const run_ledger_row *row) {
    return run_ledger_worth_a_look(row) && !facts_goes_on(from->sight->ledger, row);
}

static bool facts_works(const first_from *from, const run_ledger_row *row) {
    (void)from;
    return run_ledger_works(row) || row->phase == RUN_PHASE_PUBLISHING;
}

static bool facts_same_pull(const run_ledger_book *book, const run_ledger_row *row) {
    for (uint32_t index = 0; index < facts_used(book); index++) {
        const run_ledger_row *later = &book->rows[index];
        if (later->run_id <= row->run_id || later->pull != row->pull) continue;
        if (run_ledger_project(later) == run_ledger_project(row)) return true;
    }
    return false;
}

static bool facts_is_news(const first_from *from, const run_ledger_row *row) {
    if (row->pull == 0 || (row->pull_state != RUN_PULL_OPEN && row->pull_state != RUN_PULL_MERGED)) return false;
    return row->phase != RUN_PHASE_PUBLISHING && !facts_same_pull(from->sight->ledger, row);
}

static void facts_place_row(facts_place *found, const run_ledger_book *book, uint32_t index) {
    uint32_t place = found->count;
    while (place > 0 && facts_since(&book->rows[found->rows[place - 1]]) > facts_since(&book->rows[index])) {
        found->rows[place] = found->rows[place - 1];
        place--;
    }
    found->rows[place] = index;
    found->count++;
}

static void facts_find(const first_from *from, facts_wanted_fn wanted, facts_place *found) {
    const run_ledger_book *book = from->sight->ledger;
    found->count = 0;
    if (book == NULL) return;
    for (uint32_t index = 0; index < facts_used(book); index++) {
        if (wanted(from, &book->rows[index])) facts_place_row(found, book, index);
    }
}

static void facts_title(panel_words *title, const first_from *from, const run_ledger_row *row) {
    core_str_t known = run_ledger_title(row, run_issues_text(from->sight->issues));
    char room[FACTS_NAME_ROOM];
    core_buf_t name;
    if (known.len > 0) {
        panel_words_set(title, known);
        return;
    }
    CORE_BUF_START(&name, room);
    core_buf_put_str(&name, core_str_from_cstr("Issue "));
    core_buf_put_u64(&name, row->issue);
    panel_words_set(title, core_buf_str(&name));
}

static void facts_project(panel_project *project, const first_from *from, const run_ledger_row *row) {
    uint32_t number = run_ledger_project(row);
    const project_row *known = from->sight->projects == NULL ? NULL : project_find(from->sight->projects, number);
    char room[FACTS_NAME_ROOM];
    core_buf_t name;
    memset(project, 0, sizeof *project);
    if (number == 0) return;
    if (known != NULL && panel_project_set(project, number, project_texts_of(known).name)) return;
    CORE_BUF_START(&name, room);
    core_buf_put_str(&name, core_str_from_cstr("project "));
    core_buf_put_u64(&name, number);
    rigor_require(panel_project_set(project, number, core_buf_str(&name)));
}

static bool facts_recall(panel_says *says, const first_memory *memory, const uint8_t *hash) {
    for (uint32_t index = 0; memory != NULL && index < FIRST_KEPT; index++) {
        const first_kept *kept = &memory->rows[index];
        if (kept->says.bytes == 0 || memcmp(kept->hash, hash, sizeof kept->hash) != 0) continue;
        *says = kept->says;
        return true;
    }
    return false;
}

static void facts_keep(first_memory *memory, const uint8_t *hash, const panel_says *says) {
    first_kept *kept;
    if (memory == NULL) return;
    kept = &memory->rows[memory->next % FIRST_KEPT];
    memory->next = (memory->next + 1u) % FIRST_KEPT;
    memcpy(kept->hash, hash, sizeof kept->hash);
    kept->says = *says;
}

static bool facts_read(panel_says *says, const first_from *from, const run_ledger_row *row) {
    char room[FACTS_SAYS_ROOM];
    core_buf_t line;
    core_str_t stored;
    if (from->stored == NULL || !run_ledger_has_said(row)) return false;
    if (facts_recall(says, from->memory, row->said.hash)) return true;
    stored = from->stored(from->context, row->said.hash);
    if (stored.ptr == NULL) return false;
    CORE_BUF_START(&line, room);
    run_screen_say_first(&line, stored);
    if (core_buf_len(&line) == 0) core_buf_put_str(&line, core_str_from_cstr(facts_no_report));
    panel_says_set(says, core_buf_str(&line));
    facts_keep(from->memory, row->said.hash, says);
    return true;
}

static void facts_says(panel_says *says, const first_from *from, const run_ledger_row *row) {
    if (!facts_read(says, from, row)) panel_says_set(says, core_str_from_cstr(facts_no_report));
}

static void facts_entry(panel_entry *entry, const first_from *from, const run_ledger_row *row) {
    entry->key = row->run_id;
    facts_title(&entry->title, from, row);
    facts_project(&entry->project, from, row);
    facts_says(&entry->says, from, row);
}

static const char *facts_hindrance(const run_ledger_row *row) {
    return run_ledger_cut_off(row) ? "cut off, cannot be published" : run_screen_unfinished_words(row);
}

static void facts_fill_foryou(foryou_facts *facts, const first_from *from, facts_place *found) {
    facts_find(from, facts_waits, found);
    facts_head(&facts->head, from, found->count);
    facts->count = found->count < PANEL_LIST_MOST ? found->count : PANEL_LIST_MOST;
    for (uint32_t index = 0; index < facts->count; index++) {
        const run_ledger_row *row = &from->sight->ledger->rows[found->rows[index]];
        facts_entry(&facts->rows[index], from, row);
        facts->rows[index].since_s = facts_seconds(row->ended_us);
        facts->rows[index].kind = run_ledger_unfinished(row) == RUN_ENDING_NONE ? PANEL_ENTRY_READY : PANEL_ENTRY_UNFINISHED;
        facts->rows[index].state = PANEL_IS_WAITING_ANSWER;
        panel_words_set(&facts->rows[index].note, core_str_from_cstr(facts_hindrance(row)));
    }
}

static const char *facts_doing(const run_ledger_row *row) {
    if (row->phase == RUN_PHASE_PREPARING) return "gets the code ready";
    if (row->phase == RUN_PHASE_HARVESTING) return "the change is collected and checked";
    return row->phase == RUN_PHASE_PUBLISHING ? "is being published" : "the agent works";
}

__attribute__((noinline)) static void facts_does(panel_words *doing, const run_ledger_row *row) {
    char room[PANEL_WORDS_MOST];
    core_buf_t line;
    CORE_BUF_START(&line, room);
    core_buf_put_str(&line, core_str_from_cstr(run_ledger_held(row) ? "nothing is collected, " : facts_doing(row)));
    if (run_ledger_held(row)) run_words_reason(&line, row->stage, row->reason);
    panel_words_set(doing, core_buf_str(&line));
}

static void facts_fill_agents(agents_facts *facts, const first_from *from, facts_place *found) {
    facts_find(from, facts_works, found);
    facts_head(&facts->head, from, found->count);
    facts->count = found->count < PANEL_LIST_MOST ? found->count : PANEL_LIST_MOST;
    for (uint32_t index = 0; index < facts->count; index++) {
        const run_ledger_row *row = &from->sight->ledger->rows[found->rows[index]];
        panel_agent *agent = &facts->rows[index];
        agent->key = row->run_id;
        if (row->phase == RUN_PHASE_PREPARING || row->phase == RUN_PHASE_RUNNING) agent->since_s = facts_seconds(facts_since(row));
        agent->state = PANEL_IS_AT_WORK;
        facts_title(&agent->title, from, row);
        facts_project(&agent->project, from, row);
        facts_does(&agent->doing, row);
    }
}

static void facts_put_checks(core_buf_t *into, uint32_t count, uint32_t total, const char *words) {
    core_buf_put_u64(into, count);
    core_buf_put_str(into, core_str_from_cstr(" of "));
    core_buf_put_u64(into, total);
    core_buf_put_str(into, core_str_from_cstr(words));
}

static void facts_checks(panel_words *note, const run_ledger_row *row) {
    char room[FACTS_NAME_ROOM];
    core_buf_t line;
    if (row->pull_state == RUN_PULL_MERGED) return;
    CORE_BUF_START(&line, room);
    if (run_ledger_conflicts(row)) core_buf_put_str(&line, core_str_from_cstr("does not fit on main any more"));
    else if (row->failed > 0) facts_put_checks(&line, row->failed, row->total, " checks failed");
    else if (row->total > 0) facts_put_checks(&line, row->passed, row->total, " checks passed");
    else core_buf_put_str(&line, core_str_from_cstr("its checks are not known yet"));
    panel_words_set(note, core_buf_str(&line));
}

static uint8_t facts_news_state(const run_ledger_row *row) {
    if (row->pull_state == RUN_PULL_MERGED) return PANEL_IS_DONE;
    return row->failed > 0 || run_ledger_conflicts(row) ? PANEL_IS_STUCK : PANEL_IS_AT_WORK;
}

static void facts_fill_news(news_facts *facts, const first_from *from, facts_place *found) {
    facts_find(from, facts_is_news, found);
    facts_head(&facts->head, from, found->count);
    facts->count = found->count < PANEL_LIST_MOST ? found->count : PANEL_LIST_MOST;
    for (uint32_t index = 0; index < facts->count; index++) {
        const run_ledger_row *row = &from->sight->ledger->rows[found->rows[found->count - 1 - index]];
        facts_entry(&facts->rows[index], from, row);
        facts->rows[index].kind = row->pull_state == RUN_PULL_MERGED ? PANEL_ENTRY_LANDED : PANEL_ENTRY_PUBLISHED;
        facts->rows[index].state = facts_news_state(row);
        facts_checks(&facts->rows[index].note, row);
    }
}

void first_facts_fill(first_facts *facts, const first_from *from) {
    facts_place found;
    memset(facts, 0, sizeof *facts);
    facts_fill_foryou(&facts->foryou, from, &found);
    facts_fill_agents(&facts->agents, from, &found);
    facts_fill_news(&facts->news, from, &found);
    facts->forgotten = from->sight->ledger == NULL ? 0 : from->sight->ledger->evicted;
}

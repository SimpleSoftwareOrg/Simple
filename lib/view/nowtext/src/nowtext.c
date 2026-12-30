#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/nowtext/src/nowtext_internal.h"

enum { DAY_MS = 86400000, DAYS_MOST = 0x1FFFF, HOUR_MS = 3600000, MINUTE_MS = 60000, MINUTES = 60, TEN = 10, LEFT_OUT_ROOM = 27, LAST_LINE_ROOM = 64 };

typedef struct section_words {
    const char *name;
    uint32_t share;
} section_words;

typedef struct section_plan {
    uint64_t need;
    uint64_t room;
    uint32_t matched;
} section_plan;

typedef struct now_work {
    const nowtext_question *question;
    core_buf_t *into;
    nowtext_answer *answer;
    section_plan plans[NOWTEXT_SECTIONS];
} now_work;

static const uint64_t last_ms = 7258118399999u;
static const char not_known[] = ": not known yet.\n";
static const char nobody[] = "Nobody works in this folder.\n";
static const section_words sections[NOWTEXT_SECTIONS] = {[NOWTEXT_TROUBLE] = {"Trouble", 480},
                                                         [NOWTEXT_FOR_PERSON] = {"Waits for a person", 520},
                                                         [NOWTEXT_AT_WORK] = {"At work", 1000},
                                                         [NOWTEXT_LANDED] = {"Landed", 500},
                                                         [NOWTEXT_OTHER] = {"Waits for something else", 540}};

static bool can_begin(const nowtext_question *question, const core_buf_t *into) {
    if (question->now_ms == 0 || question->now_ms > last_ms || question->last_event == 0) return false;
    return !into->overflow && into->cap > into->len && into->cap - into->len > NOWTEXT_MOST;
}

static void put_two(core_buf_t *into, uint64_t number) {
    if (number < TEN) core_buf_put_char(into, '0');
    core_buf_put_u64(into, number);
}

static void put_begin(core_buf_t *into, const nowtext_question *question) {
    char day[EUTIME_DAY_TEXT_BYTES];
    int32_t days = (question->now_ms / DAY_MS) & DAYS_MOST;
    nowtext_put(into, "True at ");
    core_buf_put(into, day, eutime_day_to_text(days, day, sizeof day));
    core_buf_put_char(into, ' ');
    put_two(into, question->now_ms % DAY_MS / HOUR_MS);
    core_buf_put_char(into, ':');
    put_two(into, question->now_ms / MINUTE_MS % MINUTES);
    nowtext_put(into, " UTC, after event ");
    core_buf_put_u64(into, question->last_event);
    nowtext_put(into, ".\n");
}

static bool put_asked(core_buf_t *into, const char *before, core_str_t name, uint32_t most) {
    if (name.len == 0) return false;
    if (nowtext_put_clean(into, before, name, most)) return true;
    nowtext_put(into, before);
    nowtext_put(into, "without a readable name");
    return true;
}

static void put_filter(core_buf_t *into, const nowtext_question *question) {
    bool project = put_asked(into, "Only project ", question->project, NOWTEXT_PROJECT_SIGNS);
    bool folder = put_asked(into, project ? ", folder " : "Only folder ", question->folder, NOWTEXT_FOLDER_SIGNS);
    if (project || folder) nowtext_put(into, ".\n");
}

static uint32_t times_after(const now_work *work, nowtext_section section, const nowtext_row *row) {
    uint64_t now_ms = work->question->now_ms;
    uint32_t sign = section == NOWTEXT_AT_WORK && row->sign_ms > now_ms ? 1u : 0u;
    return sign + (row->since_ms > now_ms ? 1u : 0u);
}

static void measure_rows(now_work *work, nowtext_section section) {
    const nowtext_list *list = nowtext_list_of(work->question, section);
    section_plan *plan = &work->plans[section];
    size_t start = core_buf_len(work->into);
    for (uint32_t index = 0; index < list->count; index++) {
        const nowtext_row *row = &list->rows[index];
        if (!nowtext_matches(work->question, section, row)) continue;
        nowtext_put_row(work->into, work->question, section, row);
        plan->need += core_buf_len(work->into) - start;
        core_buf_truncate(work->into, start);
        plan->matched++;
        work->answer->after_now += times_after(work, section, row);
    }
    if (plan->matched != 0) plan->need += strlen(sections[section].name) + sizeof ":\n" - 1u;
}

static void measure(now_work *work, nowtext_section section) {
    if (!nowtext_is_asked(work->question, section)) return;
    if (nowtext_list_of(work->question, section)->unknown) {
        work->plans[section].need = strlen(sections[section].name) + sizeof not_known - 1u;
        return;
    }
    measure_rows(work, section);
    if (work->plans[section].matched == 0 && section == NOWTEXT_AT_WORK && work->question->folder.len != 0) {
        work->plans[section].need = sizeof nobody - 1u;
    }
}

static void share_out(section_plan *plans, uint64_t room) {
    uint64_t rest = room;
    for (uint32_t section = 0; section < NOWTEXT_SECTIONS; section++) {
        plans[section].room = plans[section].need < sections[section].share ? plans[section].need : sections[section].share;
        rest -= plans[section].room;
    }
    for (uint32_t section = 0; section < NOWTEXT_SECTIONS; section++) {
        uint64_t more = plans[section].need - plans[section].room;
        if (more > rest) more = rest;
        plans[section].room += more;
        rest -= more;
    }
}

static bool put_fitting(now_work *work, nowtext_section section, uint32_t place, uint64_t end) {
    core_buf_t before = *work->into;
    nowtext_put_row(work->into, work->question, section, &nowtext_list_of(work->question, section)->rows[place]);
    if (!core_buf_overflow(work->into) && core_buf_len(work->into) <= end) return true;
    core_buf_truncate(work->into, core_buf_len(&before));
    *work->into = before;
    return false;
}

static void put_rows(now_work *work, nowtext_section section, uint64_t end) {
    const section_plan *plan = &work->plans[section];
    uint64_t rows_end = plan->need <= end - core_buf_len(work->into) ? end : end - LEFT_OUT_ROOM;
    uint32_t place = nowtext_next(work->question, section, UINT32_MAX);
    uint32_t shown = 0;
    nowtext_put(work->into, sections[section].name);
    nowtext_put(work->into, ":\n");
    while (place != UINT32_MAX && put_fitting(work, section, place, rows_end)) {
        shown++;
        place = nowtext_next(work->question, section, place);
    }
    work->answer->shown[section] = shown;
    work->answer->left_out[section] = plan->matched - shown;
    if (shown == plan->matched) return;
    nowtext_put(work->into, "- ");
    core_buf_put_u64(work->into, plan->matched - shown);
    nowtext_put(work->into, " more left out\n");
}

static void put_section(now_work *work, nowtext_section section, uint64_t end) {
    if (work->plans[section].need == 0) return;
    if (work->plans[section].matched != 0) {
        put_rows(work, section, end);
    } else if (nowtext_list_of(work->question, section)->unknown) {
        nowtext_put(work->into, sections[section].name);
        nowtext_put(work->into, not_known);
    } else {
        nowtext_put(work->into, nobody);
    }
}

static void put_sections(now_work *work, size_t start) {
    uint64_t end = core_buf_len(work->into);
    uint64_t needed = 0;
    share_out(work->plans, start + NOWTEXT_MOST - LAST_LINE_ROOM - end);
    for (nowtext_section section = NOWTEXT_TROUBLE; section < NOWTEXT_SECTIONS; section++) {
        end += work->plans[section].room;
        needed += work->plans[section].need;
        put_section(work, section, end);
    }
    if (needed == 0) nowtext_put(work->into, "Nothing is going on.\n");
    if (work->answer->after_now == 0) return;
    nowtext_put(work->into, "Times after now, shown as 0 min: ");
    core_buf_put_u64(work->into, work->answer->after_now);
    nowtext_put(work->into, ".\n");
}

bool nowtext_write(const nowtext_question *question, core_buf_t *into, nowtext_answer *answer) {
    now_work work = {.question = question, .into = into, .answer = answer};
    size_t start = core_buf_len(into);
    memset(answer, 0, sizeof *answer);
    if (!can_begin(question, into)) return false;
    put_begin(into, question);
    put_filter(into, question);
    for (nowtext_section section = NOWTEXT_TROUBLE; section < NOWTEXT_SECTIONS; section++) measure(&work, section);
    put_sections(&work, start);
    return true;
}

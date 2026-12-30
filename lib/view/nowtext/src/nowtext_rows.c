#include "lib/view/nowtext/src/nowtext_internal.h"

static core_str_t bare(core_str_t folder) {
    core_str_t name = folder;
    while (name.len > 0 && name.ptr[name.len - 1u] == '/') name.len--;
    return name;
}

static bool holds(core_str_t outer, core_str_t inner) {
    if (outer.len == 0 || !core_str_starts_with(inner, outer)) return false;
    return inner.len == outer.len || inner.ptr[outer.len] == '/';
}

bool nowtext_meets(core_str_t asked, core_str_t folder) {
    core_str_t left = bare(asked);
    core_str_t right = bare(folder);
    return holds(left, right) || holds(right, left);
}

const nowtext_list *nowtext_list_of(const nowtext_question *question, nowtext_section section) {
    switch (section) {
    case NOWTEXT_TROUBLE: return &question->trouble;
    case NOWTEXT_AT_WORK: return &question->work;
    case NOWTEXT_LANDED: return &question->landed;
    default: return &question->waiting;
    }
}

bool nowtext_is_asked(const nowtext_question *question, nowtext_section section) {
    return question->folder.len == 0 || section == NOWTEXT_TROUBLE || section == NOWTEXT_AT_WORK;
}

static bool is_hit(const nowtext_question *question, core_str_t folder) {
    return question->folder.len == 0 || nowtext_meets(question->folder, folder);
}

static bool has_hit(const nowtext_question *question, const nowtext_row *row) {
    for (uint32_t index = 0; index < row->folder_count; index++) {
        if (is_hit(question, row->folders[index])) return true;
    }
    return question->folder.len == 0;
}

bool nowtext_matches(const nowtext_question *question, nowtext_section section, const nowtext_row *row) {
    bool for_all = section == NOWTEXT_TROUBLE && row->project.len == 0;
    if (question->project.len != 0 && !for_all && !core_str_eq(question->project, row->project)) return false;
    if (section == NOWTEXT_FOR_PERSON) return row->waits_for == NOWTEXT_PERSON;
    if (section == NOWTEXT_OTHER) return row->waits_for != NOWTEXT_PERSON;
    return section != NOWTEXT_AT_WORK || has_hit(question, row);
}

static bool stands_before(nowtext_section section, const nowtext_row *left, const nowtext_row *right) {
    if (section == NOWTEXT_FOR_PERSON && left->for_asker != right->for_asker) return left->for_asker;
    return left->since_ms > right->since_ms;
}

uint32_t nowtext_next(const nowtext_question *question, nowtext_section section, uint32_t previous) {
    const nowtext_list *list = nowtext_list_of(question, section);
    uint32_t best = UINT32_MAX;
    for (uint32_t index = 0; index < list->count; index++) {
        const nowtext_row *row = &list->rows[index];
        if (index == previous || !nowtext_matches(question, section, row)) continue;
        if (previous != UINT32_MAX) {
            const nowtext_row *last = &list->rows[previous];
            if (stands_before(section, row, last) || (index < previous && !stands_before(section, last, row))) continue;
        }
        if (best == UINT32_MAX || stands_before(section, row, &list->rows[best])) best = index;
    }
    return best;
}

static void put_names(core_buf_t *into, nowtext_section section, const nowtext_row *row) {
    bool project = nowtext_put_clean(into, " (", row->project, NOWTEXT_PROJECT_SIGNS);
    bool kind = section == NOWTEXT_AT_WORK && nowtext_put_clean(into, project ? ", " : " (", row->kind, NOWTEXT_KIND_SIGNS);
    if (project || kind) core_buf_put_char(into, ')');
}

static void put_folders(core_buf_t *into, const nowtext_question *question, const nowtext_row *row) {
    uint32_t shown = 0;
    for (uint32_t index = 0; index < row->folder_count && shown < NOWTEXT_FOLDERS_SHOWN; index++) {
        if (!is_hit(question, row->folders[index])) continue;
        if (nowtext_put_clean(into, shown == 0 ? " in " : ", ", row->folders[index], NOWTEXT_FOLDER_SIGNS)) shown++;
    }
    if (shown == 0 || shown == row->folder_count) return;
    nowtext_put(into, " and ");
    core_buf_put_u64(into, row->folder_count - shown);
    nowtext_put(into, " more");
}

static void put_silence(core_buf_t *into, const nowtext_question *question, const nowtext_row *row) {
    uint64_t last = row->sign_ms > row->since_ms ? row->sign_ms : row->since_ms;
    uint64_t age = nowtext_age_ms(question->now_ms, last);
    if (age > NOWTEXT_SILENT_MS) nowtext_put_minutes(into, ", silent for ", age);
}

static void put_wait(core_buf_t *into, const nowtext_row *row) {
    static const char *const waits[NOWTEXT_WAITS] = {", waits", "", ", waits for another item", ", waits for a machine", ", waits for a limit"};
    nowtext_put(into, waits[row->waits_for < NOWTEXT_WAITS ? row->waits_for : NOWTEXT_NOT_SAID]);
}

static void put_number(core_buf_t *into, uint64_t number) {
    if (number == 0) return;
    core_buf_put_char(into, '#');
    core_buf_put_u64(into, number);
    core_buf_put_char(into, ' ');
}

void nowtext_put_row(core_buf_t *into, const nowtext_question *question, nowtext_section section, const nowtext_row *row) {
    nowtext_put(into, "- ");
    if (section != NOWTEXT_TROUBLE) put_number(into, row->number);
    if (!nowtext_put_clean(into, "", row->title, NOWTEXT_TITLE_SIGNS)) nowtext_put(into, "without a title");
    put_names(into, section, row);
    if (section == NOWTEXT_AT_WORK) put_folders(into, question, row);
    if (section == NOWTEXT_FOR_PERSON && row->for_asker) nowtext_put(into, ", for you");
    if (section == NOWTEXT_OTHER) put_wait(into, row);
    nowtext_put_minutes(into, section == NOWTEXT_TROUBLE ? ", for " : ", ", nowtext_age_ms(question->now_ms, row->since_ms));
    if (section == NOWTEXT_LANDED) nowtext_put(into, " ago");
    if (section == NOWTEXT_AT_WORK) put_silence(into, question, row);
    core_buf_put_char(into, '\n');
}

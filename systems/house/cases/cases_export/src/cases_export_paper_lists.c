#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_export/src/cases_export_paper_parts.h"
#include "systems/house/cases/cases_words/cases_words.h"

static const char *const type_words[] = {"unknown", "picture, JPEG", "picture, PNG", "picture, WebP", "video, MP4", "video, WebM", "unknown",
                                         "video, QuickTime"};

static void put_action(const cases_export_paper_run *run, const cases_file_action *action) {
    rows *row = cases_export_paper_row(run->paper);
    rows_literal(row, "\nAction ");
    cases_export_paper_put_count(row, action->action);
    rows_literal(row, action->done != 0u ? ": done" : ": open");
    if (action->due != 0) rows_literal(row, ", due ");
    if (action->due != 0) cases_words_put_day(row, action->due);
    if (action->assignee != 0u) rows_literal(row, ", for ");
    if (action->assignee != 0u) cases_export_paper_put_person(row, action->assignee);
    rows_literal(row, ", last changed by ");
    cases_export_paper_put_person(row, action->editor);
    cases_export_paper_end_row(run->paper);
    cases_export_paper_block(run->paper, cases_file_action_what(run->books->actions, action));
    if (action->result_bytes == 0u) return;
    cases_export_paper_line(run->paper, "Result:");
    cases_export_paper_block(run->paper, cases_file_action_result(run->books->actions, action));
}

void cases_export_paper_put_actions(const cases_export_paper_run *run) {
    const cases_actions *actions = run->books->actions;
    uint32_t count = cases_file_bounded(actions->action_count, CASES_FILE_ACTIONS);
    bool listed = false;
    cases_export_paper_heading(run->paper, "ACTIONS");
    for (uint32_t index = 0; index < count; index++) {
        if (actions->actions[index].case_id != run->found->case_id) continue;
        put_action(run, &actions->actions[index]);
        listed = true;
    }
    if (!listed) cases_export_paper_line(run->paper, "None.");
}

static bool put_pair(const cases_export_paper_run *run, const cases_file_pair *pair) {
    uint32_t case_id = run->found->case_id;
    const cases_keep_case *other = NULL;
    rows *row = cases_export_paper_row(run->paper);
    if (pair->case_id != case_id && pair->other != case_id) return false;
    other = cases_keep_find(run->books->book, pair->case_id == case_id ? pair->other : pair->case_id);
    if (other == NULL || other->erased != 0u) return false;
    cases_words_put_number(row, other->number);
    rows_literal(row, " (in the tools: case ");
    cases_export_paper_put_count(row, other->case_id);
    cases_export_paper_line(run->paper, ")");
    return true;
}

void cases_export_paper_put_related(const cases_export_paper_run *run) {
    const cases_people *people = run->books->people;
    uint32_t count = cases_file_bounded(people->pair_count, CASES_FILE_PAIRS);
    bool listed = false;
    cases_export_paper_heading(run->paper, "RELATED CASES");
    for (uint32_t index = 0; index < count; index++) {
        if (put_pair(run, &people->pairs[index])) listed = true;
    }
    if (!listed) cases_export_paper_line(run->paper, "None.");
}

static void put_file(const cases_export_paper_run *run, const cases_media_item *item) {
    const cases_media_part *whole = cases_media_whole(run->books->media, item);
    rows *row = cases_export_paper_row(run->paper);
    rows_literal(row, "\nFile ");
    cases_export_paper_put_count(row, item->media);
    rows_literal(row, ": ");
    rows_literal(row, type_words[item->type <= CASES_TYPE_QUICKTIME ? item->type : 0u]);
    rows_literal(row, ", ");
    cases_export_paper_put_count(row, item->bytes);
    rows_literal(row, " bytes, added ");
    cases_export_paper_put_time(row, item->stored_us);
    rows_literal(row, " by ");
    cases_export_paper_put_person(row, item->editor);
    cases_export_paper_end_row(run->paper);
    if (whole == NULL) return;
    rows_literal(row, "SHA-256: ");
    cases_export_paper_hash(run->paper, whole->hash);
    cases_export_paper_end_row(run->paper);
}

void cases_export_paper_put_files(const cases_export_paper_run *run) {
    const cases_media_book *media = run->books->media;
    uint32_t count = cases_file_bounded(media->count, CASES_MEDIA_ITEMS);
    bool listed = false;
    cases_export_paper_heading(run->paper, "FILES (LISTED, NOT INCLUDED)");
    for (uint32_t index = 0; index < count; index++) {
        const cases_media_item *item = &media->items[index];
        if (item->owner_kind != CASES_OWNER_CASE || item->owner != run->found->case_id || item->erased != 0u) continue;
        put_file(run, item);
        listed = true;
    }
    if (!listed) cases_export_paper_line(run->paper, "None.");
}

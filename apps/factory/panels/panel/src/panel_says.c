#include "apps/factory/panels/panel/panel.h"

enum { SAYS_MINUTE = 60, SAYS_HOUR = 3600, SAYS_DAY = 86400, SAYS_DAYS_FROM = 2 * SAYS_DAY };

static void says_put(core_buf_t *line, const char *words) {
    core_buf_put_str(line, core_str_from_cstr(words));
}

bool panel_sound(const panel_head *head) {
    bool named = head->project.number != 0 && head->project.bytes != 0;
    if (head->now_s == 0 || head->good_for_s == 0) return false;
    if (head->scope == PANEL_SCOPE_ONE) return named;
    return head->scope == PANEL_SCOPE_EVERY && head->project.number == 0;
}

uint64_t panel_age_s(const panel_head *head, uint64_t since_s) {
    return head->now_s > since_s ? head->now_s - since_s : 0;
}

panel_news panel_news_of(const panel_head *head) {
    uint64_t ahead = head->heard_s > head->now_s ? head->heard_s - head->now_s : 0;
    if (head->heard_s == 0 || ahead > head->good_for_s) return PANEL_NOT_KNOWN;
    if (panel_age_s(head, head->heard_s) > head->good_for_s) return PANEL_OLD;
    return head->total == 0 ? PANEL_EMPTY : PANEL_THERE;
}

void panel_put_age(core_buf_t *line, uint64_t age_s) {
    if (age_s < SAYS_MINUTE) {
        says_put(line, "under 1 min");
    } else if (age_s < SAYS_HOUR) {
        core_buf_put_u64(line, age_s / SAYS_MINUTE);
        says_put(line, " min");
    } else if (age_s < SAYS_DAYS_FROM) {
        core_buf_put_u64(line, age_s / SAYS_HOUR);
        says_put(line, " h");
    } else {
        core_buf_put_u64(line, age_s / SAYS_DAY);
        says_put(line, " days");
    }
}

static void says_put_many(core_buf_t *line, const char *many, uint32_t total) {
    core_str_t before;
    core_str_t after;
    (void)core_str_split_once(core_str_from_cstr(many), core_str_from_cstr("#"), &before, &after);
    core_buf_put_str(line, before);
    core_buf_put_u64(line, total);
    core_buf_put_str(line, after);
}

void panel_put_sentence(core_buf_t *line, const panel_row *row, const panel_head *head) {
    panel_news news = panel_news_of(head);
    if (news == PANEL_NOT_KNOWN || (news == PANEL_OLD && head->total == 0)) {
        says_put(line, row->unknown);
    } else if (news == PANEL_EMPTY) {
        says_put(line, row->empty);
    } else if (head->total == 1) {
        says_put(line, row->one);
    } else {
        says_put_many(line, row->many, head->total);
    }
}

void panel_put_where(core_buf_t *line, const panel_head *head) {
    panel_news news = panel_news_of(head);
    core_buf_put_str(line, head->scope == PANEL_SCOPE_EVERY ? core_str_from_cstr("All projects") : panel_project_str(&head->project));
    if (news == PANEL_NOT_KNOWN) {
        says_put(line, ", no figures yet");
        return;
    }
    says_put(line, news == PANEL_OLD ? ", old: figures from " : ", figures from ");
    panel_put_age(line, panel_age_s(head, head->heard_s));
    says_put(line, " ago");
}

void panel_put_second(core_buf_t *line, const panel_project *project, const char *thing, uint64_t number) {
    core_buf_put_str(line, panel_project_str(project));
    if (thing[0] == '\0') return;
    says_put(line, ", ");
    says_put(line, thing);
    if (number == 0) return;
    core_buf_put_char(line, ' ');
    core_buf_put_u64(line, number);
}

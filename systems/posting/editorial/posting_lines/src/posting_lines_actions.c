#include <string.h>

#include "systems/posting/editorial/posting_lines/posting_lines.h"

typedef struct posting_lines_action_entry {
    const char *name;
    posting_action_verdict verdict;
    uint8_t reserved[4];
} posting_lines_action_entry;

static const posting_lines_action_entry POSTING_LINES_ACTION_TABLE[] = {
    {.name = "approve", .verdict = POSTING_ACTION_YES},
    {.name = "channel_set", .verdict = POSTING_ACTION_NO},
    {.name = "clear", .verdict = POSTING_ACTION_NO},
    {.name = "complete_challenge", .verdict = POSTING_ACTION_NO},
    {.name = "desk_claim", .verdict = POSTING_ACTION_NO},
    {.name = "edit", .verdict = POSTING_ACTION_ONLY_IF_SAID},
    {.name = "fix_desk_content", .verdict = POSTING_ACTION_NO},
    {.name = "manual_posted", .verdict = POSTING_ACTION_NO},
    {.name = "manual_skip", .verdict = POSTING_ACTION_NO},
    {.name = "none", .verdict = POSTING_ACTION_NO},
    {.name = "refresh_auth", .verdict = POSTING_ACTION_NO},
    {.name = "reject", .verdict = POSTING_ACTION_NO},
    {.name = "resolve", .verdict = POSTING_ACTION_NO},
    {.name = "review", .verdict = POSTING_ACTION_NO},
    {.name = "route_ids_set", .verdict = POSTING_ACTION_NO},
    {.name = "rule_set", .verdict = POSTING_ACTION_NO},
    {.name = "schedule", .verdict = POSTING_ACTION_NO},
    {.name = "show", .verdict = POSTING_ACTION_NO},
    {.name = "switch_set", .verdict = POSTING_ACTION_NO},
    {.name = "withdraw", .verdict = POSTING_ACTION_NO}
};

enum {
    POSTING_LINES_ACTION_COUNT = sizeof POSTING_LINES_ACTION_TABLE / sizeof POSTING_LINES_ACTION_TABLE[0]
};

size_t posting_lines_action_count(void) {
    return POSTING_LINES_ACTION_COUNT;
}

const char *posting_lines_action_at(size_t index) {
    if (index >= POSTING_LINES_ACTION_COUNT) {
        return NULL;
    }
    return POSTING_LINES_ACTION_TABLE[index].name;
}

static const posting_lines_action_entry *posting_lines_action_find(core_str_t action) {
    if (action.ptr == NULL || action.len == 0u) {
        return NULL;
    }
    for (size_t index = 0u; index < POSTING_LINES_ACTION_COUNT; index++) {
        const char *name = POSTING_LINES_ACTION_TABLE[index].name;
        size_t need = strlen(name);
        if (action.len == need && memcmp(action.ptr, name, need) == 0) {
            return &POSTING_LINES_ACTION_TABLE[index];
        }
    }
    return NULL;
}

const char *posting_lines_action_named(core_str_t action) {
    const posting_lines_action_entry *entry = posting_lines_action_find(action);
    return entry == NULL ? NULL : entry->name;
}

posting_action_verdict posting_lines_action_verdict(core_str_t action) {
    const posting_lines_action_entry *entry = posting_lines_action_find(action);
    return entry == NULL ? POSTING_ACTION_UNKNOWN : entry->verdict;
}

posting_action_verdict posting_lines_action_verdict_cstr(const char *action) {
    if (action == NULL) {
        return POSTING_ACTION_UNKNOWN;
    }
    return posting_lines_action_verdict(core_str_from_cstr(action));
}

void posting_view_buf_mark_action(posting_view_buf *buf, const char *action) {
    posting_action_verdict verdict;
    if (buf == NULL || buf->parts == NULL) {
        return;
    }
    buf->parts->flags |= POSTING_PARTS_FLAG_ACTION_SEEN | POSTING_PARTS_FLAG_ACTION_MARKED;
    verdict = posting_lines_action_verdict_cstr(action);
    if (verdict == POSTING_ACTION_UNKNOWN) {
        buf->parts->flags |= POSTING_PARTS_FLAG_UNKNOWN_ACTION;
    }
    if (verdict != POSTING_ACTION_YES) {
        buf->parts->flags |= POSTING_PARTS_FLAG_ACTION_AGAINST;
    }
}

void posting_view_buf_mark_online(posting_view_buf *buf, const char *action) {
    posting_action_verdict verdict;
    if (buf == NULL || buf->parts == NULL) {
        return;
    }
    verdict = posting_lines_action_verdict_cstr(action);
    if (verdict == POSTING_ACTION_UNKNOWN) {
        buf->parts->flags |= POSTING_PARTS_FLAG_UNKNOWN_ACTION;
    }
    if (verdict != POSTING_ACTION_YES) {
        buf->parts->flags |= POSTING_PARTS_FLAG_ONLINE_AGAINST;
    }
}

void posting_view_buf_mark_said_approve(posting_view_buf *buf) {
    if (buf == NULL || buf->parts == NULL) {
        return;
    }
    buf->parts->flags |= POSTING_PARTS_FLAG_SAID_APPROVE;
}

static bool posting_lines_has_unmarked_action(const posting_parts *parts) {
    if (parts == NULL) {
        return false;
    }
    if ((parts->flags & POSTING_PARTS_FLAG_ACTION_UNMARKED) != 0u) {
        return true;
    }
    return (parts->flags & POSTING_PARTS_FLAG_ACTION_SEEN) != 0u &&
           (parts->flags & POSTING_PARTS_FLAG_ACTION_MARKED) == 0u;
}

static void posting_lines_check_step_mark(const posting_lines_yes_ask *ask, posting_lines_yes_out *out) {
    const posting_parts *parts = ask->parts;
    if (ask->has_step != 0u) {
        if (parts == NULL || parts->against_yes != POSTING_STEP_FOR_YES) {
            out->can_approve = 0u;
        }
        if (parts == NULL || parts->against_yes == POSTING_STEP_UNDECIDED) {
            out->set_unread = 1u;
        }
    }
    if (parts != NULL && (parts->flags & POSTING_PARTS_FLAG_UNKNOWN_ACTION) != 0u) {
        out->can_approve = 0u;
        out->set_unread = 1u;
    }
    if (posting_lines_has_unmarked_action(parts)) {
        out->can_approve = 0u;
        out->set_unread = 1u;
    }
}

static bool posting_lines_list_allows(posting_action_verdict verdict, const posting_parts *parts) {
    bool said_approve = parts != NULL && (parts->flags & POSTING_PARTS_FLAG_SAID_APPROVE) != 0u;
    return verdict == POSTING_ACTION_YES || (verdict == POSTING_ACTION_ONLY_IF_SAID && said_approve);
}

static bool posting_lines_step_is_against(const posting_lines_yes_ask *ask) {
    return ask->has_step != 0u && (ask->parts == NULL || ask->parts->against_yes != POSTING_STEP_FOR_YES);
}

static bool posting_lines_needs_is_reason(const posting_lines_yes_ask *ask) {
    return ask->can_approve == 0u && ask->has_needs != 0u;
}

static bool posting_lines_has_reason(const posting_lines_yes_ask *ask, const posting_lines_yes_out *out) {
    if (posting_lines_step_is_against(ask) || posting_lines_needs_is_reason(ask)) {
        return true;
    }
    return out->fill_needs_from_refused != 0u || out->fill_needs_from_online != 0u;
}

static void posting_lines_check_list_action(const posting_lines_yes_ask *ask, posting_lines_yes_out *out) {
    posting_action_verdict verdict;
    if (ask->list_action == NULL) {
        return;
    }
    verdict = posting_lines_action_verdict_cstr(ask->list_action);
    if (posting_lines_list_allows(verdict, ask->parts)) {
        return;
    }
    out->can_approve = 0u;
    if (verdict == POSTING_ACTION_UNKNOWN) {
        out->set_unread = 1u;
    }
    if (ask->has_step == 0u) {
        out->fill_step_from_list = 1u;
    } else if (!posting_lines_has_reason(ask, out)) {
        out->fill_needs_from_list = 1u;
    }
}

static void posting_lines_check_flags(const posting_lines_yes_ask *ask, posting_lines_yes_out *out) {
    const posting_parts *parts = ask->parts;
    bool need_fill = !posting_lines_step_is_against(ask) && !posting_lines_needs_is_reason(ask);
    if (parts == NULL) {
        return;
    }
    if ((parts->flags & POSTING_PARTS_FLAG_ACTION_AGAINST) != 0u) {
        out->can_approve = 0u;
        if (need_fill) {
            out->fill_needs_from_refused = 1u;
        }
    }
    if ((parts->flags & POSTING_PARTS_FLAG_ONLINE_AGAINST) != 0u) {
        out->can_approve = 0u;
        if (need_fill && out->fill_needs_from_refused == 0u) {
            out->fill_needs_from_online = 1u;
        }
    }
}

posting_lines_yes_out posting_lines_decide_yes(const posting_lines_yes_ask *ask) {
    posting_lines_yes_out out = {0};
    if (ask == NULL) {
        return out;
    }
    out.can_approve = ask->can_approve != 0u ? 1u : 0u;
    posting_lines_check_step_mark(ask, &out);
    posting_lines_check_flags(ask, &out);
    posting_lines_check_list_action(ask, &out);
    return out;
}

#include "systems/posting/editorial/week_text/src/week_text_internal.h"

#include <string.h>

#include "systems/posting/editorial/posting_length/posting_length.h"

enum {
    WEEK_TEXT_MONTHS = 12,
    WEEK_TEXT_TEN = 10
};

typedef struct week_text_names {
    const char *long_days[WEEK_TEXT_DAYS];
    const char *short_days[WEEK_TEXT_DAYS];
    const char *long_months[WEEK_TEXT_MONTHS];
    const char *short_months[WEEK_TEXT_MONTHS];
} week_text_names;

typedef struct week_text_sink {
    char *data;
    size_t cap;
    size_t used;
    uint64_t units;
    uint8_t service;
    uint8_t overflow;
    uint8_t bad_utf8;
    uint8_t reserved[5];
} week_text_sink;

typedef struct week_text_render_cfg {
    const week_text_ask *ask;
    const week_text_plan *plan;
    const week_text_names *names;
    uint8_t form;
    uint8_t reserved[7];
} week_text_render_cfg;

static const week_text_names week_text_names_english = {
    {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"},
    {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"},
    {"January", "February", "March", "April", "May", "June",
     "July", "August", "September", "October", "November", "December"},
    {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"}
};

static const week_text_names week_text_names_bulgarian = {
    {"\xD0\x9F\xD0\xBE\xD0\xBD\xD0\xB5\xD0\xB4\xD0\xB5\xD0\xBB\xD0\xBD\xD0\xB8\xD0\xBA",
     "\xD0\x92\xD1\x82\xD0\xBE\xD1\x80\xD0\xBD\xD0\xB8\xD0\xBA",
     "\xD0\xA1\xD1\x80\xD1\x8F\xD0\xB4\xD0\xB0",
     "\xD0\xA7\xD0\xB5\xD1\x82\xD0\xB2\xD1\x8A\xD1\x80\xD1\x82\xD1\x8A\xD0\xBA",
     "\xD0\x9F\xD0\xB5\xD1\x82\xD1\x8A\xD0\xBA",
     "\xD0\xA1\xD1\x8A\xD0\xB1\xD0\xBE\xD1\x82\xD0\xB0",
     "\xD0\x9D\xD0\xB5\xD0\xB4\xD0\xB5\xD0\xBB\xD1\x8F"},
    {"\xD0\x9F\xD0\xBE\xD0\xBD", "\xD0\x92\xD1\x82", "\xD0\xA1\xD1\x80",
     "\xD0\xA7\xD0\xB5\xD1\x82", "\xD0\x9F\xD0\xB5\xD1\x82",
     "\xD0\xA1\xD1\x8A\xD0\xB1", "\xD0\x9D\xD0\xB5\xD0\xB4"},
    {"\xD1\x8F\xD0\xBD\xD1\x83\xD0\xB0\xD1\x80\xD0\xB8",
     "\xD1\x84\xD0\xB5\xD0\xB2\xD1\x80\xD1\x83\xD0\xB0\xD1\x80\xD0\xB8",
     "\xD0\xBC\xD0\xB0\xD1\x80\xD1\x82",
     "\xD0\xB0\xD0\xBF\xD1\x80\xD0\xB8\xD0\xBB",
     "\xD0\xBC\xD0\xB0\xD0\xB9",
     "\xD1\x8E\xD0\xBD\xD0\xB8",
     "\xD1\x8E\xD0\xBB\xD0\xB8",
     "\xD0\xB0\xD0\xB2\xD0\xB3\xD1\x83\xD1\x81\xD1\x82",
     "\xD1\x81\xD0\xB5\xD0\xBF\xD1\x82\xD0\xB5\xD0\xBC\xD0\xB2\xD1\x80\xD0\xB8",
     "\xD0\xBE\xD0\xBA\xD1\x82\xD0\xBE\xD0\xBC\xD0\xB2\xD1\x80\xD0\xB8",
     "\xD0\xBD\xD0\xBE\xD0\xB5\xD0\xBC\xD0\xB2\xD1\x80\xD0\xB8",
     "\xD0\xB4\xD0\xB5\xD0\xBA\xD0\xB5\xD0\xBC\xD0\xB2\xD1\x80\xD0\xB8"},
    {"\xD1\x8F\xD0\xBD\xD1\x83", "\xD1\x84\xD0\xB5\xD0\xB2", "\xD0\xBC\xD0\xB0\xD1\x80",
     "\xD0\xB0\xD0\xBF\xD1\x80", "\xD0\xBC\xD0\xB0\xD0\xB9", "\xD1\x8E\xD0\xBD\xD0\xB8",
     "\xD1\x8E\xD0\xBB\xD0\xB8", "\xD0\xB0\xD0\xB2\xD0\xB3", "\xD1\x81\xD0\xB5\xD0\xBF",
     "\xD0\xBE\xD0\xBA\xD1\x82", "\xD0\xBD\xD0\xBE\xD0\xB5", "\xD0\xB4\xD0\xB5\xD0\xBA"}
};

static const week_text_names *week_text_names_for(uint8_t language) {
    return language == POST_LANG_BG ? &week_text_names_bulgarian : &week_text_names_english;
}

static void week_text_put_str(week_text_sink *sink, core_str_t piece) {
    uint64_t units = 0u;
    if (piece.len == 0u || sink->bad_utf8 != 0u) {
        return;
    }
    if (!posting_length_units(sink->service, piece, &units) || units > UINT64_MAX - sink->units) {
        sink->bad_utf8 = 1u;
        return;
    }
    sink->units += units;
    if (sink->overflow != 0u || piece.len > sink->cap - sink->used) {
        sink->overflow = 1u;
        return;
    }
    memcpy(sink->data + sink->used, piece.ptr, piece.len);
    sink->used += piece.len;
}

static void week_text_put_cstr(week_text_sink *sink, const char *text) {
    week_text_put_str(sink, core_str_from_cstr(text));
}

static void week_text_put_num(week_text_sink *sink, uint8_t value, bool pad_two) {
    static const char digits[] = "0123456789";
    char pair[2] = {digits[(value / WEEK_TEXT_TEN) % WEEK_TEXT_TEN], digits[value % WEEK_TEXT_TEN]};
    size_t start = pad_two || value >= WEEK_TEXT_TEN ? 0u : 1u;
    week_text_put_str(sink, (core_str_t){pair + start, sizeof pair - start});
}

static void week_text_put_clock(week_text_sink *sink, const post_local_date *start) {
    week_text_put_num(sink, start->hour, true);
    week_text_put_cstr(sink, ":");
    week_text_put_num(sink, start->minute, true);
}

static void week_text_put_heading(week_text_sink *sink, const week_text_names *names, int32_t night_day, bool compact) {
    week_text_day parts = {0};
    if (!week_text_day_parts(night_day, &parts)) {
        sink->bad_utf8 = 1u;
        return;
    }
    week_text_put_cstr(sink, compact ? names->short_days[parts.weekday] : names->long_days[parts.weekday]);
    week_text_put_cstr(sink, compact ? " " : ", ");
    week_text_put_num(sink, parts.day, false);
    week_text_put_cstr(sink, " ");
    week_text_put_cstr(sink, compact ? names->short_months[parts.month - 1u] : names->long_months[parts.month - 1u]);
}

static void week_text_put_after_midnight(week_text_sink *sink, const week_text_names *names, const post_local_date *start) {
    week_text_day parts = {0};
    int32_t cal_day = 0;
    if (start->hour >= WEEK_TEXT_NIGHT_END_HOUR) {
        return;
    }
    if (!week_text_day_of(start, &cal_day) || !week_text_day_parts(cal_day, &parts)) {
        sink->bad_utf8 = 1u;
        return;
    }
    week_text_put_cstr(sink, " (");
    week_text_put_cstr(sink, names->short_days[parts.weekday]);
    week_text_put_cstr(sink, ")");
}

static void week_text_put_when(week_text_sink *sink, const week_text_render_cfg *cfg, const post_local_date *start, bool new_day) {
    if (cfg->form == WEEK_TEXT_FORM_SHORT) {
        week_text_put_heading(sink, cfg->names, week_text_known_day(start), true);
        week_text_put_cstr(sink, " ");
        week_text_put_clock(sink, start);
        return;
    }
    if (new_day) {
        week_text_put_heading(sink, cfg->names, week_text_night_of(start), false);
        week_text_put_cstr(sink, "\n");
    }
    week_text_put_clock(sink, start);
    week_text_put_after_midnight(sink, cfg->names, start);
}

static void week_text_put_item(week_text_sink *sink, const week_text_render_cfg *cfg,
                               uint8_t item_index, bool new_day) {
    const week_text_event *event = &cfg->ask->events[item_index];
    week_text_put_when(sink, cfg, &event->start, new_day);
    week_text_put_cstr(sink, " ");
    week_text_put_str(sink, event->title);
    if (cfg->form == WEEK_TEXT_FORM_FULL && cfg->ask->with_links != 0u && event->link.len > 0u) {
        week_text_put_cstr(sink, "\n");
        week_text_put_str(sink, event->link);
    }
}

static void week_text_put_edge(week_text_sink *sink, core_str_t line, const char *sep, bool before) {
    if (line.len == 0u) {
        return;
    }
    if (before) {
        week_text_put_cstr(sink, sep);
    }
    week_text_put_str(sink, line);
    if (!before) {
        week_text_put_cstr(sink, sep);
    }
}

static void week_text_put_all(week_text_sink *sink, const week_text_render_cfg *cfg) {
    const char *block_sep = cfg->form == WEEK_TEXT_FORM_SHORT ? "\n" : "\n\n";
    uint32_t index;
    int32_t last_night = -1;
    week_text_put_edge(sink, cfg->ask->opening, block_sep, false);
    for (index = 0u; index < cfg->plan->count; index++) {
        uint8_t item_index = cfg->plan->items[index];
        int32_t night_day = week_text_night_of(&cfg->ask->events[item_index].start);
        bool new_day = index == 0u || night_day != last_night;
        if (index > 0u) {
            week_text_put_cstr(sink, new_day ? block_sep : "\n");
        }
        week_text_put_item(sink, cfg, item_index, new_day);
        last_night = night_day;
    }
    week_text_put_edge(sink, cfg->ask->closing, block_sep, true);
}

static uint8_t week_text_outcome_byte(week_text_outcome status) {
    static const uint8_t codes[] = {
        [WEEK_TEXT_OK] = WEEK_TEXT_OK,
        [WEEK_TEXT_EMPTY] = WEEK_TEXT_EMPTY,
        [WEEK_TEXT_TOO_LONG] = WEEK_TEXT_TOO_LONG,
        [WEEK_TEXT_DUPLICATE_ID] = WEEK_TEXT_DUPLICATE_ID,
        [WEEK_TEXT_NO_TITLE] = WEEK_TEXT_NO_TITLE,
        [WEEK_TEXT_BAD_TEXT] = WEEK_TEXT_BAD_TEXT,
        [WEEK_TEXT_BAD_LANGUAGE] = WEEK_TEXT_BAD_LANGUAGE,
        [WEEK_TEXT_TOO_MANY_EVENTS] = WEEK_TEXT_TOO_MANY_EVENTS,
        [WEEK_TEXT_NO_SPACE] = WEEK_TEXT_NO_SPACE,
        [WEEK_TEXT_BAD_DATE] = WEEK_TEXT_BAD_DATE,
        [WEEK_TEXT_BAD_ARG] = WEEK_TEXT_BAD_ARG,
        [WEEK_TEXT_LINE_TOO_LONG] = WEEK_TEXT_LINE_TOO_LONG
    };
    return status <= WEEK_TEXT_LINE_TOO_LONG ? codes[status] : WEEK_TEXT_BAD_ARG;
}

static week_text_outcome week_text_try_form(const week_text_render_cfg *cfg, week_text_out *out,
                                            const editorial_channel_desc *desc, posting_length *size) {
    week_text_sink sink = {.data = out->text, .cap = out->cap, .service = cfg->ask->service};
    bool fits;
    week_text_put_all(&sink, cfg);
    if (sink.bad_utf8 != 0u) {
        return WEEK_TEXT_BAD_TEXT;
    }
    if (sink.overflow != 0u) {
        size->units = sink.units;
        return size->limit == 0u || sink.units <= size->limit ? WEEK_TEXT_NO_SPACE : WEEK_TEXT_TOO_LONG;
    }
    fits = posting_length_fits(desc, (core_str_t){out->text, sink.used}, cfg->ask->with_picture != 0u, size);
    if (size->limit == 0u && !posting_length_units(cfg->ask->service, (core_str_t){out->text, sink.used}, &size->units)) {
        return WEEK_TEXT_BAD_TEXT;
    }
    out->used = fits ? sink.used : 0u;
    out->form = fits ? cfg->form : WEEK_TEXT_FORM_NONE;
    return fits ? WEEK_TEXT_OK : WEEK_TEXT_TOO_LONG;
}

static size_t week_text_plan_steps(const week_text_ask *ask, const week_text_plan *plan, uint8_t steps[3]) {
    size_t count = 0u;
    steps[count] = WEEK_TEXT_FORM_FULL;
    count += 1u;
    if (ask->with_links != 0u && plan->has_links != 0u) {
        steps[count] = WEEK_TEXT_FORM_NO_LINKS;
        count += 1u;
    }
    steps[count] = WEEK_TEXT_FORM_SHORT;
    count += 1u;
    return count;
}

static week_text_outcome week_text_pick_form(const week_text_ask *ask, const week_text_plan *plan,
                                             week_text_out *out, posting_length *size) {
    editorial_channel_desc desc = {
        .text_max_chars = ask->text_max_units, .caption_max_chars = ask->caption_max_units, .service = ask->service};
    const week_text_names *names = week_text_names_for(ask->language);
    uint8_t steps[3];
    size_t step_count = week_text_plan_steps(ask, plan, steps);
    size_t step;
    week_text_outcome status = WEEK_TEXT_TOO_LONG;
    *size = posting_length_limits(&desc, ask->with_picture != 0u);
    for (step = 0u; step < step_count; step++) {
        week_text_render_cfg cfg = {.ask = ask, .plan = plan, .names = names, .form = steps[step]};
        status = week_text_try_form(&cfg, out, &desc, size);
        if (status != WEEK_TEXT_TOO_LONG) {
            return status;
        }
    }
    return status;
}

static bool week_text_reset_out(const week_text_ask *ask, week_text_out *out) {
    char *room = out->text;
    size_t cap = out->cap;
    memset(out, 0, sizeof *out);
    out->text = room;
    out->cap = cap;
    if (ask == NULL) {
        out->outcome = WEEK_TEXT_BAD_ARG;
        return false;
    }
    out->has_opening = ask->opening.len > 0u ? 1u : 0u;
    out->has_closing = ask->closing.len > 0u ? 1u : 0u;
    return true;
}

static void week_text_finish(const week_text_ask *ask, const week_text_plan *plan,
                             const posting_length *size, week_text_out *out) {
    out->cancelled = plan->cancelled;
    out->units = size->units;
    out->limit = size->limit;
    out->event_count = out->outcome == WEEK_TEXT_OK ? plan->count : 0u;
    out->over_by = out->outcome == WEEK_TEXT_TOO_LONG && size->units > size->limit ? size->units - size->limit : 0u;
    out->picture_open = ask->with_picture != 0u && (size->bare_limit == 0u || size->bare_limit > size->limit) ? 1u : 0u;
}

static bool week_text_out_usable(const week_text_out *out) {
    return out != NULL && (out->text != NULL || out->cap == 0u);
}

void week_text_make(const week_text_ask *ask, week_text_out *out) {
    week_text_plan plan = {0};
    posting_length size = {0};
    week_text_outcome status;
    if (!week_text_out_usable(out) || !week_text_reset_out(ask, out)) return;
    status = week_text_collect(ask, &plan);
    if (status == WEEK_TEXT_OK) {
        week_text_sort(ask->events, plan.items, plan.count);
        status = week_text_pick_form(ask, &plan, out, &size);
    }
    out->outcome = week_text_outcome_byte(status);
    week_text_finish(ask, &plan, &size, out);
}

static week_text_outcome week_text_outcome_of(uint8_t code) {
    static const week_text_outcome outcomes[] = {
        [WEEK_TEXT_OK] = WEEK_TEXT_OK,
        [WEEK_TEXT_EMPTY] = WEEK_TEXT_EMPTY,
        [WEEK_TEXT_TOO_LONG] = WEEK_TEXT_TOO_LONG,
        [WEEK_TEXT_DUPLICATE_ID] = WEEK_TEXT_DUPLICATE_ID,
        [WEEK_TEXT_NO_TITLE] = WEEK_TEXT_NO_TITLE,
        [WEEK_TEXT_BAD_TEXT] = WEEK_TEXT_BAD_TEXT,
        [WEEK_TEXT_BAD_LANGUAGE] = WEEK_TEXT_BAD_LANGUAGE,
        [WEEK_TEXT_TOO_MANY_EVENTS] = WEEK_TEXT_TOO_MANY_EVENTS,
        [WEEK_TEXT_NO_SPACE] = WEEK_TEXT_NO_SPACE,
        [WEEK_TEXT_BAD_DATE] = WEEK_TEXT_BAD_DATE,
        [WEEK_TEXT_BAD_ARG] = WEEK_TEXT_BAD_ARG,
        [WEEK_TEXT_LINE_TOO_LONG] = WEEK_TEXT_LINE_TOO_LONG
    };
    return code <= WEEK_TEXT_LINE_TOO_LONG ? outcomes[code] : WEEK_TEXT_BAD_ARG;
}

week_text_outcome week_text_build(const week_text_ask *ask, week_text_out *out) {
    week_text_make(ask, out);
    return week_text_out_usable(out) ? week_text_outcome_of(out->outcome) : WEEK_TEXT_BAD_ARG;
}

#include "systems/notices/foryou/from_releases/src/from_releases_internal.h"

#include <limits.h>
#include <string.h>

static bool users_ok(from_releases_users users) {
    return users >= FROM_RELEASES_USERS_UNKNOWN && users <= FROM_RELEASES_USERS_YES;
}

static bool subject_uses_parts(from_releases_fact_kind kind) {
    return kind == FROM_RELEASES_FACT_STOPPED || kind == FROM_RELEASES_FACT_WAY_BACK_FAILED ||
           kind == FROM_RELEASES_FACT_WENT_LIVE || kind == FROM_RELEASES_FACT_OUTGROWN ||
           kind == FROM_RELEASES_FACT_FIND;
}

static uint16_t notice_kind_for(from_releases_fact_kind kind) {
    static const uint16_t kinds[] = {
        [FROM_RELEASES_FACT_STOPPED] = NOTICE_KIND_RELEASE_STOPPED,
        [FROM_RELEASES_FACT_WAY_BACK_FAILED] = NOTICE_KIND_ROLLBACK_FAILED,
        [FROM_RELEASES_FACT_WENT_LIVE] = NOTICE_KIND_WENT_LIVE,
        [FROM_RELEASES_FACT_NOTHING_LANDS] = NOTICE_KIND_NOTHING_LANDS,
        [FROM_RELEASES_FACT_MACHINE_DOUBTED] = NOTICE_KIND_MACHINE_DOUBTED,
        [FROM_RELEASES_FACT_OUTGROWN] = NOTICE_KIND_PIECE_OVER_PRICE,
        [FROM_RELEASES_FACT_PROPOSAL] = NOTICE_KIND_USAGE_PROPOSAL,
        [FROM_RELEASES_FACT_FIND] = NOTICE_KIND_EXPLORER_FIND,
    };
    if (kind < FROM_RELEASES_FACT_STOPPED || kind > FROM_RELEASES_FACT_FIND) return 0;
    return kinds[kind];
}

static from_releases_result check_stopped(const from_releases_stopped *item) {
    if (item->item_id == 0 || !users_ok(item->users_hurt)) return FROM_RELEASES_BAD_FACT;
    bool names = from_releases_text_ok(item->application, true) && from_releases_text_ok(item->version, true);
    bool rest = from_releases_text_ok(item->step, true) && from_releases_text_ok(item->rule, true);
    return names && rest ? FROM_RELEASES_RAISED : FROM_RELEASES_BAD_TEXT;
}

static void write_stopped_words(from_releases_context *context, const from_releases_stopped *item) {
    from_releases_writer_begin(&context->writer, NOTICE_WORDS_MOST);
    from_releases_writer_text(&context->writer, "Release stopped at ");
    from_releases_writer_str(&context->writer, item->step);
    from_releases_writer_text(&context->writer, " (version ");
    from_releases_writer_str(&context->writer, item->version);
    from_releases_writer_text(&context->writer, "). Rule: ");
    from_releases_writer_str(&context->writer, item->rule);
    from_releases_writer_text(&context->writer, ". ");
    from_releases_put_users(&context->writer, item->users_hurt);
    context->raise.words_bytes = context->writer.part_len;
}

from_releases_result from_releases_raise_stopped(const from_releases_meta *meta, const from_releases_stopped *item,
                                                 from_releases_out *out) {
    from_releases_context context;
    from_releases_result prep = from_releases_prepare(NOTICE_KIND_RELEASE_STOPPED, meta, out, &context);
    if (prep != FROM_RELEASES_RAISED) return prep;
    if (item == NULL) return FROM_RELEASES_BAD_ARG;
    from_releases_result check = check_stopped(item);
    if (check != FROM_RELEASES_RAISED) return check;
    from_releases_init_raise(&context.raise, meta, context.row, meta->holds_up_known);
    from_releases_put_subject(context.raise.subject, item->item_id, item->cluster, item->epoch);
    context.raise.opens_number = item->item_id;
    if (item->users_hurt == FROM_RELEASES_USERS_YES) context.raise.facts |= NOTICE_FACT_USERS_HURT;
    from_releases_put_title(&context, item->application);
    write_stopped_words(&context, item);
    from_releases_put_choices(&context);
    return from_releases_finish(&context, out);
}

static void write_way_back_words(from_releases_context *context, const from_releases_way_back_failed *item) {
    from_releases_writer_begin(&context->writer, NOTICE_WORDS_MOST);
    from_releases_writer_text(&context->writer, "Way back failed (version ");
    from_releases_writer_str(&context->writer, item->version);
    from_releases_writer_text(&context->writer, "). Still running: ");
    from_releases_writer_str(&context->writer, item->still_running);
    from_releases_writer_text(&context->writer, ". ");
    from_releases_put_users(&context->writer, item->users_hurt);
    if (item->standstill) from_releases_writer_text(&context->writer, " Everything stands still.");
    context->raise.words_bytes = context->writer.part_len;
}

static from_releases_result check_way_back(const from_releases_way_back_failed *item) {
    if (item->item_id == 0 || !users_ok(item->users_hurt)) return FROM_RELEASES_BAD_FACT;
    bool names = from_releases_text_ok(item->application, true) && from_releases_text_ok(item->version, true);
    return names && from_releases_text_ok(item->still_running, true) ? FROM_RELEASES_RAISED : FROM_RELEASES_BAD_TEXT;
}

from_releases_result from_releases_raise_way_back_failed(const from_releases_meta *meta,
                                                         const from_releases_way_back_failed *item,
                                                         from_releases_out *out) {
    from_releases_context context;
    from_releases_result prep = from_releases_prepare(NOTICE_KIND_ROLLBACK_FAILED, meta, out, &context);
    if (prep != FROM_RELEASES_RAISED) return prep;
    if (item == NULL) return FROM_RELEASES_BAD_ARG;
    from_releases_result check = check_way_back(item);
    if (check != FROM_RELEASES_RAISED) return check;
    from_releases_init_raise(&context.raise, meta, context.row, meta->holds_up_known);
    from_releases_put_subject(context.raise.subject, item->item_id, item->cluster, item->epoch);
    context.raise.opens_number = item->item_id;
    if (item->users_hurt == FROM_RELEASES_USERS_YES) context.raise.facts |= NOTICE_FACT_USERS_HURT;
    if (item->standstill) context.raise.facts |= NOTICE_FACT_STANDS_STILL;
    from_releases_put_title(&context, item->application);
    write_way_back_words(&context, item);
    from_releases_put_choices(&context);
    return from_releases_finish(&context, out);
}

static bool went_live_step_ok(const from_releases_went_live *item) {
    if (item->item_id == 0) return false;
    if (item->step == FROM_RELEASES_STEP_ONE_PERSON || item->step == FROM_RELEASES_STEP_TEN_PERCENT) {
        return item->how_all == FROM_RELEASES_ALL_NONE && item->by_person == 0;
    }
    if (item->step != FROM_RELEASES_STEP_ALL) return false;
    if (item->how_all == FROM_RELEASES_ALL_BY_ITSELF) return item->by_person == 0;
    if (item->how_all == FROM_RELEASES_ALL_BY_PERSON) return item->by_person != 0;
    return false;
}

static void write_went_live_words(from_releases_context *context, const from_releases_went_live *item) {
    from_releases_writer_begin(&context->writer, NOTICE_WORDS_MOST);
    if (item->step == FROM_RELEASES_STEP_TEN_PERCENT) {
        from_releases_writer_text(&context->writer, "Went live for 10% (version ");
        from_releases_writer_str(&context->writer, item->version);
        from_releases_writer_text(&context->writer, "). Open to stop at any time.");
    } else if (item->how_all == FROM_RELEASES_ALL_BY_ITSELF) {
        from_releases_writer_text(&context->writer, "Went live for all (version ");
        from_releases_writer_str(&context->writer, item->version);
        from_releases_writer_text(&context->writer,
                                  "), by itself, after a day at 10% in which no figure got worse. Open to stop at any time.");
    } else {
        from_releases_writer_text(&context->writer, "Went live for all (version ");
        from_releases_writer_str(&context->writer, item->version);
        from_releases_writer_text(&context->writer, "), approved by person ");
        from_releases_writer_u64(&context->writer, item->by_person);
        from_releases_writer_text(&context->writer, ". Open to stop at any time.");
    }
    context->raise.words_bytes = context->writer.part_len;
}

from_releases_result from_releases_raise_went_live(const from_releases_meta *meta, const from_releases_went_live *item,
                                                   from_releases_out *out) {
    from_releases_context context;
    from_releases_result prep = from_releases_prepare(NOTICE_KIND_WENT_LIVE, meta, out, &context);
    if (prep != FROM_RELEASES_RAISED) return prep;
    if (item == NULL) return FROM_RELEASES_BAD_ARG;
    if (!went_live_step_ok(item)) return FROM_RELEASES_BAD_FACT;
    if (item->step == FROM_RELEASES_STEP_ONE_PERSON) return FROM_RELEASES_QUIET;
    if (meta->person == 0) return FROM_RELEASES_BAD_FACT;
    if (!from_releases_text_ok(item->application, true) || !from_releases_text_ok(item->version, true)) {
        return FROM_RELEASES_BAD_TEXT;
    }
    from_releases_init_raise(&context.raise, meta, context.row, meta->holds_up_known);
    from_releases_put_subject(context.raise.subject, item->item_id, item->cluster, item->epoch);
    context.raise.opens_number = item->item_id;
    from_releases_put_title(&context, item->application);
    write_went_live_words(&context, item);
    return from_releases_finish(&context, out);
}

static bool landing_times_ok(const from_releases_nothing_lands *item) {
    if (item->last_landing_s > item->now_s || item->waiting_since_s > item->now_s) return false;
    return item->waiting_count == 0 || item->waiting_since_s != 0;
}

static uint64_t landing_wait_s(const from_releases_nothing_lands *item) {
    bool landed_later = item->last_landing_s > item->waiting_since_s;
    return item->now_s - (landed_later ? item->last_landing_s : item->waiting_since_s);
}

static void write_landing_texts(from_releases_context *context, const from_releases_nothing_lands *item, bool to_owners) {
    context->raise.holds_up = item->waiting_count;
    from_releases_put_subject(context->raise.subject, item->line_id, 0, 0);
    if (to_owners) context->raise.facts |= NOTICE_FACT_STANDS_STILL;
    from_releases_writer_begin(&context->writer, NOTICE_TITLE_MOST);
    from_releases_writer_text(&context->writer, "Landing line ");
    from_releases_writer_u64(&context->writer, item->line_id);
    context->raise.title_bytes = context->writer.part_len;
    from_releases_writer_begin(&context->writer, NOTICE_WORDS_MOST);
    from_releases_writer_text(&context->writer, to_owners ? "Everything stands still: no landing for at least 60 minutes while "
                                                        : "No landing for at least 30 minutes while ");
    from_releases_writer_u64(&context->writer, item->waiting_count);
    from_releases_writer_text(&context->writer, " wait.");
    context->raise.words_bytes = context->writer.part_len;
}

from_releases_result from_releases_raise_nothing_lands(const from_releases_meta *meta,
                                                       const from_releases_nothing_lands *item,
                                                       from_releases_out *out) {
    from_releases_context context;
    from_releases_result prep = from_releases_prepare(NOTICE_KIND_NOTHING_LANDS, meta, out, &context);
    if (prep != FROM_RELEASES_RAISED) return prep;
    if (item == NULL) return FROM_RELEASES_BAD_ARG;
    if (item->line_id == 0) return FROM_RELEASES_BAD_FACT;
    if (!landing_times_ok(item)) return FROM_RELEASES_BAD_TIME;
    uint64_t elapsed_s = landing_wait_s(item);
    if (item->waiting_count == 0 || elapsed_s < FROM_RELEASES_LEAD_WAIT_S) return FROM_RELEASES_QUIET;
    bool to_owners = elapsed_s >= FROM_RELEASES_OWNERS_WAIT_S;
    from_releases_init_raise(&context.raise, meta, context.row, true);
    write_landing_texts(&context, item, to_owners);
    return from_releases_finish(&context, out);
}

static void write_machine_texts(from_releases_context *context, const from_releases_machine_doubted *item) {
    from_releases_put_subject(context->raise.subject, item->machine_id, 0, 0);
    context->raise.opens_number = item->machine_id;
    from_releases_writer_begin(&context->writer, NOTICE_TITLE_MOST);
    from_releases_writer_text(&context->writer, "Machine ");
    from_releases_writer_u64(&context->writer, item->machine_id);
    context->raise.title_bytes = context->writer.part_len;
    from_releases_writer_begin(&context->writer, NOTICE_WORDS_MOST);
    from_releases_writer_text(&context->writer, "Main failed on this machine too. Checks: ");
    from_releases_writer_str(&context->writer, item->checks);
    from_releases_writer_text(&context->writer, ".");
    context->raise.words_bytes = context->writer.part_len;
}

from_releases_result from_releases_raise_machine_doubted(const from_releases_meta *meta,
                                                         const from_releases_machine_doubted *item,
                                                         from_releases_out *out) {
    from_releases_context context;
    from_releases_result prep = from_releases_prepare(NOTICE_KIND_MACHINE_DOUBTED, meta, out, &context);
    if (prep != FROM_RELEASES_RAISED) return prep;
    if (item == NULL) return FROM_RELEASES_BAD_ARG;
    if (item->machine_id == 0) return FROM_RELEASES_BAD_FACT;
    if (!from_releases_text_ok(item->checks, true)) return FROM_RELEASES_BAD_TEXT;
    from_releases_init_raise(&context.raise, meta, context.row, meta->holds_up_known);
    write_machine_texts(&context, item);
    return from_releases_finish(&context, out);
}

static void write_over_what(from_releases_writer *writer, uint32_t over_what) {
    static const uint32_t bits[] = {FROM_RELEASES_OVER_PRICE, FROM_RELEASES_OVER_SIZE, FROM_RELEASES_OVER_DAYS};
    static const char *const names[] = {"price", "size", "days"};
    bool first = true;
    for (size_t index = 0; index < sizeof bits / sizeof bits[0]; index++) {
        if ((over_what & bits[index]) == 0) continue;
        if (!first) from_releases_writer_text(writer, "/");
        from_releases_writer_text(writer, names[index]);
        first = false;
    }
}

static void write_outgrown_words(from_releases_context *context, const from_releases_outgrown *item) {
    from_releases_writer_begin(&context->writer, NOTICE_WORDS_MOST);
    from_releases_writer_text(&context->writer, "Outgrew its ");
    write_over_what(&context->writer, item->over_what);
    from_releases_writer_text(&context->writer, ": ");
    from_releases_writer_str(&context->writer, item->reason);
    from_releases_writer_text(&context->writer, ".");
    context->raise.words_bytes = context->writer.part_len;
}

from_releases_result from_releases_raise_outgrown(const from_releases_meta *meta, const from_releases_outgrown *item,
                                                  from_releases_out *out) {
    from_releases_context context;
    from_releases_result prep = from_releases_prepare(NOTICE_KIND_PIECE_OVER_PRICE, meta, out, &context);
    if (prep != FROM_RELEASES_RAISED) return prep;
    if (item == NULL) return FROM_RELEASES_BAD_ARG;
    if (item->item_id == 0 || item->over_what == 0 || (item->over_what & ~((uint32_t)FROM_RELEASES_OVER_ALL)) != 0) {
        return FROM_RELEASES_BAD_FACT;
    }
    if (!from_releases_text_ok(item->title, true) || !from_releases_text_ok(item->reason, true)) {
        return FROM_RELEASES_BAD_TEXT;
    }
    from_releases_init_raise(&context.raise, meta, context.row, meta->holds_up_known);
    from_releases_put_subject(context.raise.subject, item->item_id, item->cluster, item->epoch);
    context.raise.opens_number = item->item_id;
    from_releases_put_title(&context, item->title);
    write_outgrown_words(&context, item);
    from_releases_put_choices(&context);
    return from_releases_finish(&context, out);
}

from_releases_result from_releases_raise_proposal(const from_releases_meta *meta, const from_releases_proposal *item,
                                                  from_releases_out *out) {
    from_releases_context context;
    from_releases_result prep = from_releases_prepare(NOTICE_KIND_USAGE_PROPOSAL, meta, out, &context);
    if (prep != FROM_RELEASES_RAISED) return prep;
    if (item == NULL) return FROM_RELEASES_BAD_ARG;
    if (item->proposal_id == 0) return FROM_RELEASES_BAD_FACT;
    if (!from_releases_text_ok(item->title, true) || !from_releases_text_ok(item->figures, true)) {
        return FROM_RELEASES_BAD_TEXT;
    }
    from_releases_init_raise(&context.raise, meta, context.row, meta->holds_up_known);
    from_releases_put_subject(context.raise.subject, item->proposal_id, 0, 0);
    from_releases_put_title(&context, item->title);
    from_releases_writer_begin(&context.writer, NOTICE_WORDS_MOST);
    from_releases_writer_text(&context.writer, "Proposal from use figures: ");
    from_releases_writer_str(&context.writer, item->figures);
    from_releases_writer_text(&context.writer, ".");
    context.raise.words_bytes = context.writer.part_len;
    from_releases_put_choices(&context);
    return from_releases_finish(&context, out);
}

static bool find_valid(const from_releases_find *item) {
    if (item->application_id == 0) return false;
    if (item->rule_number == 0) return item->count > 0 && item->detail.len == 0;
    return item->count == 0;
}

static void write_find_words(from_releases_context *context, const from_releases_find *item) {
    from_releases_writer_begin(&context->writer, NOTICE_WORDS_MOST);
    if (item->rule_number == 0) {
        from_releases_writer_text(&context->writer, "Explorer finds: ");
        from_releases_writer_u64(&context->writer, item->count);
        from_releases_writer_text(&context->writer, ".");
    } else {
        from_releases_writer_text(&context->writer, "Explorer find broke rule ");
        from_releases_writer_u64(&context->writer, item->rule_number);
        from_releases_writer_text(&context->writer, ".");
        if (item->detail.len > 0) {
            from_releases_writer_text(&context->writer, " ");
            from_releases_writer_str(&context->writer, item->detail);
        }
    }
    context->raise.words_bytes = context->writer.part_len;
}

from_releases_result from_releases_raise_find(const from_releases_meta *meta, const from_releases_find *item,
                                              from_releases_out *out) {
    from_releases_context context;
    from_releases_result prep = from_releases_prepare(NOTICE_KIND_EXPLORER_FIND, meta, out, &context);
    if (prep != FROM_RELEASES_RAISED) return prep;
    if (item == NULL) return FROM_RELEASES_BAD_ARG;
    if (!find_valid(item)) return FROM_RELEASES_BAD_FACT;
    if (!from_releases_text_ok(item->application, true) || !from_releases_text_ok(item->detail, false)) {
        return FROM_RELEASES_BAD_TEXT;
    }
    from_releases_init_raise(&context.raise, meta, context.row, meta->holds_up_known);
    from_releases_put_subject(context.raise.subject, item->application_id, item->day, item->rule_number);
    from_releases_put_title(&context, item->application);
    write_find_words(&context, item);
    return from_releases_finish(&context, out);
}

static bool over_source_ok(const from_releases_over_fact *fact) {
    if (fact->source == 0 || fact->source > (uint64_t)INT64_MAX) return false;
    return fact->source_system != 0 && fact->source_system <= NOTICE_SYSTEM_MOST;
}

static from_releases_result over_check(const from_releases_over_fact *fact, uint16_t number) {
    if (!over_source_ok(fact)) return FROM_RELEASES_BAD_SOURCE;
    if (number == 0 || fact->key == 0) return FROM_RELEASES_BAD_FACT;
    if (fact->how < NOTICE_HOW_OVER || fact->how > NOTICE_HOW_SILENCE) return FROM_RELEASES_BAD_FACT;
    if (!subject_uses_parts(fact->kind) && (fact->part_first != 0 || fact->part_second != 0)) return FROM_RELEASES_BAD_FACT;
    return FROM_RELEASES_OVER;
}

from_releases_result from_releases_over(const from_releases_over_fact *fact, from_releases_out *out) {
    if (fact == NULL || out == NULL || out->bytes == NULL) {
        if (out != NULL) out->len = 0;
        return FROM_RELEASES_BAD_ARG;
    }
    out->len = 0;
    uint16_t number = notice_kind_for(fact->kind);
    from_releases_result check = over_check(fact, number);
    if (check != FROM_RELEASES_OVER) return check;
    if (out->cap < sizeof(notice_over)) return FROM_RELEASES_NO_ROOM;
    notice_over over = {.source = fact->source, .person = fact->person, .kind = number,
                        .source_system = fact->source_system, .how = fact->how};
    from_releases_put_subject(over.subject, fact->key, fact->part_first, fact->part_second);
    memcpy(out->bytes, &over, sizeof over);
    out->len = sizeof over;
    return FROM_RELEASES_OVER;
}

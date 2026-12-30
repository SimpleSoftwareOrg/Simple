#include "systems/notices/foryou/from_work/src/from_work_internal.h"

#include <limits.h>
#include <string.h>

static uint16_t notice_kind_for(from_work_fact_kind kind) {
    static const uint16_t kinds[] = {
        [FROM_WORK_FACT_LIVE_ONLY_FOR_YOU] = NOTICE_KIND_LIVE_ONLY_FOR_YOU,
        [FROM_WORK_FACT_READY_FOR_REVIEW] = NOTICE_KIND_READY_FOR_REVIEW,
        [FROM_WORK_FACT_EXAMPLES_TO_CONFIRM] = NOTICE_KIND_EXAMPLES_TO_CONFIRM,
        [FROM_WORK_FACT_MOCKUPS_TO_LOOK_AT] = NOTICE_KIND_MOCKUPS_TO_LOOK_AT,
        [FROM_WORK_FACT_PRIORITY_SET] = NOTICE_KIND_PRIORITY_SET,
        [FROM_WORK_FACT_AGENT_QUESTION] = NOTICE_KIND_AGENT_QUESTION,
        [FROM_WORK_FACT_DONE] = NOTICE_KIND_DONE,
        [FROM_WORK_FACT_WENT_LIVE] = NOTICE_KIND_WENT_LIVE,
        [FROM_WORK_FACT_FAILED_HANDLED] = NOTICE_KIND_FAILED_HANDLED,
    };
    if (kind < FROM_WORK_FACT_LIVE_ONLY_FOR_YOU || kind > FROM_WORK_FACT_FAILED_HANDLED) return 0;
    return kinds[kind];
}

static bool is_question_kind(from_work_fact_kind kind) {
    return kind == FROM_WORK_FACT_LIVE_ONLY_FOR_YOU || kind == FROM_WORK_FACT_READY_FOR_REVIEW ||
           kind == FROM_WORK_FACT_EXAMPLES_TO_CONFIRM || kind == FROM_WORK_FACT_MOCKUPS_TO_LOOK_AT ||
           kind == FROM_WORK_FACT_AGENT_QUESTION;
}

static bool is_round_kind(from_work_fact_kind kind) {
    return kind == FROM_WORK_FACT_LIVE_ONLY_FOR_YOU || kind == FROM_WORK_FACT_READY_FOR_REVIEW ||
           kind == FROM_WORK_FACT_EXAMPLES_TO_CONFIRM || kind == FROM_WORK_FACT_MOCKUPS_TO_LOOK_AT;
}

static bool is_count_kind(from_work_fact_kind kind) {
    return kind == FROM_WORK_FACT_EXAMPLES_TO_CONFIRM || kind == FROM_WORK_FACT_MOCKUPS_TO_LOOK_AT;
}

static bool source_ok(uint64_t source, uint8_t source_system) {
    if (source == 0 || source > (uint64_t)INT64_MAX) return false;
    return source_system != 0 && source_system <= NOTICE_SYSTEM_MOST;
}

static bool wait_ok(const from_work_fact *fact, bool has_end) {
    if (fact->wait_mode > FROM_WORK_WAIT_FOREVER) return false;
    if (!has_end) return fact->wait_mode != FROM_WORK_WAIT_UNTIL && fact->until_s == 0 && fact->wait_seconds == 0;
    if (is_count_kind(fact->kind) && fact->wait_mode == FROM_WORK_WAIT_FOREVER) return false;
    if (fact->wait_mode == FROM_WORK_WAIT_UNTIL) return fact->until_s != 0;
    return fact->until_s == 0 && fact->wait_seconds == 0;
}

static bool round_ok(const from_work_fact *fact) {
    if (!is_round_kind(fact->kind)) return fact->round == 0 && fact->remarks_answered == 0 && !fact->again;
    if (fact->round == 0 || fact->round > FROM_WORK_ROUND_MOST) return false;
    if (fact->round == 1 && !fact->again && fact->remarks_answered != 0) return false;
    return true;
}

static bool person_ok(const from_work_fact *fact, const notice_kind_row *row) {
    if (row->rule.first == NOTICERULE_STEP_OWNERS) return fact->person == 0;
    return fact->person != 0;
}

static bool place_ok(const from_work_fact *fact) {
    if (fact->kind == FROM_WORK_FACT_LIVE_ONLY_FOR_YOU) return fact->place_state <= FROM_WORK_PLACE_COPY;
    return fact->place_state == FROM_WORK_PLACE_UNKNOWN;
}

static bool subject_key_ok(const from_work_fact *fact) {
    return is_question_kind(fact->kind) ? fact->ask.seq != 0 : fact->item.seq != 0;
}

static bool counts_ok(const from_work_fact *fact) {
    if (!fact->holds_up_known && fact->holds_up != 0) return false;
    return is_count_kind(fact->kind) ? fact->count > 0 : fact->count == 0;
}

static bool common_fact_ok(const from_work_fact *fact, const notice_kind_row *row) {
    if (!person_ok(fact, row) || !subject_key_ok(fact) || !place_ok(fact)) return false;
    if (!wait_ok(fact, row->has_end) || !round_ok(fact)) return false;
    return counts_ok(fact);
}

static bool texts_ok_for_live(const from_work_fact *fact) {
    if (fact->place_state == FROM_WORK_PLACE_LIVE) {
        return from_work_text_ok(fact->app_name, true) && fact->copy_reason.len == 0;
    }
    if (fact->place_state == FROM_WORK_PLACE_COPY) {
        return from_work_text_ok(fact->copy_reason, true) && from_work_text_ok(fact->app_name, false);
    }
    return from_work_text_ok(fact->app_name, false) && fact->copy_reason.len == 0;
}

static bool texts_ok_for_kind(const from_work_fact *fact) {
    if (!from_work_text_ok(fact->title, true)) return false;
    if (fact->kind == FROM_WORK_FACT_LIVE_ONLY_FOR_YOU) return texts_ok_for_live(fact);
    if (fact->kind == FROM_WORK_FACT_PRIORITY_SET) {
        return from_work_text_ok(fact->old_priority, true) && from_work_text_ok(fact->new_priority, true) &&
               from_work_text_ok(fact->reason, true);
    }
    if (fact->kind == FROM_WORK_FACT_AGENT_QUESTION) {
        return from_work_text_ok(fact->proposed, true) && from_work_text_ok(fact->silence_means, true);
    }
    if (fact->kind == FROM_WORK_FACT_FAILED_HANDLED) {
        return from_work_text_ok(fact->what_failed, true);
    }
    return true;
}

static uint8_t state_byte(from_work_place_state state) {
    if (state == FROM_WORK_PLACE_LIVE) return NOTICE_STATE_LIVE;
    if (state == FROM_WORK_PLACE_COPY) return NOTICE_STATE_COPY;
    return NOTICE_STATE_NOT_KNOWN;
}

static uint8_t opens_for(const from_work_fact *fact) {
    if (!is_question_kind(fact->kind)) return NOTICE_KINDS_OPEN_ITEM;
    if (fact->kind == FROM_WORK_FACT_LIVE_ONLY_FOR_YOU && fact->place_state != FROM_WORK_PLACE_UNKNOWN) return NOTICE_KINDS_OPEN_APPLICATION;
    return NOTICE_KINDS_OPEN_QUESTION;
}

static void init_raise_facts(from_work_context *context, const from_work_fact *fact) {
    if (fact->holds_up_known) {
        context->raise.holds_up = fact->holds_up;
    } else {
        context->raise.facts |= NOTICE_FACT_HOLDS_UP_NOT_KNOWN;
    }
    if (context->row->has_end && fact->wait_mode == FROM_WORK_WAIT_UNTIL) {
        context->raise.until_s = fact->until_s;
    } else if (context->row->has_end && fact->wait_mode == FROM_WORK_WAIT_UNKNOWN) {
        context->raise.facts |= NOTICE_FACT_UNTIL_NOT_KNOWN;
    }
}

static void init_raise(from_work_context *context, const from_work_fact *fact) {
    from_work_key subject_key = is_question_kind(fact->kind) ? fact->ask : fact->item;
    from_work_put_subject(context->raise.subject, subject_key);
    context->raise.source = fact->source;
    context->raise.opens_number = subject_key.seq;
    context->raise.person = fact->person;
    context->raise.place = fact->place;
    context->raise.project = fact->project;
    context->raise.kind = context->row->number;
    context->raise.source_system = fact->source_system;
    context->raise.opens = opens_for(fact);
    context->raise.state = state_byte(fact->place_state);
    init_raise_facts(context, fact);
}

enum { SECOND_ROUND = 2 };

static bool is_again(const from_work_fact *fact) {
    return fact->again || fact->round >= SECOND_ROUND;
}

static void write_live_words(from_work_writer *writer, const from_work_fact *fact) {
    if (is_again(fact)) {
        from_work_writer_text(writer, "Live for you again: ");
        from_work_put_remarks(writer, fact->remarks_answered);
        from_work_writer_text(writer, ". ");
    } else {
        from_work_writer_text(writer, "Live, only for you. ");
    }
    from_work_writer_text(writer, "See it in ");
    from_work_writer_str(writer, fact->app_name);
    from_work_writer_text(writer, ". Nobody else has it yet. ");
    from_work_writer_text(writer, "to more people starts 10% then everybody after a day with good figures; ");
    from_work_writer_text(writer, "send back switches it off for you; ask leaves it on.");
}

static void write_copy_words(from_work_writer *writer, const from_work_fact *fact) {
    if (is_again(fact)) {
        from_work_writer_text(writer, "Ready to try on a copy again: ");
        from_work_put_remarks(writer, fact->remarks_answered);
        from_work_writer_text(writer, ". ");
    } else {
        from_work_writer_text(writer, "Ready to try on a copy. ");
    }
    from_work_writer_text(writer, "This cannot be on for you alone. ");
    from_work_writer_str(writer, fact->copy_reason);
    from_work_writer_text(writer, ". You see it on a copy of the data; what you do there is not real. ");
    from_work_writer_text(writer, "to more people starts with a part of the users; ");
    from_work_writer_text(writer, "send back returns it to the work; ask keeps the question open.");
    if (fact->app_name.len > 0) {
        from_work_writer_text(writer, " App: ");
        from_work_writer_str(writer, fact->app_name);
        from_work_writer_text(writer, ".");
    }
}

static void write_unknown_place_words(from_work_writer *writer, const from_work_fact *fact) {
    if (is_again(fact)) {
        from_work_writer_text(writer, "Ready for your last look again: ");
        from_work_put_remarks(writer, fact->remarks_answered);
        from_work_writer_text(writer, ". ");
    } else {
        from_work_writer_text(writer, "Ready for your last look. ");
    }
    from_work_writer_text(writer, "Where it runs is not known. ");
    from_work_writer_text(writer, "to more people moves it forward; ");
    from_work_writer_text(writer, "send back returns it to the work; ask keeps the question open.");
    if (fact->app_name.len > 0) {
        from_work_writer_text(writer, " App: ");
        from_work_writer_str(writer, fact->app_name);
        from_work_writer_text(writer, ".");
    }
}

static void write_round_prefix(from_work_writer *writer, const from_work_fact *fact) {
    if (!is_again(fact)) return;
    from_work_writer_text(writer, "Round ");
    from_work_writer_u32(writer, fact->round);
    from_work_writer_text(writer, ": ");
    from_work_put_remarks(writer, fact->remarks_answered);
    from_work_writer_text(writer, ". ");
}

static void write_examples_or_mockups(from_work_writer *writer, const from_work_fact *fact) {
    write_round_prefix(writer, fact);
    if (fact->kind == FROM_WORK_FACT_EXAMPLES_TO_CONFIRM) {
        from_work_writer_text(writer, "Examples to confirm: ");
        from_work_writer_u32(writer, fact->count);
        from_work_writer_text(writer, fact->wait_mode == FROM_WORK_WAIT_UNTIL
                                          ? ". After the wait the work goes on and the examples stay marked \"not confirmed\"."
                                          : ". End of wait: not known. Without an answer the examples stay marked \"not confirmed\".");
        return;
    }
    from_work_writer_text(writer, "Mockups to look at: ");
    from_work_writer_u32(writer, fact->count);
    from_work_writer_text(writer, fact->count == 1 ? " variant" : " variants");
    from_work_writer_text(writer, fact->wait_mode == FROM_WORK_WAIT_UNTIL
                                      ? ". After the wait the first variant is built and marked \"nobody has looked\"."
                                      : ". End of wait: not known. Without an answer the first variant is built and marked \"nobody has looked\".");
}

static void write_agent_question_words(from_work_writer *writer, const from_work_fact *fact) {
    from_work_writer_text(writer, "Question of an agent. Proposed: ");
    from_work_writer_str(writer, fact->proposed);
    from_work_writer_text(writer, ". ");
    if (fact->wait_mode == FROM_WORK_WAIT_UNTIL && fact->wait_seconds > 0) {
        from_work_put_duration(writer, fact->wait_seconds);
    } else if (fact->wait_mode == FROM_WORK_WAIT_UNTIL) {
        from_work_writer_text(writer, "Waits until the set time");
    } else if (fact->wait_mode == FROM_WORK_WAIT_FOREVER) {
        from_work_writer_text(writer, "Waits until you answer");
    } else {
        from_work_writer_text(writer, "Wait length: not known");
    }
    from_work_writer_text(writer, ". Without an answer: ");
    from_work_writer_str(writer, fact->silence_means);
    from_work_writer_text(writer, ".");
}

static const char *handling_word(from_work_handling handling) {
    if (handling == FROM_WORK_HANDLE_TRIED_AGAIN) return "tried again";
    if (handling == FROM_WORK_HANDLE_WAITS) return "waits";
    if (handling == FROM_WORK_HANDLE_GIVEN_BACK) return "given back";
    return NULL;
}

static void write_priority_words(from_work_writer *writer, const from_work_fact *fact) {
    from_work_writer_text(writer, "Priority set by an agent: from ");
    from_work_writer_str(writer, fact->old_priority);
    from_work_writer_text(writer, " to ");
    from_work_writer_str(writer, fact->new_priority);
    from_work_writer_text(writer, ". Reason: ");
    from_work_writer_str(writer, fact->reason);
    from_work_writer_text(writer, ".");
}

static void write_item_words(from_work_writer *writer, const from_work_fact *fact) {
    if (fact->kind == FROM_WORK_FACT_PRIORITY_SET) {
        write_priority_words(writer, fact);
        return;
    }
    if (fact->kind == FROM_WORK_FACT_DONE) {
        from_work_writer_text(writer, "Done.");
        return;
    }
    if (fact->kind == FROM_WORK_FACT_WENT_LIVE) {
        from_work_writer_text(writer, "Live for everyone.");
        return;
    }
    from_work_writer_text(writer, "Failed: ");
    from_work_writer_str(writer, fact->what_failed);
    from_work_writer_text(writer, ". Now: ");
    from_work_writer_text(writer, handling_word(fact->handling));
    from_work_writer_text(writer, ".");
}

static void write_live_choice_words(from_work_writer *writer, const from_work_fact *fact) {
    if (fact->place_state == FROM_WORK_PLACE_LIVE) {
        write_live_words(writer, fact);
    } else if (fact->place_state == FROM_WORK_PLACE_COPY) {
        write_copy_words(writer, fact);
    } else {
        write_unknown_place_words(writer, fact);
    }
}

static void write_words(from_work_context *context, const from_work_fact *fact) {
    from_work_writer_begin(&context->writer, NOTICE_WORDS_MOST);
    if (fact->kind == FROM_WORK_FACT_LIVE_ONLY_FOR_YOU) {
        write_live_choice_words(&context->writer, fact);
    } else if (fact->kind == FROM_WORK_FACT_READY_FOR_REVIEW) {
        write_round_prefix(&context->writer, fact);
        from_work_writer_text(&context->writer, "Ready for review. It waits until you answer.");
    } else if (is_count_kind(fact->kind)) {
        write_examples_or_mockups(&context->writer, fact);
    } else if (fact->kind == FROM_WORK_FACT_AGENT_QUESTION) {
        write_agent_question_words(&context->writer, fact);
    } else {
        write_item_words(&context->writer, fact);
    }
    context->raise.words_bytes = context->writer.part_len;
}

static from_work_result check_raise_input(const from_work_fact *fact, const notice_kind_row **row_out) {
    if (!source_ok(fact->source, fact->source_system)) return FROM_WORK_BAD_SOURCE;
    uint16_t number = notice_kind_for(fact->kind);
    const notice_kind_row *row = notice_kinds_by_number(number);
    if (row == NULL || !common_fact_ok(fact, row)) return FROM_WORK_BAD_FACT;
    if (fact->kind == FROM_WORK_FACT_FAILED_HANDLED && handling_word(fact->handling) == NULL) return FROM_WORK_BAD_FACT;
    if (!texts_ok_for_kind(fact)) return FROM_WORK_BAD_TEXT;
    *row_out = row;
    return FROM_WORK_RAISED;
}

from_work_result from_work_raise(const from_work_fact *fact, from_work_out *out) {
    if (fact == NULL || out == NULL || out->bytes == NULL) {
        if (out != NULL) out->len = 0;
        return FROM_WORK_BAD_ARG;
    }
    out->len = 0;
    const notice_kind_row *row = NULL;
    from_work_result check = check_raise_input(fact, &row);
    if (check != FROM_WORK_RAISED) return check;
    from_work_context context;
    memset(&context, 0, sizeof context);
    context.row = row;
    from_work_writer_init(&context.writer, out);
    init_raise(&context, fact);
    from_work_put_title(&context, fact->title);
    write_words(&context, fact);
    return from_work_finish(&context, out);
}

static from_work_result over_check(const from_work_over_fact *fact, uint16_t number) {
    if (!source_ok(fact->source, fact->source_system)) return FROM_WORK_BAD_SOURCE;
    if (number == 0 || fact->key.seq == 0) return FROM_WORK_BAD_FACT;
    if (fact->how < NOTICE_HOW_OVER || fact->how > NOTICE_HOW_SILENCE) return FROM_WORK_BAD_FACT;
    return FROM_WORK_OVER;
}

from_work_result from_work_over(const from_work_over_fact *fact, from_work_out *out) {
    if (fact == NULL || out == NULL || out->bytes == NULL) {
        if (out != NULL) out->len = 0;
        return FROM_WORK_BAD_ARG;
    }
    out->len = 0;
    uint16_t number = notice_kind_for(fact->kind);
    from_work_result check = over_check(fact, number);
    if (check != FROM_WORK_OVER) return check;
    if (out->cap < sizeof(notice_over)) return FROM_WORK_NO_ROOM;
    notice_over over = {.source = fact->source, .person = fact->person, .kind = number,
                        .source_system = fact->source_system, .how = fact->how};
    from_work_put_subject(over.subject, fact->key);
    memcpy(out->bytes, &over, sizeof over);
    out->len = sizeof over;
    return FROM_WORK_OVER;
}

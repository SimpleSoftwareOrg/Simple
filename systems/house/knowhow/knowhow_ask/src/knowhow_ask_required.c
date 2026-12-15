#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

enum { POSITIONS = 32 };

static const char roles_note[] = " (roles are set with labour set_role)";

static void put_positions(rows *builder, uint32_t positions, const char *between) {
    rows_literal(builder, between);
    rows_literal(builder, "positions ");
    between = "";
    for (uint32_t position = 1; position <= POSITIONS; position++) {
        if ((positions & ((uint32_t)1u << (position - 1u))) == 0u) continue;
        rows_literal(builder, between);
        rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, position);
        between = ", ";
    }
}

static void put_roles(rows *builder, uint8_t roles, const char *between) {
    rows_literal(builder, between);
    if ((roles & KNOWHOW_ROLE_BAR) != 0u) rows_literal(builder, "bar");
    if ((roles & KNOWHOW_ROLES_ALL) == KNOWHOW_ROLES_ALL) rows_literal(builder, ", ");
    if ((roles & KNOWHOW_ROLE_DOOR) != 0u) rows_literal(builder, "door");
    rows_literal(builder, roles_note);
}

static void put_people(rows *builder, const house_roles_book *people, const knowhow_keep_marks *marks, const char *between) {
    uint32_t count = marks->reader_count < KNOWHOW_READERS_PEOPLE ? marks->reader_count : KNOWHOW_READERS_PEOPLE;
    for (uint32_t place = 0; place < count; place++) {
        rows_literal(builder, between);
        knowhow_ask_put_name(builder, people, marks->readers[place]);
        between = ", ";
    }
}

void knowhow_ask_put_required(rows *builder, const house_roles_book *people, const knowhow_keep_marks *marks) {
    const char *between = "";
    if (marks->everyone != 0u) {
        rows_literal(builder, "everyone");
        between = "; ";
    }
    put_people(builder, people, marks, between);
    if (marks->reader_count != 0u) between = "; ";
    if (marks->roles != 0u) put_roles(builder, marks->roles, between);
    if (marks->roles != 0u) between = "; ";
    if (marks->positions != 0u) put_positions(builder, marks->positions, between);
}

static bool staff_same(const knowhow_keep_marks *held, const knowhow_keep_marks *wanted) {
    return held->roles == wanted->roles && held->positions == wanted->positions;
}

static bool readers_same(const knowhow_keep_marks *held, const knowhow_keep_marks *wanted) {
    if (held->everyone != wanted->everyone || held->reader_count != wanted->reader_count) return false;
    return memcmp(held->readers, wanted->readers, sizeof held->readers) == 0;
}

typedef struct required_shown {
    const knowhow_ask_required *ask;
    const house_roles_book *people;
} required_shown;

static void fill_required(rows *builder, const void *subject) {
    const required_shown *shown = subject;
    const knowhow_keep_marks *wanted = &shown->ask->wanted;
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_literal(builder, "Article ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, shown->ask->article->article);
    if (wanted->everyone == 0u && wanted->reader_count == 0u && wanted->roles == 0u && wanted->positions == 0u) {
        rows_literal(builder, " is no longer required reading.\n");
        return;
    }
    rows_literal(builder, " is required reading for ");
    knowhow_ask_put_required(builder, shown->people, wanted);
    rows_literal(builder, ".\n");
}

static bool emit_staff(const knowhow_ask_run *run, const knowhow_ask_required *ask) {
    knowhow_required_set event = {.article = ask->article->article, .editor = run->caller.person,
                                  .positions = ask->wanted.positions, .roles = ask->wanted.roles};
    if (staff_same(&ask->article->marks, &ask->wanted)) return true;
    return knowhow_ask_emit_required_set(run->out, &event);
}

static bool emit_readers(const knowhow_ask_run *run, const knowhow_ask_required *ask) {
    knowhow_readers_set event = {.article = ask->article->article, .editor = run->caller.person,
                                 .everyone = ask->wanted.everyone, .count = ask->wanted.reader_count};
    if (readers_same(&ask->article->marks, &ask->wanted)) return true;
    memcpy(event.people, ask->wanted.readers, sizeof event.people);
    return knowhow_ask_emit_readers_set(run->out, &event);
}

void knowhow_ask_require_now(const knowhow_ask_run *run, const knowhow_ask_required *ask) {
    knowhow_ask_note note = {.head = "Article ", .first = ask->article->article,
                             .tail = " already has that required reading; nothing was changed."};
    required_shown shown = {.ask = ask, .people = run->facts.roles};
    rows_reply reply = {.fill = fill_required, .subject = &shown};
    if (staff_same(&ask->article->marks, &ask->wanted) && readers_same(&ask->article->marks, &ask->wanted)) {
        knowhow_ask_noted(run, &note);
        return;
    }
    if (emit_staff(run, ask) && emit_readers(run, ask)) knowhow_ask_reply(run->out, run->call->ticket.conn, &reply);
}

#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/tickets/tests/laketickets_kit.h"

enum { LIMIT_BIG_BODY = 262145 };

static laketickets_book limit_book;
static char limit_body[LIMIT_BIG_BODY + 256];
static char limit_line[LAKETICKETS_LINE_BYTES];

typedef struct limit_gen {
    uint32_t total;
    uint32_t next;
    uint32_t offset;
    bool with_closed;
    bool all_closed;
    char item[4096];
    uint32_t item_len;
} limit_gen;

static limit_gen limit_state;

static void start_limit_book(void) {
    laketickets_project project = {core_str_from_cstr("amber"), core_str_from_cstr("demo/amber"), 0, false};
    uint32_t line = 0;
    laketickets_start(&limit_book);
    (void)laketickets_add_project(&limit_book, &project);
    (void)laketickets_add_members(&limit_book, core_str_from_cstr("rosa\n"), &line);
}

static void make_item(limit_gen *gen) {
    if (gen->next == 0) {
        gen->item_len = 1;
        gen->item[0] = '[';
    } else if (gen->next > gen->total && gen->with_closed) {
        core_buf_t out;
        (void)core_buf_init(&out, gen->item, sizeof gen->item);
        core_buf_put_str(&out, core_str_from_cstr(",{\"number\":9999,\"state\":\"CLOSED\",\"title\":\"t\",\"body\":\"## Order\\n"));
        for (uint32_t index = 1; index <= 128; index++) {
            core_buf_put_str(&out, core_str_from_cstr("- after #"));
            core_buf_put_u64(&out, index);
            core_buf_put_str(&out, core_str_from_cstr("\\n"));
        }
        core_buf_put_str(&out, core_str_from_cstr("\",\"author\":{\"login\":\"rosa\"}}]"));
        gen->item_len = (uint32_t)core_buf_len(&out);
    } else if (gen->next > gen->total) {
        gen->item_len = 1;
        gen->item[0] = ']';
    } else {
        int wrote = snprintf(gen->item, sizeof gen->item, "%s{\"number\":%u,\"state\":\"%s\",\"title\":\"t\",\"body\":\"\",\"author\":{\"login\":\"rosa\"}}",
                             gen->next == 1 ? "" : ",", (unsigned)gen->next, gen->all_closed ? "CLOSED" : "OPEN");
        gen->item_len = wrote > 0 ? (uint32_t)wrote : 0;
    }
    gen->offset = 0;
    gen->next++;
}

static size_t read_gen(void *context, char *place, size_t room) {
    limit_gen *gen = (limit_gen *)context;
    size_t sent = 0;
    while (sent < room) {
        size_t take;
        if (gen->offset == gen->item_len) {
            if (gen->next > gen->total + 1) break;
            make_item(gen);
        }
        take = gen->item_len - gen->offset;
        if (take > room - sent) take = room - sent;
        memcpy(place + sent, gen->item + gen->offset, take);
        gen->offset += (uint32_t)take;
        sent += take;
    }
    return sent;
}

static void add_repeated_body(core_buf_t *out, uint32_t number, char sign, uint32_t count) {
    core_buf_put_str(out, core_str_from_cstr("{\"number\":"));
    core_buf_put_u64(out, number);
    core_buf_put_str(out, core_str_from_cstr(",\"state\":\"OPEN\",\"title\":\"t\",\"body\":\""));
    for (uint32_t index = 0; index < count; index++) core_buf_put_char(out, sign);
    core_buf_put_str(out, core_str_from_cstr("\",\"author\":{\"login\":\"rosa\"}}"));
}

static void t_a_long_text_is_a_row(ctest_t *test) {
    core_buf_t out;
    start_limit_book();
    (void)core_buf_init(&out, limit_body, sizeof limit_body);
    core_buf_put_char(&out, '[');
    add_repeated_body(&out, 1, 'a', 32768);
    core_buf_put_char(&out, ',');
    add_repeated_body(&out, 2, 'a', 32769);
    core_buf_put_char(&out, ']');
    CHECK_EQ_I64(test, laketickets_kit_read_text(&limit_book, 0, core_buf_str(&out), 0), LAKETICKETS_DONE);
    laketickets_finish(&limit_book);
    CHECK_EQ_I64(test, limit_book.rows[0].becomes, LAKETICKETS_NOTE);
    CHECK_EQ_U64(test, limit_book.rows[1].look, LAKETICKETS_TOO_LONG);
    CHECK(test, limit_book.rows[1].has_digest && limit_book.rows[1].length == 32769);
    start_limit_book();
    (void)core_buf_init(&out, limit_body, sizeof limit_body);
    core_buf_put_char(&out, '[');
    add_repeated_body(&out, 3, 'a', LIMIT_BIG_BODY);
    core_buf_put_char(&out, ']');
    CHECK_EQ_I64(test, laketickets_kit_read_text(&limit_book, 0, core_buf_str(&out), 0), LAKETICKETS_DONE);
    laketickets_finish(&limit_book);
    CHECK_EQ_U64(test, limit_book.rows[0].look, LAKETICKETS_TOO_LONG);
    CHECK(test, !limit_book.rows[0].has_digest && limit_book.rows[0].length == 0);
}

static void t_what_was_cut_is_named(ctest_t *test) {
    core_buf_t out;
    laketickets_kit_begin();
    (void)core_buf_init(&out, limit_body, sizeof limit_body);
    core_buf_put_str(&out, core_str_from_cstr("## Goal\na\n## Done when\n"));
    for (uint32_t index = 0; index < 65; index++) core_buf_put_str(&out, core_str_from_cstr("- [ ] b\n"));
    laketickets_kit_ticket(1, "OPEN", core_buf_cstr(&out));
    (void)core_buf_init(&out, limit_body, sizeof limit_body);
    core_buf_put_str(&out, core_str_from_cstr("## Goal\na\n## Done when\n"));
    for (uint32_t index = 0; index < 64; index++) core_buf_put_str(&out, core_str_from_cstr("- [ ] b\n"));
    laketickets_kit_ticket(2, "OPEN", core_buf_cstr(&out));
    CHECK_EQ_STR(test, laketickets_kit_said(false), "1 look[cut]; 2 task");
}

static void t_as_many_tickets_as_fit(ctest_t *test) {
    laketickets_source source = {read_gen, &limit_state};
    limit_state = (limit_gen){LAKETICKETS_ROWS_MOST, 0, 0, false, false, {0}, 0};
    start_limit_book();
    CHECK_EQ_I64(test, laketickets_read(&limit_book, 0, &source), LAKETICKETS_DONE);
    limit_state = (limit_gen){LAKETICKETS_ROWS_MOST + 1, 0, 0, false, false, {0}, 0};
    start_limit_book();
    CHECK_EQ_I64(test, laketickets_read(&limit_book, 0, &source), LAKETICKETS_TOO_MANY);
    CHECK_EQ_U64(test, limit_book.counts[0].listed, limit_book.counts[0].closed + limit_book.counts[0].rows);
    limit_state = (limit_gen){LAKETICKETS_CLOSED_MOST + 1, 0, 0, false, true, {0}, 0};
    start_limit_book();
    CHECK_EQ_I64(test, laketickets_read(&limit_book, 0, &source), LAKETICKETS_TOO_MANY);
    CHECK_EQ_U64(test, limit_book.counts[0].listed, limit_book.counts[0].closed + limit_book.counts[0].rows);
    limit_state = (limit_gen){LAKETICKETS_ROWS_MOST, 0, 0, true, false, {0}, 0};
    start_limit_book();
    CHECK_EQ_I64(test, laketickets_read(&limit_book, 0, &source), LAKETICKETS_DONE);
    CHECK_EQ_U64(test, limit_book.tie_count, 0);
}

static void t_the_largest_line_fits(ctest_t *test) {
    core_buf_t out;
    core_buf_t line;
    char quotes[LAKETICKETS_TITLE_BYTES + 1];
    memset(quotes, '"', LAKETICKETS_TITLE_BYTES);
    quotes[LAKETICKETS_TITLE_BYTES] = '\0';
    laketickets_kit_begin();
    (void)core_buf_init(&out, limit_body, sizeof limit_body);
    core_buf_put_str(&out, core_str_from_cstr("## Goal\na\n## Done when\n- [ ] b\n## Order\n"));
    for (uint32_t index = 0; index < 128; index++) {
        core_buf_put_str(&out, core_str_from_cstr("- after other/place#"));
        core_buf_put_u64(&out, 4294967295u - index);
        core_buf_put_char(&out, '\n');
    }
    laketickets_kit_titled(1, quotes, core_buf_cstr(&out));
    (void)laketickets_kit_said(false);
    (void)core_buf_init(&line, limit_line, sizeof limit_line);
    CHECK(test, laketickets_put_json(laketickets_kit_book(), 0, &line));
    CHECK(test, core_buf_len(&line) < LAKETICKETS_LINE_BYTES);
}

CTEST_SUITE("laketickets_limits",
            {"a_long_text_is_a_row", t_a_long_text_is_a_row},
            {"what_was_cut_is_named", t_what_was_cut_is_named},
            {"as_many_tickets_as_fit", t_as_many_tickets_as_fit},
            {"the_largest_line_fits", t_the_largest_line_fits})

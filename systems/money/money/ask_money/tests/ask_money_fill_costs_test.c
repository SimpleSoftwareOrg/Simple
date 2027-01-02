#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"

enum {
  ADD = MONEY_TOOL_ADD_COST_LINE,
  RATE = MONEY_TOOL_SET_COST_RATE,
  COST = MONEY_TOOL_SET_COST,
  FILL = MONEY_TOOL_FILL_COSTS,
  ARGUMENTS_MAX = 8192,
  TWENTY_FOUR = 24,
  DIRECT_BUF = 4200
};

static const int64_t call_time_us = 1801526400000000;
static const char gala_uuid[] = "11111111-1111-4111-8111-111111111111";
static const char early_uuid[] = "22222222-2222-4222-8222-222222222222";
static const char late_uuid[] = "33333333-3333-4333-8333-333333333333";

static char said[ASK_MONEY_TEXT_BYTES + 1];
static char whole[ARGUMENTS_MAX];
static uint8_t outcome;
static uint32_t facts;
static costs_book cap_book;
static money_venue_venue cap_venue;
static money_sales_shared_sales cap_sales;
static _Alignas(16) unsigned char cap_scratch[sizeof(ask_money_scratch)];
static unsigned char cap_buf[DIRECT_BUF];

static void keep(const unsigned char *payload, uint32_t bytes) {
  money_answered_money answered;
  uint32_t length = bytes - (uint32_t)sizeof answered;
  memcpy(&answered, payload, sizeof answered);
  outcome = answered.outcome;
  if (length > ASK_MONEY_TEXT_BYTES)
    length = 0;
  memcpy(said, payload + sizeof answered, length);
  said[length] = 0;
}

static bool read_outputs(void) {
  const unsigned char *payload = NULL;
  uint32_t bytes = 0;
  uint32_t outputs = ask_money_bench_outputs();
  said[0] = 0;
  outcome = 0;
  facts = 0;
  for (uint32_t index = 0; index < outputs; index++) {
    bool answer = ask_money_bench_output_kind(index) == MONEY_ANSWERED_MONEY;
    if (!answer)
      facts++;
    else if (index + 1u != outputs)
      return false;
    if (answer && ask_money_bench_output_payload(index, &payload, &bytes))
      keep(payload, bytes);
  }
  return outcome != 0;
}

static bool answers(uint16_t tool, const char *arguments, uint8_t wanted,
                    const char *words) {
  (void)snprintf(whole, sizeof whole, "{%s}", arguments);
  if (ask_money_bench_step(tool, whole, call_time_us) != EVTEST_OK ||
      !read_outputs())
    return false;
  if (wanted != MONEY_OUTCOME_CHANGED && facts != 0)
    return false;
  return outcome == wanted && strstr(said, words) != NULL;
}

static bool done(uint16_t tool, const char *arguments, uint32_t seen) {
  static char yes[ARGUMENTS_MAX];
  (void)snprintf(yes, sizeof yes, "%s,\"confirm\":true,\"seen\":%u", arguments,
                 seen);
  return answers(tool, yes, MONEY_OUTCOME_CHANGED, "\nDone");
}

static bool setup_base(void) {
  if (!ask_money_bench_reset())
    return false;
  if (!ask_money_bench_event(gala_uuid, "2027-01-08", 23, 6) ||
      !ask_money_bench_draft(gala_uuid, "Gala"))
    return false;
  if (!ask_money_bench_event(early_uuid, "2027-01-15", 20, 3) ||
      !ask_money_bench_draft(early_uuid, "Early"))
    return false;
  if (!ask_money_bench_event(late_uuid, "2027-01-15", 23, 6) ||
      !ask_money_bench_draft(late_uuid, "Late"))
    return false;
  return done(ADD, "\"name\":\"Cleaning\",\"how\":\"per_hour\"", 0) &&
         done(ADD, "\"name\":\"DJ\",\"how\":\"per_night\"", 1) &&
         done(ADD, "\"name\":\"Rent\",\"how\":\"per_month\"", 2) &&
         done(ADD, "\"name\":\"Ushers\",\"how\":\"per_person_event\"", 3) &&
         done(RATE,
              "\"line\":\"Cleaning\",\"from\":\"2027-01-10\",\"amount\":10,"
              "\"vat\":0,\"paid\":\"bank\"",
              1);
}

static int64_t read_seen_value(void) {
  const char *mark = strstr(said, "seen ");
  int64_t value = 0;
  if (mark == NULL)
    return -1;
  mark += 5;
  if (*mark < '0' || *mark > '9')
    return -1;
  while (*mark >= '0' && *mark <= '9') {
    value = value * 10 + (int64_t)(*mark - '0');
    mark++;
  }
  return value;
}

static bool done_seen(uint16_t tool, const char *arguments, int64_t seen) {
  static char yes[ARGUMENTS_MAX];
  (void)snprintf(yes, sizeof yes, "%s,\"confirm\":true,\"seen\":%lld",
                 arguments, (long long)seen);
  return answers(tool, yes, MONEY_OUTCOME_CHANGED, "\nDone");
}

static bool done_fill(const char *arguments) {
  if (!answers(FILL, arguments, MONEY_OUTCOME_READ, "seen "))
    return false;
  return done_seen(FILL, arguments, read_seen_value());
}

static void t_two_steps_nearest_rate_and_same_call_twice(ctest_t *test) {
  const char *args =
      "\"month\":\"2027-01\",\"rows\":["
      "{\"line\":\"Cleaning\",\"date\":\"2027-01-02\",\"number\":6},"
      "{\"line\":\"Cleaning\",\"date\":\"2027-01-05\",\"number\":6},"
      "{\"line\":\"Cleaning\",\"date\":\"2027-01-08\",\"number\":6}],"
      "\"reason\":\"sheet\"";
  CHECK(test, setup_base());
  CHECK(test, answers(FILL, args, MONEY_OUTCOME_READ,
                      "Cleaning on 3 nights: 6 hours, 60.00 EUR each, 180.00 "
                      "EUR together"));
  CHECK(test, strstr(said, "nearest rate from 2027-01-10") != NULL);
  CHECK(test, strstr(said, "paid by bank") != NULL);
  CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
  CHECK(test, done_seen(FILL, args, read_seen_value()));
  CHECK_EQ_U64(test, facts, 3);
  CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 3);
  CHECK(test, answers(FILL, args, MONEY_OUTCOME_UNCHANGED, "Unchanged"));
}

static void t_any_change_in_costs_refuses_old_seen(ctest_t *test) {
  const char *args = "\"month\":\"2027-01\",\"rows\":[{\"line\":\"Cleaning\","
                     "\"date\":\"2027-01-12\",\"number\":4}]";
  const char *other =
      "\"line\":\"DJ\",\"date\":\"2027-01-12\",\"amount\":50,\"vat\":0";
  static char stale[ARGUMENTS_MAX];
  int64_t first_seen;
  CHECK(test, setup_base());
  CHECK(test, answers(FILL, args, MONEY_OUTCOME_READ, "seen "));
  first_seen = read_seen_value();
  CHECK(test, done(COST, other, 2));
  CHECK(test, answers(FILL,
                      "\"month\":\"2027-01\",\"rows\":[{\"line\":\"Cleaning\","
                      "\"date\":\"2027-01-12\",\"number\":4}],"
                      "\"confirm\":true",
                      MONEY_OUTCOME_REFUSED, "confirm needs seen"));
  (void)snprintf(stale, sizeof stale, "%s,\"confirm\":true,\"seen\":%lld", args,
                 (long long)first_seen);
  CHECK(test, answers(FILL, stale, MONEY_OUTCOME_REFUSED, "New look:"));
  CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 1);
  CHECK(test, done_seen(FILL, args, read_seen_value()));
  CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 2);
}

static void t_vat_and_paid_precedence_and_refusal(ctest_t *test) {
  const char *no_rate_no_vat = "\"month\":\"2027-01\",\"rows\":[{\"line\":"
                               "\"DJ\",\"date\":\"2027-01-08\",\"amount\":80}]";
  const char *zero_only = "\"month\":\"2027-01\",\"rows\":[{\"line\":"
                          "\"Cleaning\",\"date\":\"2027-01-02\",\"amount\":0}]";
  const char *from_entry = "\"month\":\"2027-01\",\"rows\":[{\"line\":\"DJ\","
                           "\"date\":\"2027-01-08\",\"amount\":90}]";
  CHECK(test, setup_base());
  CHECK(test, answers(FILL, no_rate_no_vat, MONEY_OUTCOME_REFUSED,
                      "row 1 (\"DJ\"): vat is not known"));
  CHECK(test, done_fill(zero_only));
  CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 0);
  CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.amount_cents, 0);
  CHECK(test, done(COST,
                   "\"line\":\"DJ\",\"date\":\"2027-01-08\",\"amount\":100,"
                   "\"vat\":20,\"paid\":\"cash\"",
                   2));
  CHECK(test, done_fill(from_entry));
  CHECK_EQ_U64(test, ask_money_bench_costs()->entry[2].said.vat, 2000);
  CHECK_EQ_U64(test, ask_money_bench_costs()->entry[2].said.paid,
               MONEY_COSTS_PAID_CASH);
}

static void t_refused_middle_row_writes_nothing(ctest_t *test) {
  const char *outside =
      "\"month\":\"2027-01\",\"rows\":["
      "{\"line\":\"Cleaning\",\"date\":\"2027-01-12\",\"number\":2},"
      "{\"line\":\"Cleaning\",\"date\":\"2027-02-01\",\"number\":2}],"
      "\"confirm\":true,\"seen\":5";
  const char *twice =
      "\"month\":\"2027-01\",\"rows\":["
      "{\"line\":\"Cleaning\",\"date\":\"2027-01-12\",\"number\":2},"
      "{\"line\":\"Cleaning\",\"date\":\"2027-01-12\",\"number\":3}],"
      "\"confirm\":true,\"seen\":5";
  const char *two_events =
      "\"month\":\"2027-01\",\"rows\":["
      "{\"line\":\"Cleaning\",\"date\":\"2027-01-12\",\"number\":2},"
      "{\"line\":\"Ushers\",\"date\":\"2027-01-15\",\"amount\":40}],"
      "\"confirm\":true,\"seen\":5";
  const char *monthly_date =
      "\"month\":\"2027-01\",\"rows\":["
      "{\"line\":\"Cleaning\",\"date\":\"2027-01-12\",\"number\":2},"
      "{\"line\":\"Rent\",\"date\":\"2027-01-01\",\"amount\":500}]";
  CHECK(test, setup_base());
  CHECK(test, answers(FILL, outside, MONEY_OUTCOME_REFUSED,
                      "row 2 (\"Cleaning\"): date is outside"));
  CHECK(test, answers(FILL, twice, MONEY_OUTCOME_REFUSED,
                      "row 2 (\"Cleaning\"): is named twice"));
  CHECK(test, answers(FILL, two_events, MONEY_OUTCOME_REFUSED,
                      "row 2 (\"Ushers\"): has more than one fitting event"));
  CHECK(test, answers(FILL, monthly_date, MONEY_OUTCOME_REFUSED,
                      "row 2 (\"Rent\"): is per month"));
  CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

static size_t build_fill(char *buf, size_t cap, uint32_t count) {
  size_t used = (size_t)snprintf(buf, cap, "\"month\":\"2027-01\",\"rows\":[");
  for (uint32_t i = 0; i < count; i++) {
    uint32_t line = (i % 4u) + 1u;
    uint32_t day = (i / 4u) + 1u;
    used += (size_t)snprintf(
        buf + used, cap - used,
        "%s{\"line\":\"Line %02u\",\"date\":\"2027-01-%02u\",\"amount\":%u}",
        i == 0 ? "" : ",", line, day, i + 1u);
  }
  return used + (size_t)snprintf(buf + used, cap - used, "]");
}

static void t_twenty_four_rows_fit_and_twenty_five_refused(ctest_t *test) {
  static char twenty_four[ARGUMENTS_MAX];
  static char twenty_five[ARGUMENTS_MAX];
  char add[128];
  CHECK(test, ask_money_bench_reset());
  for (uint32_t i = 1; i <= 4; i++) {
    (void)snprintf(add, sizeof add,
                   "\"name\":\"Line %02u\",\"how\":\"per_night\"", i);
    CHECK(test, done(ADD, add, i - 1u));
  }
  for (uint32_t i = 1; i <= 4; i++) {
    (void)snprintf(add, sizeof add,
                   "\"line\":\"Line "
                   "%02u\",\"from\":\"2027-01-01\",\"amount\":10,\"vat\":0",
                   i);
    CHECK(test, done(RATE, add, i));
  }
  (void)build_fill(twenty_four, sizeof twenty_four, TWENTY_FOUR);
  (void)build_fill(twenty_five, sizeof twenty_five, TWENTY_FOUR + 1u);
  CHECK(test, answers(FILL, twenty_four, MONEY_OUTCOME_READ, "seen "));
  CHECK(test, strlen(said) <= ASK_MONEY_TEXT_BYTES);
  CHECK(test, done_seen(FILL, twenty_four, read_seen_value()));
  CHECK_EQ_U64(test, facts, TWENTY_FOUR);
  CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, TWENTY_FOUR);
  CHECK(test, answers(FILL, twenty_five, MONEY_OUTCOME_BAD_ARGUMENTS,
                      "At most 24 at once: save some first."));
  CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, TWENTY_FOUR);
}

static unsigned char *cap_reserve(ev_out *out, uint16_t kind, uint32_t len) {
  (void)out;
  (void)kind;
  return len <= sizeof cap_buf ? cap_buf : NULL;
}

static void cap_commit(ev_out *out) { (void)out; }

static void *cap_get_scratch(ev_out *out, uint32_t *bytes) {
  (void)out;
  *bytes = sizeof cap_scratch;
  return cap_scratch;
}

static void t_full_book_refuses_and_writes_nothing(ctest_t *test) {
  static const ev_out_ops ops = {
      .reserve = cap_reserve, .commit = cap_commit, .scratch = cap_get_scratch};
  static const char body[] =
      "{\"month\":\"2027-01\",\"rows\":["
      "{\"line\":\"A\",\"date\":\"2027-01-02\",\"amount\":10},"
      "{\"line\":\"A\",\"date\":\"2027-01-03\",\"amount\":10}],\"confirm\":"
      "true,\"seen\":2}";
  ev_view_read reads[3] = {{.state = &cap_venue, .bytes = sizeof cap_venue},
                           {.state = &cap_book, .bytes = sizeof cap_book},
                           {.state = &cap_sales, .bytes = sizeof cap_sales}};
  ev_view view = {.reads = reads,
                  .read_count = 3,
                  .tail = (const unsigned char *)body,
                  .tail_bytes = (uint32_t)strlen(body)};
  ev_out out = {.ops = &ops};
  ev_head head = {.kind = MONEY_CALL_ASKED, .time_us = call_time_us};
  call_request call = ask_money_bench_call(FILL, view.tail_bytes);
  money_answered_money answered;
  memset(&cap_book, 0, sizeof cap_book);
  memset(&cap_venue, 0, sizeof cap_venue);
  memset(&cap_sales, 0, sizeof cap_sales);
  cap_venue.people.person[0] = (money_venue_person){
      .number = BENCH_OWNER, .active = 1, .email = "owner@example.org"};
  cap_venue.people.n_people = 1;
  cap_venue.owners = (money_venue_owners){
      .held = 1, .count = 1, .length = {17}, .email = {"owner@example.org"}};
  cap_book.n_lines = 1;
  cap_book.line[0] = (costs_line){.fact = 1,
                                  .how = MONEY_COSTS_PER_NIGHT,
                                  .result = MONEY_COSTS_IS_COST,
                                  .name_bytes = 1,
                                  .name = "A"};
  cap_book.n_rates = 1;
  cap_book.rate[0].said =
      (money_costs_rate_set){.fact = 2,
                             .line = 1,
                             .since_day = 20700,
                             .amount_days = 127,
                             .state = MONEY_COSTS_RATE_IS_SET};
  cap_book.last_fact = 2;
  cap_book.n_entries = COSTS_ENTRIES_CAP - 1u;
  ask_money_module.handlers[0].handle(&view, &head,
                                      (const unsigned char *)&call, &out);
  memcpy(&answered, cap_buf, sizeof answered);
  CHECK_EQ_U64(test, answered.outcome, MONEY_OUTCOME_REFUSED);
  CHECK(test,
        strstr((const char *)cap_buf + sizeof answered, "is full") != NULL);
}

static bool link_series(const char *uuid, uint8_t tag) {
  calendar_put_event_series link = {0};
  link.series_id[0] = tag;
  return bench_identity(uuid, link.event_id) &&
         ask_money_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, &link,
                              sizeof link, true) == EVTEST_OK;
}

static bool fold_rate(uint32_t line, int32_t since, uint8_t amt_days,
                      uint8_t none_days, int64_t cents, uint16_t vat,
                      uint8_t paid, uint8_t series, uint8_t state) {
  money_costs_rate_set rate = {.fact = ask_money_bench_costs()->last_fact + 1u,
                               .line = line,
                               .since_day = since,
                               .amount_days = amt_days,
                               .none_days = none_days,
                               .vat = vat,
                               .paid = paid,
                               .state = state};
  if (series != 0u)
    rate.series[0] = series;
  for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) {
    if ((amt_days & (1u << day)) != 0u)
      rate.amounts[day] = cents;
  }
  return ask_money_bench_fold(MONEY_COSTS_RATE_SET, &rate, sizeof rate, true) ==
         EVTEST_OK;
}

static void t_two_rates_vat_or_paid_refuse(ctest_t *test) {
  static const char by_amount[] =
      "\"month\":\"2027-01\",\"rows\":[{\"line\":\"Cleaning\",\"date\":\"2027-"
      "01-15\",\"amount\":10}]";
  static const char by_number[] =
      "\"month\":\"2027-01\",\"rows\":[{\"line\":\"Cleaning\",\"date\":\"2027-"
      "01-15\",\"number\":1}]";
  int32_t early = ask_money_bench_night("2027-01-01");
  CHECK(test, setup_base() && link_series(early_uuid, 1) &&
                  link_series(late_uuid, 2));
  CHECK(test, fold_rate(1, early, 127, 0, 1000, 2000, MONEY_COSTS_PAID_CASH, 1,
                        MONEY_COSTS_RATE_IS_SET));
  CHECK(test, fold_rate(1, early, 127, 0, 1000, 0, MONEY_COSTS_PAID_CASH, 2,
                        MONEY_COSTS_RATE_IS_SET));
  CHECK(test, answers(FILL, by_amount, MONEY_OUTCOME_REFUSED, "different VAT"));
  CHECK(test, answers(FILL, by_number, MONEY_OUTCOME_REFUSED, "different VAT"));
  CHECK(test, setup_base() && link_series(early_uuid, 1) &&
                  link_series(late_uuid, 2));
  CHECK(test, fold_rate(1, early, 127, 0, 1000, 2000, MONEY_COSTS_PAID_CASH, 1,
                        MONEY_COSTS_RATE_IS_SET));
  CHECK(test, fold_rate(1, early, 127, 0, 1000, 2000, MONEY_COSTS_PAID_BANK, 2,
                        MONEY_COSTS_RATE_IS_SET));
  CHECK(test,
        answers(FILL, by_amount, MONEY_OUTCOME_REFUSED, "different payment"));
  CHECK(test,
        answers(FILL, by_number, MONEY_OUTCOME_REFUSED, "different payment"));
}

static void t_amount_ignores_rate_amount_diff_and_accepts_vat(ctest_t *test) {
  static const char by_amt[] =
      "\"month\":\"2027-01\",\"rows\":[{\"line\":\"Cleaning\",\"date\":\"2027-"
      "01-15\",\"amount\":30}]";
  static const char by_amt_vat9[] =
      "\"month\":\"2027-01\",\"vat\":9,\"rows\":[{\"line\":\"Cleaning\","
      "\"date\":\"2027-01-15\",\"amount\":30}]";
  static const char by_amt_vat20[] =
      "\"month\":\"2027-01\",\"vat\":20,\"rows\":[{\"line\":\"Cleaning\","
      "\"date\":\"2027-01-15\",\"amount\":30}]";
  static const char no_rate_vat9[] =
      "\"month\":\"2027-01\",\"vat\":9,\"rows\":[{\"line\":\"DJ\",\"date\":"
      "\"2027-01-08\",\"amount\":80}]";
  int32_t early = ask_money_bench_night("2027-01-01");
  CHECK(test, setup_base() && link_series(early_uuid, 1) &&
                  link_series(late_uuid, 2));
  CHECK(test, fold_rate(1, early, 127, 0, 1000, 2000, MONEY_COSTS_PAID_CASH, 1,
                        MONEY_COSTS_RATE_IS_SET));
  CHECK(test, fold_rate(1, early, 127, 0, 2500, 2000, MONEY_COSTS_PAID_CASH, 2,
                        MONEY_COSTS_RATE_IS_SET));
  CHECK(test, answers(FILL, by_amt_vat9, MONEY_OUTCOME_REFUSED,
                      "already known as 20.00 %"));
  CHECK(test, done_fill(by_amt));
  CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 2000);
  CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.paid,
               MONEY_COSTS_PAID_CASH);
  CHECK(test, setup_base() && link_series(early_uuid, 1) &&
                  link_series(late_uuid, 2));
  CHECK(test, fold_rate(1, early, 127, 0, 1000, 2000, MONEY_COSTS_PAID_CASH, 1,
                        MONEY_COSTS_RATE_IS_SET));
  CHECK(test, fold_rate(1, early, 127, 0, 1000, 0, MONEY_COSTS_PAID_CASH, 2,
                        MONEY_COSTS_RATE_IS_SET));
  CHECK(test, done_fill(by_amt_vat9));
  CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 900);
  CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.paid,
               MONEY_COSTS_PAID_CASH);
  CHECK(test, setup_base() && link_series(early_uuid, 1) &&
                  link_series(late_uuid, 2));
  CHECK(test, fold_rate(1, early, 127, 0, 1000, 2000, MONEY_COSTS_PAID_CASH, 1,
                        MONEY_COSTS_RATE_IS_SET));
  CHECK(test, fold_rate(1, early, 127, 0, 1000, 2000, MONEY_COSTS_PAID_BANK, 2,
                        MONEY_COSTS_RATE_IS_SET));
  CHECK(test, done_fill(by_amt_vat20));
  CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 2000);
  CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.paid,
               MONEY_COSTS_PAID_UNSAID);
  CHECK(test, done_fill(no_rate_vat9));
  CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.vat, 900);
}

static void t_block_series_weekday_same_day_and_future_end(ctest_t *test) {
  static const char fri_num[] = "\"month\":\"2027-01\",\"rows\":[{\"line\":"
                                "\"DJ\",\"date\":\"2027-01-08\",\"number\":1}]";
  int32_t fri1 = ask_money_bench_night("2027-01-01");
  int32_t tue5 = ask_money_bench_night("2027-01-05");
  int32_t tue12 = ask_money_bench_night("2027-01-12");
  CHECK(test, setup_base() && link_series(gala_uuid, 2));
  CHECK(test,
        fold_rate(2, fri1, 0x1F, 0, 10000, 0, 0, 0, MONEY_COSTS_RATE_IS_SET));
  CHECK(test, fold_rate(2, fri1, 0, 127, 0, 0, 0, 9, MONEY_COSTS_RATE_IS_SET));
  CHECK(test, fold_rate(2, tue5, 0, 0x01, 0, 0, 0, 0, MONEY_COSTS_RATE_IS_SET));
  CHECK(test,
        fold_rate(2, tue12, 0x02, 0, 50000, 0, 0, 0, MONEY_COSTS_RATE_IS_SET));
  CHECK(test, answers(FILL, fri_num, MONEY_OUTCOME_READ, "100.00 EUR each"));
  CHECK(test, setup_base());
  CHECK(test, fold_rate(2, fri1, 0, 127, 0, 0, 0, 0, MONEY_COSTS_RATE_IS_SET));
  CHECK(test, fold_rate(2, fri1, 1u << 4, 0, 10000, 0, 0, 0,
                        MONEY_COSTS_RATE_IS_SET));
  CHECK(test, answers(FILL, fri_num, MONEY_OUTCOME_READ, "100.00 EUR each"));
  CHECK(test, setup_base());
  CHECK(test, fold_rate(2, tue12, 1u << 4, 0, 7700, 0, 0, 0,
                        MONEY_COSTS_RATE_IS_SET));
  CHECK(test, fold_rate(2, tue12, 0, 0, 0, 0, 0, 0, MONEY_COSTS_RATE_IS_ENDED));
  CHECK(test, answers(FILL, fri_num, MONEY_OUTCOME_REFUSED, "has no rate"));
}

static void t_row_parse_refusals_name_row_and_line(ctest_t *test) {
  static const char missing_date[] =
      "\"month\":\"2027-01\",\"rows\":[{\"line\":\"Cleaning\",\"date\":\"2027-"
      "01-02\",\"amount\":10},"
      "{\"line\":\"Cleaning\",\"amount\":10}]";
  static const char bad_quarters[] =
      "\"month\":\"2027-01\",\"rows\":[{\"line\":\"Cleaning\",\"date\":\"2027-"
      "01-02\",\"amount\":10},"
      "{\"line\":\"Cleaning\",\"date\":\"2027-01-03\",\"number\":2.1}]";
  static const char unknown_key[] =
      "\"month\":\"2027-01\",\"rows\":[{\"line\":\"Cleaning\",\"date\":\"2027-"
      "01-02\",\"amount\":10},"
      "{\"line\":\"Cleaning\",\"date\":\"2027-01-03\",\"amount\":10,\"extra\":"
      "1}]";
  static const char no_line[] =
      "\"month\":\"2027-01\",\"rows\":[{\"line\":\"Cleaning\",\"date\":\"2027-"
      "01-02\",\"amount\":10},"
      "{\"line\":\"Nope\",\"date\":\"2027-01-03\",\"amount\":10}]";
  static const char not_object[] =
      "\"month\":\"2027-01\",\"rows\":[{\"line\":\"Cleaning\",\"date\":\"2027-"
      "01-02\",\"amount\":10},123]";
  CHECK(test, setup_base());
  CHECK(test, answers(FILL, missing_date, MONEY_OUTCOME_BAD_ARGUMENTS,
                      "row 2 (\"Cleaning\")"));
  CHECK(test, answers(FILL, bad_quarters, MONEY_OUTCOME_BAD_ARGUMENTS,
                      "row 2 (\"Cleaning\")"));
  CHECK(test, answers(FILL, unknown_key, MONEY_OUTCOME_BAD_ARGUMENTS,
                      "row 2 (\"Cleaning\")"));
  CHECK(test,
        answers(FILL, no_line, MONEY_OUTCOME_REFUSED, "row 2 (\"Nope\")"));
  CHECK(test, answers(FILL, not_object, MONEY_OUTCOME_BAD_ARGUMENTS, "row 2:"));
}

static void t_seen_digest_rejects_counter_collision(ctest_t *test) {
  static const char args[] =
      "\"month\":\"2027-01\",\"rows\":[{\"line\":\"Cleaning\",\"date\":\"2027-"
      "01-02\",\"amount\":10}]";
  static char req[ARGUMENTS_MAX];
  CHECK(test, setup_base());
  CHECK(test, answers(FILL, args, MONEY_OUTCOME_READ, "seen "));
  CHECK(test, strstr(said, "seen 5.") == NULL);
  (void)snprintf(req, sizeof req, "%s,\"confirm\":true,\"seen\":5", args);
  CHECK(test, answers(FILL, req, MONEY_OUTCOME_REFUSED, "New look:"));
}

CTEST_SUITE("ask_money_fill_costs",
            {"two_steps_nearest_rate_and_same_call_twice",
             t_two_steps_nearest_rate_and_same_call_twice},
            {"any_change_in_costs_refuses_old_seen",
             t_any_change_in_costs_refuses_old_seen},
            {"vat_and_paid_precedence_and_refusal",
             t_vat_and_paid_precedence_and_refusal},
            {"refused_middle_row_writes_nothing",
             t_refused_middle_row_writes_nothing},
            {"twenty_four_rows_fit_and_twenty_five_refused",
             t_twenty_four_rows_fit_and_twenty_five_refused},
            {"full_book_refuses_and_writes_nothing",
             t_full_book_refuses_and_writes_nothing},
            {"two_rates_vat_or_paid_refuse", t_two_rates_vat_or_paid_refuse},
            {"amount_ignores_rate_amount_diff_and_accepts_vat",
             t_amount_ignores_rate_amount_diff_and_accepts_vat},
            {"block_series_weekday_same_day_and_future_end",
             t_block_series_weekday_same_day_and_future_end},
            {"row_parse_refusals_name_row_and_line",
             t_row_parse_refusals_name_row_and_line},
            {"seen_digest_rejects_counter_collision",
             t_seen_digest_rejects_counter_collision})

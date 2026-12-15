#include "tools/parity/new/tests/icashfake.h"

#include <string.h>

#include "tools/parity/new/tests/newkit.h"

enum {
    STORY_BYTES = 32768,
    ROUNDS = 5,
    LONG_ROUNDS = 40,
    SENDS = 3,
    SHORT_S = 300,
    LONG_S = 2100,
    EARLY_S = 30,
    LISTINGS = 2,
    MILLIS = 1000,
    CHANGE_LINE = 9,
    BEHIND_SENDS = 3
};

typedef struct fake_kind {
    const char *operation;
    const char *listing;
    const char *call;
    const char *answer;
    const char *confirm;
    const char *confirmed;
    const char *shown;
} fake_kind;

static const fake_kind kinds[] = {
    [ICASHFAKE_ITEM_ADD] = {"add-sale-item", "get-sale-items",
                            "pos.add_product {\"name\":\"Mojito\",\"category\":\"Cocktails\",\"price_eur\":\"10.00\"}",
                            "{\"status\":1,\"data\":{\"SaleItemID\":2001}}", "update-sale-item",
                            "{\"status\":1,\"data\":{\"SaleItemID\":2001}}",
                            "2001 | Mojito | 10.00 EUR | Cocktails | on sale | on the POS"},
    [ICASHFAKE_ITEM_UPDATE] = {"update-sale-item", "get-sale-items",
                               "pos.update_product {\"product_id\":\"1001\",\"price_eur\":\"4.80\"}",
                               "{\"status\":1,\"data\":{\"SaleItemID\":1001}}", NULL, NULL,
                               "1001 | Lager | 4.80 EUR | Beer | on sale | on the POS"},
    [ICASHFAKE_GROUP_ADD] = {"add-sale-item-group", "get-sale-item-groups", "pos.add_category {\"name\":\"Shots\",\"order\":7}",
                             "{\"status\":1,\"data\":{\"mode\":\"created\",\"SaleItemGroupID\":31}}", "add-sale-item-group.update",
                             "{\"status\":1,\"data\":{\"mode\":\"updated\",\"SaleItemGroupID\":31}}",
                             "31 | Shots | 0 on sale, 0 retired | no defaults | order 7 | no stand | on the POS"},
    [ICASHFAKE_GROUP_UPDATE] = {"add-sale-item-group.update", "get-sale-item-groups",
                                "pos.update_category {\"category\":\"Beer\",\"name\":\"Draught beer\"}",
                                "{\"status\":1,\"data\":{\"mode\":\"updated\",\"SaleItemGroupID\":1}}", NULL, NULL,
                                "1 | Draught beer | 1 on sale, 0 retired | defaults: tax group 2, unit 1 | order 2 | no stand | on the POS"},
};

static const fake_kind behind_kinds[] = {
    [ICASHFAKE_ITEM_ADD] = {.call = "pos.add_product {\"name\":\"Spritz\",\"category\":\"Cocktails\",\"price_eur\":\"9.50\"}",
                            .answer = "{\"status\":1,\"data\":{\"SaleItemID\":2002}}",
                            .confirmed = "{\"status\":1,\"data\":{\"SaleItemID\":2002}}",
                            .shown = "2002 | Spritz | 9.50 EUR | Cocktails | on sale | on the POS"},
    [ICASHFAKE_GROUP_ADD] = {.call = "pos.add_category {\"name\":\"Wines\",\"order\":8}",
                             .answer = "{\"status\":1,\"data\":{\"mode\":\"created\",\"SaleItemGroupID\":32}}",
                             .confirmed = "{\"status\":1,\"data\":{\"mode\":\"updated\",\"SaleItemGroupID\":32}}",
                             .shown = "32 | Wines | 0 on sale, 0 retired | no defaults | order 8 | no stand | on the POS"},
};

static const char registers[] =
    "ICASH_DOOR_REGISTERS=1\nICASH_BAR_REGISTERS=2,3\n"
    "ICASH_CASH_PAY_TYPES=1\nICASH_CARD_PAY_TYPES=2\nICASH_TIP_ITEMS=TIP\n";

static icashfake_story told;
static bool change_answered;
static int64_t first_sent_ms;
static int64_t second_sent_ms;
static char story_room[STORY_BYTES];

static uint32_t sent_by_now(void);

static void put(core_buf_t *out, const char *text) {
    core_buf_put_str(out, core_str_from_cstr(text));
}

static uint32_t lost_sends(void) {
    if (told.first == ICASHFAKE_LOST_TWICE) return 2;
    return told.first == ICASHFAKE_LOST_UNANSWERED ? 1u : 0u;
}

static uint32_t unanswered_sends(void) {
    return told.first == ICASHFAKE_LANDED_UNANSWERED ? 1u : lost_sends();
}

static int64_t now_ms(void) {
    return hostsim_wall_ms(&newkit_runner()->sim);
}

static bool landed(icashfake_change change) {
    if (told.change != change || told.behind || sent_by_now() <= lost_sends()) return false;
    return told.listed_after_s == 0 || now_ms() - first_sent_ms >= (int64_t)told.listed_after_s * MILLIS;
}

static bool behind_landed(icashfake_change change) {
    return told.behind && told.change == change && sent_by_now() >= BEHIND_SENDS;
}

static const fake_kind *accepted_kind(void) {
    return told.behind ? &behind_kinds[told.change] : &kinds[told.change];
}

static void note_send(void) {
    if (first_sent_ms == 0) first_sent_ms = now_ms();
    else if (second_sent_ms == 0) second_sent_ms = now_ms();
}

static bool waits_long(void) {
    return told.change == ICASHFAKE_ITEM_ADD || told.change == ICASHFAKE_GROUP_ADD;
}

static void put_item(core_buf_t *out, const char *item, const char *number, const char *rest) {
    put(out, "{\"SaleItemID\":");
    put(out, item);
    put(out, ",\"SaleItemStatus\":\"Normal\",\"SaleItemForbidSales\":0,\"SaleItemTaxGroupID\":2,"
             "\"SaleItemPrimaryMeasureUnitID\":1,\"SaleItemInventoryID\":\"");
    put(out, number);
    put(out, "\",\"SaleItemSellPrice\":\"");
    put(out, rest);
}

static void put_items(core_buf_t *out) {
    bool added = landed(ICASHFAKE_ITEM_ADD);
    bool behind = behind_landed(ICASHFAKE_ITEM_ADD);
    put(out, added || behind ? "{\"status\":1,\"data\":{\"TotalRecords\":3,\"Data\":[" : "{\"status\":1,\"data\":{\"TotalRecords\":2,\"Data\":[");
    put_item(out, "1001", "INV-1001", landed(ICASHFAKE_ITEM_UPDATE) ? "4.80" : "4.50");
    put(out, "\",\"SaleItemGroupID\":\"1\",\"SaleItemGroupName\":\"Beer\",\"SaleItemName\":\"Lager\"}");
    put(out, ",");
    put_item(out, "1003", "INV-1003",
             "9.00\",\"SaleItemGroupID\":\"2\",\"SaleItemGroupName\":\"Cocktails\",\"SaleItemName\":\"Negroni\"}");
    if (added) {
        put(out, ",");
        put_item(out, "2001", "CLUB-3",
                 "10.00\",\"SaleItemGroupID\":\"2\",\"SaleItemGroupName\":\"Cocktails\",\"SaleItemName\":\"Mojito\"}");
    }
    if (behind) {
        put(out, ",");
        put_item(out, "2002", "CLUB-4",
                 "9.50\",\"SaleItemGroupID\":\"2\",\"SaleItemGroupName\":\"Cocktails\",\"SaleItemName\":\"Spritz\"}");
    }
    put(out, "]}}");
}

static void put_group(core_buf_t *out, const char *group, const char *name, const char *order) {
    put(out, "{\"SaleItemGroupID\":");
    put(out, group);
    put(out, ",\"SaleItemGroupName\":\"");
    put(out, name);
    put(out, "\",\"SaleItemGroupStandID\":null,\"StandName\":null,\"SaleItemGroupComment\":\"\",\"SaleItemGroupImage\":null,"
             "\"SaleItemGroupOrder\":");
    put(out, order);
    put(out, ",\"SaleItemGroupBulmarCreditSmetka\":\"\",\"SaleItemGroupBulmarCreditSubSmetka\":\"\","
             "\"SaleItemGroupBulmarDebitSmetka\":\"\",\"SaleItemGroupBulmarDebitSubSmetka\":\"\","
             "\"SaleItemGroupCreateUserID\":5,\"SaleItemGroupCreateDate\":\"2025-11-02 10:15:00\"}");
}

static void put_groups(core_buf_t *out) {
    bool added = landed(ICASHFAKE_GROUP_ADD);
    bool behind = behind_landed(ICASHFAKE_GROUP_ADD);
    put(out, added || behind ? "{\"status\":1,\"data\":{\"TotalRecords\":3,\"Data\":[" : "{\"status\":1,\"data\":{\"TotalRecords\":2,\"Data\":[");
    put_group(out, "1", landed(ICASHFAKE_GROUP_UPDATE) ? "Draught beer" : "Beer", "2");
    put(out, ",");
    put_group(out, "2", "Cocktails", "3");
    if (added) {
        put(out, ",");
        put_group(out, "31", "Shots", "7");
    }
    if (behind) {
        put(out, ",");
        put_group(out, "32", "Wines", "8");
    }
    put(out, "]}}");
}

static void put_sent(core_buf_t *out, const char *answer) {
    note_send();
    put(out, answer);
}

static bool read_icash(void *context, core_str_t path, core_buf_t *into) {
    (void)context;
    if (core_str_eq(path, core_str_from_cstr("items"))) put_items(into);
    else if (core_str_eq(path, core_str_from_cstr("groups"))) put_groups(into);
    else if (core_str_eq(path, core_str_from_cstr("done"))) put_sent(into, accepted_kind()->answer);
    else if (core_str_eq(path, core_str_from_cstr("confirmed"))) put(into, accepted_kind()->confirmed);
    else if (core_str_eq(path, core_str_from_cstr("login"))) put(into, "{\"status\":1,\"data\":{\"session_id\":\"InventedSession01\"}}");
    else if (core_str_eq(path, core_str_from_cstr("broken"))) put_sent(into, "{}");
    else if (core_str_eq(path, core_str_from_cstr("none"))) put(into, "{\"status\":1,\"data\":{\"TotalRecords\":0,\"Data\":[]}}");
    else return false;
    return true;
}

static void put_answer(core_buf_t *out, const char *operation, const char *answer) {
    put(out, "answer icash ");
    put(out, operation);
    put(out, answer);
}

static void put_round(core_buf_t *out) {
    put_answer(out, "login", " 200 login\n");
    put_answer(out, "get-sale-item-groups", " 200 groups\n");
    put_answer(out, "get-sale-items", " 200 items\n");
    put_answer(out, "operations-list.normal", " 200 none\n");
    put_answer(out, "operations-list.deleted", " 200 none\n");
    put_answer(out, "operations-list.pos_open", " 200 none\n");
}

static core_str_t line_from_end(uint32_t back) {
    core_str_t text = core_str_from_cstr(newkit_transcript());
    size_t end = text.len;
    for (uint32_t line = 0; end > 0; line++) {
        size_t start = end - 1u;
        while (start > 0 && text.ptr[start - 1u] != '\n') start--;
        if (line == back) return (core_str_t){text.ptr + start, end - 1u - start};
        end = start;
    }
    return (core_str_t){NULL, 0};
}

static bool answered(core_str_t line) {
    return line.len > 0 && core_str_find(line, core_str_from_cstr(" 1 http 0")) == CORE_NPOS;
}

static void put_icash(core_buf_t *out, const char *start) {
    const fake_kind *kind = &kinds[told.change];
    put(out, "case icash-change\nat ");
    put(out, start);
    put(out, "\n");
    for (uint32_t round = 0; round < (waits_long() ? (uint32_t)LONG_ROUNDS : (uint32_t)ROUNDS); round++) put_round(out);
    for (uint32_t send = sent_by_now(); send < unanswered_sends(); send++) put_answer(out, kind->operation, " 500 broken\n");
    for (uint32_t send = 0; send < SENDS; send++) put_answer(out, kind->operation, " 200 done\n");
    for (uint32_t send = 0; kind->confirm != NULL && send < SENDS; send++) put_answer(out, kind->confirm, " 200 confirmed\n");
    put(out, "crash\n");
}

static void put_seconds(core_buf_t *out, uint32_t seconds) {
    put(out, "ticks ");
    core_buf_put_u64(out, seconds);
    put(out, "\n");
}

static uint32_t waited_s(void) {
    return waits_long() ? LONG_S : SHORT_S;
}

static uint32_t change_line(void) {
    uint32_t line = told.behind ? CHANGE_LINE + 1u : (uint32_t)CHANGE_LINE;
    return told.sync_now ? line - 1u + 2u * ((waited_s() + EARLY_S - 1u) / EARLY_S) : line;
}

static void put_call(core_buf_t *out, const char *call) {
    put(out, "call token:caller01 ");
    put(out, call);
    put(out, "\n");
}

static void put_wait(core_buf_t *out) {
    uint32_t seconds = waited_s();
    for (uint32_t spent = 0; told.sync_now && spent < seconds; spent += EARLY_S) {
        put_seconds(out, EARLY_S);
        put(out, "call token:caller01 sync.run {}\n");
    }
    if (!told.sync_now) put_seconds(out, seconds);
}

static void put_reads(core_buf_t *out) {
    put_wait(out);
    put(out, "call token:caller01 notifications.list {}\ncall token:caller01 pos.check_changes {}\ncall token:caller01 pos.list_products {}\n"
             "call token:caller01 pos.list_categories {}\ncall token:caller01 sync.status {}\n");
}

static newkit_icash connected(core_buf_t *text) {
    return (newkit_icash){.text = core_buf_cstr(text), .venue = registers, .read = read_icash};
}

parity_new_rc icashfake_run(const icashfake_story *story, uint64_t crash_at) {
    core_buf_t text;
    newkit_icash play;
    parity_new_rc result;
    told = *story;
    first_sent_ms = 0;
    second_sent_ms = 0;
    if (!core_buf_init(&text, story_room, sizeof story_room)) return PARITY_NEW_E_ARG;
    newkit_forget_exchanges();
    put_icash(&text, "1796119200");
    put(&text, story->watched != NULL ? "ticks 120\n" : "ticks 5\n");
    put_call(&text, kinds[told.change].call);
    put_seconds(&text, EARLY_S);
    if (told.behind) put_call(&text, behind_kinds[told.change].call);
    put(&text, "call token:caller01 pos.check_changes {}\ncall token:caller01 pos.list_categories {}\n");
    put_reads(&text);
    if (core_buf_overflow(&text)) return PARITY_NEW_E_ARG;
    play = connected(&text);
    play.crash_operation = story->watched != NULL ? story->watched : kinds[told.change].operation;
    play.crash_at = crash_at;
    result = newkit_play_icash(&play);
    change_answered = answered(line_from_end(change_line()));
    return result;
}

parity_new_rc icashfake_start_again(void) {
    core_buf_t text;
    newkit_icash play;
    if (!core_buf_init(&text, story_room, sizeof story_room)) return PARITY_NEW_E_ARG;
    put_icash(&text, "1796122800");
    put_reads(&text);
    if (core_buf_overflow(&text)) return PARITY_NEW_E_ARG;
    play = connected(&text);
    return newkit_play_icash_again(&play);
}

static bool exchange_is(core_str_t line, const char *operation, const char *status) {
    core_str_t word[4];
    for (uint32_t index = 0; index < 4u; index++) {
        if (!core_str_split_once(line, core_str_from_cstr(" "), &word[index], &line)) return false;
    }
    return core_str_eq(word[2], core_str_from_cstr(operation)) &&
           (status == NULL || core_str_eq(word[3], core_str_from_cstr(status)));
}

static uint32_t sent_by_now(void) {
    core_str_t rest = newkit_exchanges();
    core_str_t line;
    uint32_t sent = 0;
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        if (exchange_is(line, kinds[told.change].operation, NULL)) sent++;
    }
    return sent;
}

uint32_t icashfake_sent(void) {
    return sent_by_now();
}

bool icashfake_listed_between_sends(void) {
    core_str_t rest = newkit_exchanges();
    core_str_t line;
    uint32_t listed = LISTINGS;
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        if (exchange_is(line, kinds[told.change].listing, "200")) listed++;
        if (!exchange_is(line, kinds[told.change].operation, NULL)) continue;
        if (listed < LISTINGS) return false;
        listed = 0;
    }
    return true;
}

int64_t icashfake_sends_apart_s(void) {
    return second_sent_ms == 0 ? 0 : (second_sent_ms - first_sent_ms) / MILLIS;
}

bool icashfake_said(const char *text) {
    return core_str_find(core_str_from_cstr(newkit_transcript()), core_str_from_cstr(text)) != CORE_NPOS;
}

bool icashfake_stopped(void) {
    core_str_t raised = line_from_end(4);
    core_str_t end = line_from_end(0);
    return core_str_find(raised, core_str_from_cstr("not confirmed by iCash")) != CORE_NPOS &&
           core_str_find(raised, core_str_from_cstr("1 open notification")) != CORE_NPOS &&
           core_str_find(end, core_str_from_cstr("waiting changes 0; failed changes 1; idle.")) != CORE_NPOS;
}

bool icashfake_shown_once(void) {
    bool category = told.change == ICASHFAKE_GROUP_ADD || told.change == ICASHFAKE_GROUP_UPDATE;
    core_str_t shown = core_str_from_cstr(kinds[told.change].shown);
    core_str_t line = line_from_end(category ? 1 : 2);
    size_t first = core_str_find(line, shown);
    if (first == CORE_NPOS) return false;
    line = (core_str_t){line.ptr + first + shown.len, line.len - first - shown.len};
    return core_str_find(line, shown) == CORE_NPOS;
}

bool icashfake_behind_shown(void) {
    core_str_t line = line_from_end(told.change == ICASHFAKE_GROUP_ADD ? 1 : 2);
    return core_str_find(line, core_str_from_cstr(behind_kinds[told.change].shown)) != CORE_NPOS;
}

bool icashfake_nothing_waits(void) {
    return core_str_find(line_from_end(4), core_str_from_cstr("not confirmed by iCash")) == CORE_NPOS &&
           core_str_find(line_from_end(3), core_str_from_cstr("nothing is waiting for the POS.")) != CORE_NPOS &&
           core_str_find(line_from_end(0), core_str_from_cstr("waiting changes 0; failed changes 0; idle.\\naccess")) !=
               CORE_NPOS;
}

bool icashfake_change_answered(void) {
    return change_answered;
}

bool icashfake_reads_answered(void) {
    return answered(line_from_end(0)) && answered(line_from_end(1)) && answered(line_from_end(2)) && answered(line_from_end(3));
}

#include "apps/club/clubd/tests/page_frames_same_kit.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/tests/month_kit.h"
#include "apps/club/clubd/tests/posts_kit.h"
#include "apps/club/clubd/tests/till_kit.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum { SAME_NIGHTS = 7, SAME_GROUPS = 3, SAME_PRODUCTS = 5, SAME_RECEIPTS = 2, SAME_POSTS = 5 };
enum { SAME_ANSWER_BYTES = 16384, SAME_LINES_BYTES = 2048, SAME_CALL_BYTES = 1024, SAME_WANTED_BYTES = 64 };
enum { SAME_READ_MS = 300000, SAME_SENT_MS = 720000, SAME_SOON_S = 120, SAME_HOUR_S = 3600 };

typedef struct same_night {
    const char *day;
    const char *title;
    const char *status;
    const char *acts;
} same_night;

typedef struct same_thing {
    const char *number;
    const char *name;
    const char *price;
    uint32_t group;
    uint32_t reserved;
} same_thing;

typedef struct same_receipt {
    uint32_t number;
    uint32_t place;
    const char *moment;
    const char *sum;
    const char *lines;
} same_receipt;

typedef struct same_post {
    const char *text;
    uint32_t starts_after_h;
    uint32_t leaves_after_h;
} same_post;

typedef struct same_set {
    int64_t wall;
    const char *events;
    const char *begins;
    const char *ends;
    const char *about;
    const char *sold_out;
    const char *refusal;
    const char *dress;
    const char *channel;
    same_night nights[SAME_NIGHTS];
    same_thing groups[SAME_GROUPS];
    same_thing products[SAME_PRODUCTS];
    same_receipt receipts[SAME_RECEIPTS];
    same_post posts[SAME_POSTS];
} same_set;

typedef struct same_call {
    const char *tool;
    const char *arguments[SAME_KIT_SETS];
} same_call;

static const same_set same_sets[SAME_KIT_SETS] = {
    {.wall = 1800000000,
     .events = "e1000000-0000-0000-0000-00000000000",
     .begins = "T19:30:00",
     .ends = "T23:30:00",
     .about = "A long evening of masks.",
     .dress = "Black and white",
     .channel = "evenings",
     .sold_out = "0",
     .refusal = "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: no topic 3\"}",
     .nights = {{"2027-01-12", "Masks and Mirrors", "published", "Anna, Boris"}, {"2027-01-15", "Velvet Saturday", "published", "Clara, Dimo"},
                {"2027-01-16", "Paper Lanterns", "published", "Elena, Filip"}, {"2027-01-17", "The Quiet Room", "published", "Gala, Hristo"},
                {"2027-01-23", "Winter Garden", "published", "Ina, Jordan"}, {"2027-01-30", "Red Thread", "published", "Kalina, Lazar"},
                {"2027-02-05", "Slow Music", "published", "Maria, Nikola"}},
     .groups = {{"10", "Long drinks", "", 0, 0}, {"20", "Beer", "", 0, 0}, {"60", "Stock: Spirits", "", 0, 0}},
     .products = {{"101", "Paper Moon", "6.50", 0, 0}, {"104", "Amber Ale", "4.50", 1, 0}, {"501", "House gin", "0.00", 2, 0}},
     .receipts = {{310, 1, "2027-01-12 21:10:00", "75.00", "104:5:15.00"}, {311, 2, "2027-01-12 22:40:00", "13.00", "101:2:6.50"}},
     .posts = {{"Quiz night: bring two friends.", 72, 0}, {"Vinyl evening: the needle drops at nine.", 96, 48},
               {"Open stage: ten chairs, one microphone.", 120, 0}, {"Film night: the curtain opens at ten.", 144, 0}}},
    {.wall = 1805195400,
     .events = "e2000000-0000-0000-0000-00000000000",
     .begins = "T20:15:00",
     .ends = "T22:45:00",
     .about = "Six short plays and soup",
     .dress = "Warm socks",
     .channel = "harbour",
     .sold_out = "1",
     .refusal = "{\"ok\":false,\"error_code\":400,\"description\":\"Forbidden: the bot was blocked 8 times\"}",
     .nights = {{"2027-03-13", "Brass in the Yard", "completed", "Olga, Petar"}, {"2027-03-16", "Salt and Pepper", "published", "Rada, Stefan"},
                {"2027-03-18", "Night Train", "published", "Tanya, Ulric"}, {"2027-03-16", "Orange Hour", "published", "Vera, Xenia"},
                {"2027-03-27", "Old Maps", "cancelled", "Yana, Zahari"}, {"2027-03-31", "Glass Bells", "published", "Bilyana, Goran"},
                {"2027-04-09", "First Swim", "published", "Desislava, Emil"}},
     .groups = {{"37", "Hot cups", "", 0, 0}, {"48", "Wines", "", 0, 0}, {"72", "Stock: Roots", "", 0, 0}},
     .products = {{"208", "Cherry Tea", "3.20", 0, 0}, {"209", "Field White", "7.80", 1, 0}, {"612", "Ginger syrup", "0.00", 2, 0},
                  {"210", "Plum Tea", "2.90", 0, 0}, {"211", "Mint Tea", "2.10", 0, 0}},
     .receipts = {{847, 1, "2027-03-13 20:05:00", "96.00", "209:8:12.00"}, {848, 2, "2027-03-13 23:15:00", "9.60", "208:3:3.20"}},
     .posts = {{"Chess under the lamps, free tea.", 51, 0}, {"Seven drummers and a whistle.", 77, 29},
               {"Poems read by candlelight.", 101, 0}, {"The attic sale: coats and hats.", 123, 0}, {"Lost umbrellas are behind the piano.", 160, 0}}}};

static const same_call same_calls[] = {
    {"shifts", {NULL, "\"action\":\"set_position\",\"name\":\"Ladder\""}},
    {"people", {"\"action\":\"update\",\"person\":1,\"name\":\"Ada Rowan\"", "\"action\":\"update\",\"person\":1,\"name\":\"Milo Quist\""}},
    {"people", {"\"action\":\"update\",\"person\":2,\"name\":\"Ben Sorrel\"", "\"action\":\"update\",\"person\":2,\"name\":\"Nora Tamsin\""}},
    {"people", {"\"action\":\"add\",\"name\":\"Cleo Umber\",\"email\":\"caller03@example.org\"",
                "\"action\":\"add\",\"name\":\"Otto Vale\",\"email\":\"caller03@example.org\""}},
    {"shifts", {"\"action\":\"set_position\",\"name\":\"Counter\"", "\"action\":\"set_position\",\"name\":\"Lamps\""}},
    {"shifts", {"\"action\":\"set_position\",\"name\":\"Gate\"", "\"action\":\"set_position\",\"name\":\"Stairs\""}},
    {"shifts", {"\"action\":\"add\",\"event_id\":\"e1000000-0000-0000-0000-000000000002\",\"position\":\"Counter\",\"person\":2,\"note\":\"bring keys\"",
                "\"action\":\"add\",\"event_id\":\"e2000000-0000-0000-0000-000000000002\",\"position\":\"Lamps\",\"person\":2,\"note\":\"wear boots\""}},
    {"shifts", {"\"action\":\"add\",\"event_id\":\"e1000000-0000-0000-0000-000000000003\",\"position\":\"Gate\",\"person\":1,\"start_time\":\"20:30\"",
                "\"action\":\"add\",\"event_id\":\"e2000000-0000-0000-0000-000000000003\",\"position\":\"Stairs\",\"person\":1,\"start_time\":\"21:45\""}},
    {"shifts", {"\"action\":\"add\",\"event_id\":\"e1000000-0000-0000-0000-000000000004\",\"position\":\"Gate\",\"person\":3",
                "\"action\":\"add\",\"event_id\":\"e2000000-0000-0000-0000-000000000004\",\"position\":\"Stairs\",\"person\":3"}},
    {"money", {"\"action\":\"set_income\",\"date\":\"2027-01-09\",\"bar\":47,\"door\":8,\"visitors\":6",
               "\"action\":\"set_income\",\"date\":\"2027-03-11\",\"bar\":93,\"door\":5,\"visitors\":31"}},
    {"money", {"\"action\":\"set_income\",\"date\":\"2026-12-18\",\"bar\":6612.34,\"door\":71",
               "\"action\":\"set_income\",\"date\":\"2027-02-21\",\"bar\":58.09,\"door\":2480"}},
    {"money", {"\"action\":\"add_cost_line\",\"name\":\"Cloakroom\",\"how\":\"per_month\",\"result\":\"cost\"",
               "\"action\":\"add_cost_line\",\"name\":\"Piano tuning\",\"how\":\"per_month\",\"result\":\"cost\""}},
    {"money", {"\"action\":\"set_cost_rate\",\"line\":\"Cloakroom\",\"from\":\"2026-01-01\",\"amount\":77,\"vat\":0",
               "\"action\":\"set_cost_rate\",\"line\":\"Piano tuning\",\"from\":\"2026-02-01\",\"amount\":9,\"vat\":0"}},
    {"recipes", {"\"action\":\"set_size\",\"stock\":\"501\",\"size\":700,\"unit\":\"ml\"",
                 "\"action\":\"set_size\",\"stock\":\"612\",\"size\":24,\"unit\":\"piece\""}},
    {"recipes", {"\"action\":\"set\",\"product\":\"101\",\"components\":[{\"stock\":\"501\",\"amount\":50}]",
                 "\"action\":\"set\",\"product\":\"208\",\"components\":[{\"stock\":\"612\",\"amount\":4}]"}},
    {"money", {NULL, "\"action\":\"set_income\",\"date\":\"2027-03-05\",\"bar\":12,\"door\":3"}},
    {"knowhow", {"\"action\":\"create\",\"title\":\"Closing the bar\",\"body\":\"Wipe the counter. Ask Cleo Umber\",\"tags\":[\"evening\"]",
                 "\"action\":\"create\",\"title\":\"Opening the yard\",\"body\":\"Unlock both gates, then call Otto.\",\"tags\":[\"noon\"]"}},
    {"knowhow", {"\"action\":\"create\",\"title\":\"The safe\",\"body\":\"Behind the mirror.\",\"access\":\"owners\"",
                 "\"action\":\"create\",\"title\":\"The stove\",\"body\":\"Two knocks at 17 degrees.\",\"access\":\"owners\""}},
    {"knowhow", {NULL, "\"action\":\"create\",\"title\":\"The ladder\",\"body\":\"Never alone.\""}}};

static const same_call same_last_calls[] = {
    {"pos", {"\"action\":\"update_product\",\"product_id\":\"104\",\"price_cents\":1234",
             "\"action\":\"update_product\",\"product_id\":\"209\",\"price_cents\":89"}},
    {"pos", {NULL, "\"action\":\"update_product\",\"product_id\":\"210\",\"price_cents\":305"}}};

enum { SAME_CALLS = sizeof same_calls / sizeof same_calls[0], SAME_LAST_CALLS = sizeof same_last_calls / sizeof same_last_calls[0] };

uint32_t page_frames_same_articles[SAME_KIT_ARTICLES];
static const char same_lines[] = "PAGE_BLOCKS=on\nPAGE_OFF=system-on\nICASH_DOOR_REGISTERS=1\nICASH_BAR_REGISTERS=2\nICASH_CASH_PAY_TYPES=1\n"
                                 "ICASH_CARD_PAY_TYPES=2\nICASH_TIP_ITEMS=TIP\n";
static const same_set *same_now;
static char same_answer[SAME_ANSWER_BYTES];

static void same_put(core_buf_t *out, const char *text) {
    core_buf_put_str(out, core_str_from_cstr(text));
}

static void same_put_member(core_buf_t *out, const char *before, const char *text) {
    same_put(out, before);
    same_put(out, text);
}

static bool same_has(core_str_t text, const char *part) {
    return core_str_find(text, core_str_from_cstr(part)) != CORE_NPOS;
}

static void same_put_event_id(core_buf_t *out, uint32_t index) {
    same_put_member(out, index == 0 ? "{\"id\":\"" : ",{\"id\":\"", same_now->events);
    core_buf_put_u64(out, index + 1u);
}

static void same_event(core_buf_t *out, uint32_t index) {
    const same_night *night = &same_now->nights[index];
    same_put_event_id(out, index);
    same_put_member(out, "\",\"starts\":\"", night->day);
    same_put_member(out, same_now->begins, "+00:00\",\"ends\":\"");
    same_put_member(out, night->day, same_now->ends);
    same_put_member(out, "+00:00\",\"brand\":\"5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5\",\"status\":\"", night->status);
    same_put_member(out, "\",\"name\":\"", night->title);
    same_put_member(out, "\",\"series\":null,\"extra\":null,\"sold_out\":", same_now->sold_out);
    same_put(out, ",\"kind\":\"party\"}");
}

static void same_content(core_buf_t *out, uint32_t index) {
    same_put_event_id(out, index);
    same_put_member(out, "\",\"djs\":\"", same_now->nights[index].acts);
    same_put_member(out, "\",\"description_en\":\"", same_now->about);
    same_put_member(out, "\",\"description_bg\":null,\"short_description_en\":\"", same_now->about);
    same_put_member(out, "\",\"short_description_bg\":null,\"dress_code\":\"", same_now->dress);
    same_put(out, "\",\"dress_code_bg\":null,\"tickets\":null,\"images\":null}");
}

static bool same_site_told(char *into, bool is_content) {
    core_buf_t out;
    if (!core_buf_init(&out, into, SAME_ANSWER_BYTES)) return false;
    same_put(&out, "{\"result\":[{\"results\":[");
    for (uint32_t index = 0; index < SAME_NIGHTS; index++) {
        if (is_content) same_content(&out, index);
        else same_event(&out, index);
    }
    same_put(&out, "],\"success\":true,\"meta\":{\"changes\":0}}],\"errors\":[],\"messages\":[],\"success\":true}");
    return !core_buf_overflow(&out) && core_buf_cstr(&out) != NULL;
}

static bool same_site_ready(void) {
    static char events[SAME_ANSWER_BYTES];
    static char contents[SAME_ANSWER_BYTES];
    keys_kit_sent.site_events = events;
    keys_kit_sent.site_contents = contents;
    return same_site_told(events, false) && same_site_told(contents, true);
}

static void same_groups(core_buf_t *out) {
    same_put(out, "{\"status\":1,\"data\":{\"TotalRecords\":3,\"Data\":[");
    for (uint32_t index = 0; index < SAME_GROUPS; index++) {
        same_put_member(out, index == 0 ? "{\"SaleItemGroupID\":" : ",{\"SaleItemGroupID\":", same_now->groups[index].number);
        same_put_member(out, ",\"SaleItemGroupName\":\"", same_now->groups[index].name);
        same_put(out, "\",\"SaleItemGroupStandID\":null,\"StandName\":null,\"SaleItemGroupComment\":\"\",\"SaleItemGroupImage\":null,"
                      "\"SaleItemGroupOrder\":1}");
    }
    same_put(out, "]}}");
}

static void same_products(core_buf_t *out) {
    uint32_t count = 0;
    while (count < SAME_PRODUCTS && same_now->products[count].number != NULL) count++;
    same_put(out, "{\"status\":1,\"data\":{\"Data\":[");
    for (uint32_t index = 0; index < count; index++) {
        const same_thing *product = &same_now->products[index];
        same_put_member(out, index == 0 ? "{\"SaleItemID\":" : ",{\"SaleItemID\":", product->number);
        same_put_member(out, ",\"SaleItemStatus\":\"Normal\",\"SaleItemForbidSales\":", product->group == 2 ? "1" : "0");
        same_put_member(out, ",\"SaleItemSellPrice\":\"", product->price);
        same_put_member(out, "\",\"SaleItemTaxGroupID\":2,\"SaleItemPrimaryMeasureUnitID\":1,\"SaleItemInventoryID\":\"", product->number);
        same_put_member(out, "\",\"SaleItemGroupID\":\"", same_now->groups[product->group].number);
        same_put_member(out, "\",\"SaleItemGroupName\":\"", same_now->groups[product->group].name);
        same_put_member(out, "\",\"SaleItemName\":\"", product->name);
        same_put(out, "\"}");
    }
    same_put(out, "],\"TotalRecords\":");
    core_buf_put_u64(out, count);
    same_put(out, "}}");
}

static void same_receipt_head(core_buf_t *out, const same_receipt *receipt) {
    same_put(out, "{\"OperationID\":");
    core_buf_put_u64(out, receipt->number);
    same_put_member(out, ",\"OperationStatus\":\"NORMAL\",\"OperationType\":\"Sell\",\"OperationCompleteDate\":\"", receipt->moment);
    same_put_member(out, "\",\"OperationCreateDate\":\"", receipt->moment);
    same_put(out, "\",\"OperationCashRegisterID\":");
    core_buf_put_u64(out, receipt->place);
    same_put_member(out, ",\"OperationPayedSum\":\"", receipt->sum);
    same_put(out, "\"");
}

static void same_receipts(core_buf_t *out) {
    same_put(out, "{\"status\":1,\"data\":{\"Data\":[");
    same_receipt_head(out, &same_now->receipts[0]);
    same_put(out, "},");
    same_receipt_head(out, &same_now->receipts[1]);
    same_put(out, "}],\"TotalRecords\":2}}");
}

static void same_receipt_all(core_buf_t *out, const same_receipt *receipt) {
    core_str_t product = {0};
    core_str_t count = {0};
    core_str_t price = {0};
    core_str_t rest = {0};
    const core_str_t sign = core_str_from_cstr(":");
    if (!core_str_split_once(core_str_from_cstr(receipt->lines), sign, &product, &rest) || !core_str_split_once(rest, sign, &count, &price)) return;
    same_put(out, "{\"status\":1,\"data\":");
    same_receipt_head(out, receipt);
    same_put_member(out, ",\"OperationPosCompleteDate\":\"", receipt->moment);
    same_put_member(out, "\",\"OperationPrice\":\"", receipt->sum);
    same_put_member(out, "\",\"OperationPayments\":[{\"PaymentPayTypeID\":1,\"PaymentSum\":\"", receipt->sum);
    same_put(out, "\"}],\"OperationSaleItems\":[{\"OperationSaleItemStatus\":\"NORMAL\",\"SaleItemInventoryID\":\"");
    core_buf_put_str(out, product);
    same_put(out, "\",\"OperationSaleItemPMUQuantity\":\"");
    core_buf_put_str(out, count);
    same_put(out, "\",\"OperationSaleItemPrice\":\"");
    core_buf_put_str(out, price);
    same_put(out, "\"}]}}");
}

static const same_receipt *same_receipt_of(core_str_t form) {
    static char wanted[SAME_WANTED_BYTES];
    for (uint32_t index = 0; index < SAME_RECEIPTS; index++) {
        (void)snprintf(wanted, sizeof wanted, "OperationID=%u", same_now->receipts[index].number);
        if (same_has(form, wanted)) return &same_now->receipts[index];
    }
    return NULL;
}

static void same_till_sold(core_buf_t *out, core_str_t path, core_str_t form) {
    const same_receipt *receipt = same_receipt_of(form);
    if (same_has(path, "/operations-list") && same_has(form, "OperationStatus=NORMAL")) same_receipts(out);
    else if (same_has(path, "/get-operation") && receipt != NULL) same_receipt_all(out, receipt);
    else same_put(out, "{\"status\":1,\"data\":{\"TotalRecords\":0,\"Data\":[]}}");
}

static core_str_t same_till(core_str_t path, core_str_t form) {
    core_buf_t out;
    if (!core_buf_init(&out, same_answer, sizeof same_answer)) return (core_str_t){NULL, 0};
    if (same_has(path, "/login")) same_put(&out, "{\"status\":1,\"data\":{\"session_id\":\"zz-invented-session\"}}");
    else if (same_has(path, "/get-sale-item-groups")) same_groups(&out);
    else if (same_has(path, "/get-sale-items")) same_products(&out);
    else if (same_has(path, "/update-")) return (core_str_t){NULL, 0};
    else same_till_sold(&out, path, form);
    return core_buf_overflow(&out) ? (core_str_t){NULL, 0} : core_buf_str(&out);
}

static long long same_wall(void) {
    return (long long)(hostsim_wall_ms(&clubd_kit_sim) / 1000);
}

static bool same_post_made(uint32_t which) {
    static char arguments[SAME_CALL_BYTES];
    static const char mark[] = "post: ";
    const same_post *post = &same_now->posts[which];
    (void)snprintf(arguments, sizeof arguments,
                   "\"action\":\"compose\",\"key\":\"%s-%u\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,\"text\":\"%s\"",
                   same_now->channel, which, same_wall() + (long long)post->starts_after_h * SAME_HOUR_S, post->text);
    if (!posts_kit_call(arguments)) return false;
    const char *number = strstr(keys_kit_reply, mark);
    if (number == NULL) return false;
    (void)snprintf(posts_kit_numbers[which], POSTS_KIT_DIGITS + 1, "%s", number + strlen(mark));
    return post->leaves_after_h == 0 || posts_kit_plan(POSTS_KIT_PLANNED, post->leaves_after_h * SAME_HOUR_S);
}

static bool same_post_leaves(posts_kit_which which, bool is_lost) {
    keys_kit_sent.lost = is_lost;
    keys_kit_sent.wrong = is_lost ? NULL : same_now->refusal;
    bool ran = posts_kit_plan(which, SAME_SOON_S) && hostsim_run_for(&clubd_kit_sim, SAME_SENT_MS) == HOSTSIM_RUNNING;
    keys_kit_sent.lost = false;
    keys_kit_sent.wrong = NULL;
    return ran;
}

static bool same_channel_named(void) {
    static char arguments[SAME_CALL_BYTES];
    (void)snprintf(arguments, sizeof arguments,
                   "\"action\":\"channel_desc_set\",\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,"
                   "\"text_max_chars\":2200,\"image_rule\":1,\"langs\":[\"en\"],\"name\":\"%s\"", same_now->channel);
    if (!posts_kit_call(arguments)) return false;
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"channel_set\",\"channel\":1,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"%s\"",
                   same_now->channel);
    return posts_kit_call(arguments);
}

static bool same_posts_made(void) {
    static const char zone[] = "\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,\"dst_start_month\":3,"
                               "\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1";
    if (!keys_kit_channel_ready() || !same_channel_named() || !posts_kit_call(zone) || keys_kit_change("PUT", "", keys_kit_first) != 200) return false;
    for (uint32_t which = 0; which < SAME_POSTS && same_now->posts[which].text != NULL; which++) {
        if (!same_post_made(which)) return false;
    }
    return same_post_leaves(POSTS_KIT_NOT_SENT, true) && same_post_leaves(POSTS_KIT_REFUSED, false);
}

static bool same_called(const same_call *calls, uint32_t count, uint32_t set) {
    for (uint32_t index = 0; index < count; index++) {
        const char *arguments = calls[index].arguments[set];
        if (arguments != NULL && !month_kit_call(calls[index].tool, arguments)) return false;
    }
    return true;
}

static bool same_articles_found(void) {
    const knowhow_book *book = clubd_page_state(&clubd_kit_sim.memory.pages.ports, "knowhow.book", sizeof(knowhow_book));
    if (book == NULL || book->count < SAME_KIT_ARTICLES) return false;
    for (uint32_t index = 0; index < SAME_KIT_ARTICLES; index++) page_frames_same_articles[index] = book->articles[index].article;
    return true;
}

static bool same_reworded(uint32_t set) {
    static char arguments[SAME_CALL_BYTES];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"update\",\"article\":%u,\"body\":\"Unlock three gates, then call Nora.\"",
                   page_frames_same_articles[0]);
    return set == 0 || month_kit_call("knowhow", arguments);
}

static bool same_started(uint32_t set) {
    static char lines[SAME_LINES_BYTES];
    int written = snprintf(lines, sizeof lines, "%s%s%s", same_lines, keys_kit_lines, till_kit_lines);
    same_now = &same_sets[set];
    if (written <= 0 || (size_t)written >= sizeof lines || !page_kit_start(lines)) return false;
    hostsim_wall_set(&clubd_kit_sim, same_now->wall);
    return true;
}

bool page_frames_same_club(uint32_t set) {
    if (!same_started(set) || !same_site_ready()) return false;
    keys_kit_sent.till_form = same_till;
    if (!keys_kit_call("caller01", "sync", "\"action\":\"run\"") || hostsim_run_for(&clubd_kit_sim, SAME_READ_MS) != HOSTSIM_RUNNING) return false;
    if (!same_called(same_calls, SAME_CALLS, set)) return false;
    return same_articles_found() && same_reworded(set) && same_posts_made() && same_called(same_last_calls, SAME_LAST_CALLS, set);
}

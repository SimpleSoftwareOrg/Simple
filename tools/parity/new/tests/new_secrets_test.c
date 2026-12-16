#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/new/tests/newkit.h"
#include "tools/parity/new/tests/secretscan.h"

enum { ROWS = 100, FIRST_ITEM = 1001, FILLER = 700, STORY_BYTES = 1024, FILE_MODE = 384, SECRET_LEAST = 12, LEAK_TESTS = 3 };

static const char held[] = "HeldPhrase05";

static const char d1_answer[] =
    "{\"result\":[{\"results\":[],\"success\":true,\"meta\":{\"changes\":0}}],\"errors\":[],\"messages\":[],\"success\":true}";

static uint32_t tokens_given;

static const char quiet_story[] =
    "case secrets\n"
    "at 1796119200\n"
    "ticks 900\n"
    "call token:caller01 sync.run {}\n"
    "ticks 900\n"
    "call token:caller01 pos.list_products {}\n"
    "call token:caller01 cash.add {\"direction\":\"in\",\"amount\":500,\"date\":\"2026-11-20\",\"kind\":\"opening\","
    "\"counterparty\":\"Float\",\"note\":\"HeldPhrase05\"}\n"
    "call token:service_reader sync.status {}\n"
    "call token:expired sync.status {}\n"
    "crash\n"
    "ticks 900\n"
    "call token:caller01 sync.status {}\n";

static const char registers[] =
    "ICASH_DOOR_REGISTERS=1\nICASH_BAR_REGISTERS=2,3\n"
    "ICASH_CASH_PAY_TYPES=1\nICASH_CARD_PAY_TYPES=2\nICASH_TIP_ITEMS=TIP\n";

static void put(core_buf_t *out, const char *text) {
    core_buf_put_str(out, core_str_from_cstr(text));
}

static void put_items(core_buf_t *out) {
    put(out, "{\"status\":1,\"data\":{\"TotalRecords\":100,\"Data\":[");
    for (uint32_t row = 0; row < ROWS; row++) {
        put(out, row == 0 ? "{\"SaleItemID\":" : ",{\"SaleItemID\":");
        core_buf_put_u64(out, FIRST_ITEM + row);
        put(out, ",\"SaleItemStatus\":\"Normal\",\"SaleItemForbidSales\":0,\"SaleItemSellPrice\":\"4.50\",\"SaleItemTaxGroupID\":2,"
                 "\"SaleItemPrimaryMeasureUnitID\":1,\"SaleItemInventoryID\":\"INV-");
        core_buf_put_u64(out, FIRST_ITEM + row);
        put(out, "\",\"SaleItemGroupID\":\"1\",\"SaleItemGroupName\":\"Beer\",\"SaleItemName\":\"HeldPhrase05 ");
        core_buf_put_u64(out, row);
        put(out, "\",\"SaleItemNote\":\"");
        for (uint32_t index = 0; index < FILLER; index++) core_buf_put_char(out, 'x');
        put(out, "\"}");
    }
    put(out, "]}}");
}

static bool named(core_str_t text, const char *wanted) {
    return core_str_eq(text, core_str_from_cstr(wanted));
}

static void answer_icash(core_str_t operation, core_buf_t *into) {
    if (named(operation, "login")) put(into, "{\"status\":1,\"data\":{\"session_id\":\"InventedSession03\"}}");
    else if (named(operation, "get-sale-items")) put_items(into);
    else put(into, "{\"status\":1,\"data\":{\"TotalRecords\":0,\"Data\":[]}}");
}

static void answer_viva(core_str_t operation, core_buf_t *into) {
    if (named(operation, "api.wallets")) {
        put(into, "[{\"WalletId\":402100000001,\"IsPrimary\":true,\"FriendlyName\":\"Primary\",\"CurrencyCode\":\"978\"}]");
    } else if (named(operation, "api.bankaccounts")) {
        put(into, "[]");
    } else if (named(operation, "connect.token")) {
        tokens_given++;
        put(into, "{\"access_token\":\"InventedVivaToken04\",\"expires_in\":3600,\"token_type\":\"Bearer\"}");
    } else {
        put(into, "{\"Success\":true,\"ErrorCode\":0,\"Transactions\":[]}");
    }
}

static bool serve(const parity_new_asked *asked, core_buf_t *into) {
    if (named(asked->service, "icash")) answer_icash(asked->operation, into);
    else if (named(asked->service, "viva")) answer_viva(asked->operation, into);
    else put(into, d1_answer);
    return true;
}

static bool read_nothing(void *context, core_str_t path, core_buf_t *into) {
    (void)context;
    (void)path;
    (void)into;
    return false;
}

static parity_new_rc run(const char *story) {
    newkit_icash play = {.text = story, .venue = registers, .read = read_nothing, .serve = serve, .services = PARITY_OUTSIDE_ALL};
    tokens_given = 0;
    return newkit_play_icash(&play);
}

static void check_hidden(ctest_t *test, secretscan_place place) {
    for (uint32_t index = 0; index < secretscan_secrets(); index++) {
        bool held_there = secretscan_holds(place, secretscan_secret(index));
        if (held_there) fprintf(stderr, "%s found in the %s\n", secretscan_secret_name(index), secretscan_place_name(place));
        CHECK(test, !held_there);
    }
}

static void t_no_secret_is_kept_anywhere(ctest_t *test) {
    CHECK_EQ_I64(test, run(quiet_story), PARITY_NEW_OK);
    CHECK(test, tokens_given > 0);
    CHECK(test, secretscan_holds(SECRETSCAN_LOGS, core_str_from_cstr("access enforce verdict=expired")));
    for (uint32_t index = 0; index < SECRETSCAN_PLACES; index++) {
        secretscan_place place = (secretscan_place)index;
        CHECK(test, secretscan_readable(place));
        if (place != SECRETSCAN_LOGS) CHECK(test, secretscan_holds(place, core_str_from_cstr(held)));
        check_hidden(test, place);
    }
}

static bool asked_to_keep(core_str_t secret) {
    static char story[STORY_BYTES];
    core_buf_t text;
    if (!core_buf_init(&text, story, sizeof story)) return false;
    put(&text, "case leak\nat 1796119200\ncall token:caller01 cash.add {\"direction\":\"in\",\"amount\":500,"
               "\"date\":\"2026-11-20\",\"kind\":\"opening\",\"counterparty\":\"Float\",\"note\":\"");
    core_buf_put_str(&text, secret);
    put(&text, "\"}\n");
    return !core_buf_overflow(&text) && run(core_buf_cstr(&text)) == PARITY_NEW_OK;
}

static bool plant_blob(core_str_t secret) {
    ports_kfs_t files = hostsim_files(&newkit_runner()->sim, HOSTSIM_PLACE_BLOBS);
    return files.ops->replace(files.ctx, core_str_from_cstr("leak"), secret.ptr, secret.len, FILE_MODE) == PORTS_KFS_OK;
}

static bool plant_line(core_str_t secret) {
    hostsim *sim = &newkit_runner()->sim;
    if (sim->line_count == 0 || secret.len >= HOSTSIM_LINE_BYTES) return false;
    memset(sim->lines[0].text, 0, HOSTSIM_LINE_BYTES);
    memcpy(sim->lines[0].text, secret.ptr, secret.len);
    return true;
}

static void leaked(ctest_t *test, uint32_t first) {
    for (uint32_t index = first; index < secretscan_secrets(); index += LEAK_TESTS) {
        core_str_t secret = secretscan_secret(index);
        CHECK(test, secret.len > SECRET_LEAST);
        CHECK(test, asked_to_keep(secret) && plant_blob(secret) && plant_line(secret));
        for (uint32_t place = 0; place < SECRETSCAN_PLACES; place++) {
            CHECK(test, secretscan_holds((secretscan_place)place, secret));
        }
    }
}

static void t_a_leaked_secret_is_found_first(ctest_t *test) { leaked(test, 0); }
static void t_a_leaked_secret_is_found_second(ctest_t *test) { leaked(test, 1); }
static void t_a_leaked_secret_is_found_third(ctest_t *test) { leaked(test, 2); }

CTEST_SUITE("new_secrets",
            {"no_secret_is_kept_anywhere", t_no_secret_is_kept_anywhere},
            {"a_leaked_secret_is_found_first", t_a_leaked_secret_is_found_first},
            {"a_leaked_secret_is_found_second", t_a_leaked_secret_is_found_second},
            {"a_leaked_secret_is_found_third", t_a_leaked_secret_is_found_third})

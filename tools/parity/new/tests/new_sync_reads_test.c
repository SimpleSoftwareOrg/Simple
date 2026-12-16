#include "ctest/ctest.h"
#include "tools/parity/new/tests/newkit.h"

static const char story[] =
    "case sync-reads\n"
    "at 1796119200\n"
    "answer icash login 200 login\n"
    "answer icash get-sale-item-groups 200 groups\n"
    "answer icash get-sale-items 200 items\n"
    "answer icash operations-list.normal 200 empty\n"
    "answer icash operations-list.deleted 200 empty\n"
    "answer icash operations-list.pos_open 200 empty\n"
    "crash\n"
    "ticks 60\n"
    "call token:caller01 sync.status {}\n"
    "call token:caller01 sync.run {}\n"
    "call token:caller01 pos.list_products {}\n";

static const char registers[] =
    "ICASH_DOOR_REGISTERS=1\nICASH_BAR_REGISTERS=2,3\n"
    "ICASH_CASH_PAY_TYPES=1\nICASH_CARD_PAY_TYPES=2\nICASH_TIP_ITEMS=TIP\n";

static const char status_reply[] =
    "9 0 4 outside systems.\\n"
    "pos: last successful pull 2026-12-01 12:00; last failure none; waiting changes 0; failed changes 0; idle.\\n"
    "access: last successful pull 2026-12-01 12:00; last failure none; waiting changes 0; failed changes 0; idle.\\n"
    "website: last successful pull never; last failure 2026-12-01 12:00: not configured; waiting changes 0; failed changes 0; idle.\\n"
    "viva: last successful pull never; last failure 2026-12-01 12:00: not configured; waiting changes 0; failed changes 0; idle.\\n";

static const char run_reply[] =
    "10 0 Requested a sync of pos, access, website, viva; it runs in the background.\\n"
    "pos: last successful pull 2026-12-01 12:00; last failure none; waiting changes 0; failed changes 0; idle.\\n"
    "access: last successful pull 2026-12-01 12:00; last failure none; waiting changes 0; failed changes 0; idle.\\n"
    "website: last successful pull never; last failure 2026-12-01 12:00: not configured; waiting changes 0; failed changes 0; idle.\\n"
    "viva: last successful pull never; last failure 2026-12-01 12:00: not configured; waiting changes 0; failed changes 0; idle.\\n";

static const char products_reply[] = "11 0 1 product.\\n1001 | Lager | 4.50 EUR | Beer | on sale | on the POS";

typedef struct pos_body {
    const char *name;
    const char *text;
} pos_body;

static const pos_body pos_bodies[] = {
    {"login", "{\"status\":1,\"data\":{\"session_id\":\"InventedSession05\"}}"},
    {"empty", "{\"status\":1,\"data\":{\"TotalRecords\":0,\"Data\":[]}}"},
    {"groups", "{\"status\":1,\"data\":{\"TotalRecords\":1,\"Data\":["
               "{\"SaleItemGroupID\":1,\"SaleItemGroupName\":\"Beer\",\"SaleItemGroupStandID\":null,\"StandName\":null,\"SaleItemGroupOrder\":2}]}}"},
    {"items", "{\"status\":1,\"data\":{\"TotalRecords\":1,\"Data\":[{\"SaleItemID\":1001,\"SaleItemStatus\":\"Normal\",\"SaleItemForbidSales\":0,"
              "\"SaleItemSellPrice\":\"4.50\",\"SaleItemTaxGroupID\":2,\"SaleItemPrimaryMeasureUnitID\":1,\"SaleItemInventoryID\":\"INV-1001\","
              "\"SaleItemGroupID\":\"1\",\"SaleItemGroupName\":\"Beer\",\"SaleItemName\":\"Lager\"}]}}"},
};

static bool read_pos(void *context, core_str_t path, core_buf_t *into) {
    (void)context;
    for (size_t index = 0; index < sizeof pos_bodies / sizeof pos_bodies[0]; index++) {
        if (!core_str_eq(path, core_str_from_cstr(pos_bodies[index].name))) continue;
        core_buf_put_str(into, core_str_from_cstr(pos_bodies[index].text));
        return true;
    }
    return false;
}

static void t_the_sync_tools_answer_whole(ctest_t *test) {
    CHECK_EQ_I64(test, newkit_run_icash(story, registers, read_pos), PARITY_NEW_OK);
    CHECK_EQ_STR(test, newkit_line(9), status_reply);
    CHECK_EQ_STR(test, newkit_line(10), run_reply);
    CHECK_EQ_STR(test, newkit_line(11), products_reply);
}

CTEST_SUITE("new_sync_reads", {"the_sync_tools_answer_whole", t_the_sync_tools_answer_whole})

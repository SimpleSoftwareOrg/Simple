#include "apps/club/clubd/tests/till_kit.h"

#include <string.h>

enum { TILL_LINES_BYTES = 2048, TILL_READ_MS = 60000 };

const char till_kit_lines[] = "ICASH_KEY=zz-invented-key\nICASH_KEY_HOSTS=v5.icash.bg\nICASH_SECRET=zz-invented-secret\nICASH_SECRET_HOSTS=v5.icash.bg\n"
                              "ICASH_WAREHOUSE=1\nICASH_WAREHOUSE_HOSTS=v5.icash.bg\nICASH_USER=1\nICASH_USER_HOSTS=v5.icash.bg\n";

static const char till_login[] = "{\"status\":1,\"data\":{\"session_id\":\"zz-invented-session\"}}";
static const char till_nothing[] = "{\"status\":1,\"data\":{\"TotalRecords\":0,\"Data\":[]}}";
static const char till_groups[] =
    "{\"status\":1,\"data\":{\"TotalRecords\":3,\"Data\":["
    "{\"SaleItemGroupID\":10,\"SaleItemGroupName\":\"Long drinks\",\"SaleItemGroupStandID\":null,\"StandName\":null,\"SaleItemGroupComment\":\"\","
    "\"SaleItemGroupImage\":null,\"SaleItemGroupOrder\":1},"
    "{\"SaleItemGroupID\":20,\"SaleItemGroupName\":\"Beer\",\"SaleItemGroupStandID\":null,\"StandName\":null,\"SaleItemGroupComment\":\"\","
    "\"SaleItemGroupImage\":null,\"SaleItemGroupOrder\":2},"
    "{\"SaleItemGroupID\":60,\"SaleItemGroupName\":\"Stock: Spirits\",\"SaleItemGroupStandID\":null,\"StandName\":null,\"SaleItemGroupComment\":\"\","
    "\"SaleItemGroupImage\":null,\"SaleItemGroupOrder\":9}]}}";
static const char till_items[] =
    "{\"status\":1,\"data\":{\"TotalRecords\":3,\"Data\":["
    "{\"SaleItemID\":101,\"SaleItemStatus\":\"Normal\",\"SaleItemForbidSales\":0,\"SaleItemSellPrice\":\"6.500000\",\"SaleItemTaxGroupID\":2,"
    "\"SaleItemPrimaryMeasureUnitID\":1,\"SaleItemInventoryID\":\"1041\",\"SaleItemGroupID\":\"10\",\"SaleItemGroupName\":\"Long drinks\","
    "\"SaleItemName\":\"Paper Moon\"},"
    "{\"SaleItemID\":104,\"SaleItemStatus\":\"Normal\",\"SaleItemForbidSales\":0,\"SaleItemSellPrice\":\"4.500000\",\"SaleItemTaxGroupID\":2,"
    "\"SaleItemPrimaryMeasureUnitID\":1,\"SaleItemInventoryID\":\"1044\",\"SaleItemGroupID\":\"20\",\"SaleItemGroupName\":\"Beer\","
    "\"SaleItemName\":\"Amber Ale\"},"
    "{\"SaleItemID\":501,\"SaleItemStatus\":\"Normal\",\"SaleItemForbidSales\":1,\"SaleItemSellPrice\":\"0.000000\",\"SaleItemTaxGroupID\":2,"
    "\"SaleItemPrimaryMeasureUnitID\":1,\"SaleItemInventoryID\":\"5001\",\"SaleItemGroupID\":\"60\",\"SaleItemGroupName\":\"Stock: Spirits\","
    "\"SaleItemName\":\"House gin\"}]}}";

static const char till_refusal[] = "{\"status\":0,\"error_message\":\"No room for it\"}";

const char *till_kit_refuses;
static char till_setting[TILL_LINES_BYTES];

static bool till_asked(core_str_t path, const char *method) {
    return core_str_find(path, core_str_from_cstr(method)) != CORE_NPOS;
}

static core_str_t till_answer(core_str_t path) {
    if (till_asked(path, "/login")) return core_str_from_cstr(till_login);
    if (till_asked(path, "/get-sale-item-groups")) return core_str_from_cstr(till_groups);
    if (till_asked(path, "/get-sale-items")) return core_str_from_cstr(till_items);
    if (till_kit_refuses != NULL && till_asked(path, till_kit_refuses)) return core_str_from_cstr(till_refusal);
    if (till_asked(path, "/add-") || till_asked(path, "/update-")) return (core_str_t){NULL, 0};
    return core_str_from_cstr(till_nothing);
}

bool till_kit_club(const char *more) {
    core_buf_t text;
    memset(till_setting, 0, sizeof till_setting);
    if (!core_buf_init(&text, till_setting, sizeof till_setting - 1u)) return false;
    core_buf_put_str(&text, core_str_from_cstr(more));
    core_buf_put_str(&text, core_str_from_cstr(till_kit_lines));
    if (core_buf_overflow(&text) || !page_kit_start(till_setting)) return false;
    keys_kit_sent.till = till_answer;
    till_kit_refuses = NULL;
    if (!page_kit_club() || hostsim_run_for(&clubd_kit_sim, TILL_READ_MS) != HOSTSIM_RUNNING) return false;
    return keys_kit_call("caller01", "recipes", "\"action\":\"set_size\",\"stock\":\"501\",\"size\":700,\"unit\":\"ml\"") &&
           keys_kit_call("caller01", "recipes", "\"action\":\"set\",\"product\":\"101\",\"components\":[{\"stock\":\"501\",\"amount\":50}]");
}

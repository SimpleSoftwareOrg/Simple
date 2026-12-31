#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "tools/e2e/app/same_case.h"
#include "tools/e2e/app/tests/newkit.h"
#include "tools/e2e/app/tests/samebytes.h"

enum {
    ROWS = 100,
    FIRST_ITEM = 1001,
    FILLER = 700,
    MAX_FILES = 128,
    DIRENTS = 16,
    PATH_BYTES = 256,
    HEX_BYTES = SHA256_BYTES * 2,
    FILE_BUF_BYTES = 16777216,
    NIBBLE = 4,
    LOW_NIBBLE = 15,
    CHUNK_BYTES = 65536,
    STEP_SYNC_ONE = 2,
    STEP_CASH_ADD = 5,
    STEP_SYNC_TWO = 11
};

typedef struct digest_entry {
    char path[PATH_BYTES];
    char hex[HEX_BYTES + 1];
} digest_entry;

static const char d1_answer[] =
    "{\"result\":[{\"results\":[],\"success\":true,\"meta\":{\"changes\":0}}],\"errors\":[],\"messages\":[],\"success\":true}";

static const char registers[] =
    "ICASH_DOOR_REGISTERS=1\nICASH_BAR_REGISTERS=2,3\n"
    "ICASH_CASH_PAY_TYPES=1\nICASH_CARD_PAY_TYPES=2\nICASH_TIP_ITEMS=TIP\n";

static unsigned char file_buf[FILE_BUF_BYTES];
static digest_entry entries[MAX_FILES];
static uint32_t entry_count;
static char events_path[PATH_BYTES];
static digest_entry sort_key;
static samebytes_stats run_stats;

static void put(core_buf_t *out, const char *text) {
    core_buf_put_str(out, core_str_from_cstr(text));
}

static bool named(core_str_t text, const char *wanted) {
    return core_str_eq(text, core_str_from_cstr(wanted));
}

static void put_items(core_buf_t *out) {
    put(out, "{\"status\":1,\"data\":{\"TotalRecords\":100,\"Data\":[");
    for (uint32_t row = 0; row < ROWS; row++) {
        put(out, row == 0 ? "{\"SaleItemID\":" : ",{\"SaleItemID\":");
        core_buf_put_u64(out, FIRST_ITEM + row);
        put(out, ",\"SaleItemStatus\":\"Normal\",\"SaleItemForbidSales\":0,\"SaleItemSellPrice\":\"4.50\",\"SaleItemTaxGroupID\":2,"
                 "\"SaleItemPrimaryMeasureUnitID\":1,\"SaleItemInventoryID\":\"INV-");
        core_buf_put_u64(out, FIRST_ITEM + row);
        put(out, "\",\"SaleItemGroupID\":\"1\",\"SaleItemGroupName\":\"Beer\",\"SaleItemName\":\"SameBytes01 ");
        core_buf_put_u64(out, row);
        put(out, "\",\"SaleItemNote\":\"");
        for (uint32_t index = 0; index < FILLER; index++) core_buf_put_char(out, 'x');
        put(out, "\"}");
    }
    put(out, "]}}");
}

static void answer_icash(core_str_t operation, core_buf_t *into) {
    run_stats.icash_calls++;
    if (named(operation, "login")) put(into, "{\"status\":1,\"data\":{\"session_id\":\"SameBytesSession01\"}}");
    else if (named(operation, "get-sale-items")) {
        run_stats.blob_calls++;
        put_items(into);
    } else put(into, "{\"status\":1,\"data\":{\"TotalRecords\":0,\"Data\":[]}}");
}

static void answer_viva(core_str_t operation, core_buf_t *into) {
    run_stats.viva_calls++;
    if (named(operation, "api.wallets")) {
        put(into, "[{\"WalletId\":402100000001,\"IsPrimary\":true,\"FriendlyName\":\"Primary\",\"CurrencyCode\":\"978\"}]");
    } else if (named(operation, "api.bankaccounts")) {
        put(into, "[]");
    } else if (named(operation, "connect.token")) {
        put(into, "{\"access_token\":\"SameBytesVivaToken01\",\"expires_in\":3600,\"token_type\":\"Bearer\"}");
    } else {
        put(into, "{\"Success\":true,\"ErrorCode\":0,\"Transactions\":[]}");
    }
}

static bool serve(const e2e_asked *asked, core_buf_t *into) {
    hostsim *sim = &newkit_runner()->sim;
    hostsim_advance(sim, E2E_SECOND_MS);
    if (named(asked->service, "icash")) answer_icash(asked->operation, into);
    else if (named(asked->service, "viva")) answer_viva(asked->operation, into);
    else {
        run_stats.d1_calls++;
        put(into, d1_answer);
    }
    return true;
}

static bool read_nothing(void *context, core_str_t path, core_buf_t *into) {
    (void)context;
    (void)path;
    (void)into;
    return false;
}

static void to_hex(const uint8_t digest[SHA256_BYTES], char out[HEX_BYTES + 1]) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t index = 0; index < SHA256_BYTES; index++) {
        out[index * 2u] = digits[digest[index] >> NIBBLE];
        out[index * 2u + 1u] = digits[digest[index] & LOW_NIBBLE];
    }
    out[HEX_BYTES] = '\0';
}

static bool hash_file(ports_kfs_t files, core_str_t name, char hex[HEX_BYTES + 1]) {
    uint64_t offset = 0;
    size_t got = 1;
    uint8_t digest[SHA256_BYTES];
    while (got > 0) {
        size_t room = sizeof file_buf - (size_t)offset;
        size_t want = room < CHUNK_BYTES ? room : CHUNK_BYTES;
        if (want == 0) return false;
        if (files.ops->read_at(files.ctx, name, (ports_kfs_window_t){offset, file_buf + offset, want}, &got) != PORTS_KFS_OK) return false;
        offset += got;
    }
    if (!sha256_of(file_buf, (size_t)offset, digest)) return false;
    to_hex(digest, hex);
    return true;
}

static bool add_entry(ports_kfs_t files, const char *place, const char *name) {
    core_buf_t path;
    if (entry_count >= MAX_FILES) return false;
    if (!core_buf_init(&path, entries[entry_count].path, sizeof entries[entry_count].path)) return false;
    put(&path, place);
    core_buf_put_char(&path, '/');
    put(&path, name);
    if (core_buf_overflow(&path)) return false;
    if (!hash_file(files, core_str_from_cstr(name), entries[entry_count].hex)) return false;
    entry_count++;
    return true;
}

static bool collect_place(uint8_t place_id, const char *place, uint32_t *added) {
    static ports_kfs_dirent_t dirents[DIRENTS];
    ports_kfs_t files = hostsim_files(&newkit_runner()->sim, place_id);
    core_str_t after = {NULL, 0};
    uint32_t count = 0;
    bool more = true;
    *added = 0;
    while (more) {
        if (files.ops->list(files.ctx, after, (ports_kfs_page_t){dirents, DIRENTS, &count, &more}) != PORTS_KFS_OK) return false;
        if (count == 0) return true;
        for (uint32_t index = 0; index < count; index++) {
            if (!add_entry(files, place, dirents[index].name)) return false;
            (*added)++;
        }
        after = core_str_from_cstr(dirents[count - 1u].name);
    }
    return true;
}

static void sort_entries(void) {
    for (uint32_t index = 1; index < entry_count; index++) {
        uint32_t pos = index;
        sort_key = entries[index];
        while (pos > 0 && strcmp(entries[pos - 1u].path, sort_key.path) > 0) {
            entries[pos] = entries[pos - 1u];
            pos--;
        }
        entries[pos] = sort_key;
    }
}

static bool format_entries(core_buf_t *out) {
    for (uint32_t index = 0; index < entry_count; index++) {
        put(out, entries[index].hex);
        put(out, "  ");
        put(out, entries[index].path);
        core_buf_put_char(out, '\n');
    }
    return !core_buf_overflow(out);
}

static bool has_entry(const char *path) {
    for (uint32_t index = 0; index < entry_count; index++) {
        if (strcmp(entries[index].path, path) == 0) return true;
    }
    return false;
}

static bool has_events_entry(void) {
    core_buf_t events_buf;
    if (!core_buf_init(&events_buf, events_path, sizeof events_path)) return false;
    put(&events_buf, "data/");
    core_buf_put_str(&events_buf, e2e_file_name());
    return !core_buf_overflow(&events_buf) && has_entry(core_buf_cstr(&events_buf));
}

static void count_transcript(void) {
    if (newkit_line_starts(STEP_SYNC_ONE, "2 0 Requested a sync of ")) run_stats.sync1_ok++;
    if (newkit_line_starts(STEP_CASH_ADD, "5 0 Added entry 1.")) run_stats.cash_add_ok++;
    if (newkit_line_starts(STEP_SYNC_TWO, "11 0 Requested a sync of ")) run_stats.sync2_ok++;
}

bool samebytes_run_stats(core_buf_t *out, samebytes_stats *stats) {
    newkit_icash play = {.text = (const char *)e2e_same_case,
                         .venue = registers,
                         .read = read_nothing,
                         .serve = serve,
                         .services = E2E_OUTSIDE_ALL};
    uint32_t data_count = 0;
    uint32_t blob_count = 0;

    entry_count = 0;
    memset(&run_stats, 0, sizeof run_stats);
    if (out == NULL || newkit_play_icash(&play) != E2E_OK) return false;
    run_stats.starts = newkit_runner()->counts.starts;
    run_stats.outside_calls = newkit_runner()->counts.outside;
    count_transcript();
    if (!collect_place(HOSTSIM_PLACE_DATA, "data", &data_count)) return false;
    if (!collect_place(HOSTSIM_PLACE_BLOBS, "blobs", &blob_count)) return false;
    if (data_count == 0 || blob_count == 0 || !has_events_entry()) return false;
    sort_entries();
    if (stats != NULL) *stats = run_stats;
    return format_entries(out);
}

bool samebytes_run(core_buf_t *out) {
    return samebytes_run_stats(out, NULL);
}

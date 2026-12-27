#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"
#include "lib/rt/evlink/tests/saved_kit.h"

enum { NEXT_CAP = 16, FIXED_OFFSET = 560, FIXED_XOR = 0x08 };

static kit_host g_host;
static evlink g_links;
static unsigned char g_valid[EVLINK_SAVED_MOST];
static unsigned char g_fresh[EVLINK_SAVED_MOST];
static unsigned char g_input[EVLINK_SAVED_MOST];
static unsigned char g_written[EVLINK_SAVED_MOST];
static evlink_saved_next g_next[NEXT_CAP];
static uint32_t g_valid_bytes;
static uint32_t g_fresh_bytes;
static const evplan *g_plan;
static bool g_ready;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void check_input(const unsigned char *bytes, uint32_t count) {
    evlink_rc result;
    uint32_t saved;
    require(evlink_saved_fresh(&g_links, g_plan, &g_host.file));
    result = evlink_load(&g_links, bytes, count);
    if (result == EVLINK_OK) {
        evlink_rc began;
        saved = evlink_save(&g_links, g_written, sizeof g_written);
        require(saved == count && memcmp(g_written, bytes, count) == 0);
        began = evlink_begin(&g_links);
        require(began <= EVLINK_ROUTES_FULL);
        if (began == EVLINK_OK) {
            require(evlink_body(&g_links, g_written, RAWFILE_MAX_BODY_BYTES) > 0);
            (void)evlink_saved_pending(&g_links, g_next, NEXT_CAP);
        }
        return;
    }
    require(result == EVLINK_CORRUPT || result == EVLINK_CATALOG || result == EVLINK_SYSTEMS);
    saved = evlink_save(&g_links, g_written, sizeof g_written);
    require(saved == g_fresh_bytes && memcmp(g_written, g_fresh, g_fresh_bytes) == 0);
}

static void prepare(void) {
    if (g_ready) return;
    require(link_kit_start());
    g_plan = kit_plan(1, &evlink_pair_application);
    require(g_plan != NULL);
    require(evlink_kit_open(&g_host, kit_plan(0, &evlink_after_application)) == EVLINK_OK);
    require(kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2) == RAWFILE_OK);
    require(kit_emit(&g_host, GAMMA, GAMMA_NOTE, 1) == RAWFILE_OK);
    require(kit_deliver(&g_host, GAMMA, 1) == RAWFILE_OK);
    require(kit_deliver(&g_host, BETA, 8) == RAWFILE_OK);
    require(evlink_saved_fresh(&g_links, g_plan, &g_host.file));
    g_fresh_bytes = evlink_save(&g_links, g_fresh, sizeof g_fresh);
    require(g_fresh_bytes == 424);
    require(evlink_saved_apply(&g_links, 64, UINT64_MAX));
    g_valid_bytes = evlink_save(&g_links, g_valid, sizeof g_valid);
    require(g_valid_bytes == 784);
    memcpy(g_input, g_valid, g_valid_bytes);
    g_input[FIXED_OFFSET] ^= FIXED_XOR;
    check_input(g_input, g_valid_bytes);
    g_ready = true;
}

static uint32_t build_input(const uint8_t *data, size_t size) {
    size_t index;
    uint32_t bytes;
    if ((data[0] & 1u) == 0) {
        bytes = (uint32_t)(size - 1u < EVLINK_SAVED_MOST ? size - 1u : EVLINK_SAVED_MOST);
        if (bytes > 0) memcpy(g_input, data + 1, bytes);
        return bytes;
    }
    memcpy(g_input, g_valid, g_valid_bytes);
    for (index = 1; index + 3 <= size; index += 3) {
        uint32_t place = (uint32_t)data[index] | ((uint32_t)data[index + 1] << 8);
        g_input[place % g_valid_bytes] ^= data[index + 2];
    }
    return g_valid_bytes;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 1) return 0;
    prepare();
    check_input(g_input, build_input(data, size));
    return 0;
}

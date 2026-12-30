#include "systems/outside/icash/icash_parse_lines/src/icash_parse_lines_part.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

static bool held(const uint32_t *ids, uint8_t count, uint32_t value) {
    for (uint32_t index = 0; index < count && index < ICASH_PARSE_RECEIPTS_MAP_IDS; index++) {
        if (ids[index] == value) return true;
    }
    return false;
}

uint8_t icash_parse_lines_register(const icash_parse_receipts_tills *tills, uint32_t cash_register) {
    if (tills == NULL || cash_register == 0) return MIX_REG_OTHER;
    if (held(tills->door, tills->door_count, cash_register)) return MIX_REG_DOOR;
    if (held(tills->bar, tills->bar_count, cash_register)) return MIX_REG_BAR;
    return MIX_REG_OTHER;
}

bool icash_parse_lines_tip(const icash_parse_receipts_tills *tills, const char *inventory) {
    size_t length = 0;
    if (tills == NULL) return false;
    while (length < ICASH_LINES_INVENTORY_BYTES && inventory[length] != 0) length++;
    for (uint32_t index = 0; index < tills->tip_count && index < ICASH_PARSE_RECEIPTS_TIP_ITEMS; index++) {
        size_t bytes = tills->tip_bytes[index];
        if (bytes == length && bytes <= ICASH_PARSE_RECEIPTS_TIP_BYTES && memcmp(tills->tip[index], inventory, bytes) == 0) {
            return true;
        }
    }
    return false;
}

static uint8_t flags_of(const icash_lines_receipt *receipt) {
    uint8_t flags = 0;
    if (receipt->total_known) flags |= MIX_FLAG_TOTAL_KNOWN;
    if (receipt->more) flags |= MIX_FLAG_MORE;
    return flags;
}

static uint8_t parts_of(uint8_t lines) {
    uint8_t parts = 1;
    while (lines > parts * MIX_LINES_MAX) parts++;
    return parts;
}

bool icash_parse_lines_head(const icash_lines_receipt *receipt, const icash_parse_receipts_tills *tills,
                            mix_put_receipt_lines *head) {
    int32_t night = eutime_night(receipt->complete_utc, ICASH_PARSE_LINES_UTC_OFFSET_S);
    memset(head, 0, sizeof *head);
    if (receipt->complete_utc <= 0 || night < MIX_NIGHT_MIN || night > MIX_NIGHT_MAX) return false;
    head->receipt = receipt->operation;
    head->night = night;
    head->complete_utc = receipt->complete_utc;
    head->total_cents = receipt->total_known ? receipt->total_cents : 0;
    head->cash_register = icash_parse_lines_register(tills, receipt->cash_register);
    head->status = receipt->status;
    head->kind = receipt->kind;
    head->flags = flags_of(receipt);
    head->parts = parts_of(icash_lines_count(receipt));
    return true;
}

void icash_parse_lines_line(const icash_lines_line *line, const icash_parse_receipts_tills *tills, mix_receipt_line *into) {
    memset(into, 0, sizeof *into);
    memcpy(into->inventory, line->inventory, sizeof into->inventory);
    into->quantity_milli = line->quantity_milli;
    into->unit_cents = line->unit_cents;
    into->line_cents = line->line_cents;
    into->line_status = line->status;
    into->line_flags = icash_parse_lines_tip(tills, line->inventory) ? MIX_LINE_TIP : 0u;
}

#include "lib/fmt/personseal/personseal.h"
#include "lib/fmt/personseal/src/personseal_parts.h"
#include "mbedtls/platform_util.h"

enum { SEALED_PIECE_BYTES = PERSONSEAL_PIECE_BYTES + PERSONSEAL_ADDED_BYTES };

static size_t pieces_of(size_t length, size_t most) { return length / most + (length % most > 0u ? 1u : 0u); }

size_t personseal_sealed_bytes(size_t text_bytes) {
    size_t added = pieces_of(text_bytes, PERSONSEAL_PIECE_BYTES) * PERSONSEAL_ADDED_BYTES;
    return text_bytes > SIZE_MAX - added ? 0u : text_bytes + added;
}

size_t personseal_opened_bytes(size_t sealed_bytes) {
    size_t last = sealed_bytes % SEALED_PIECE_BYTES;
    if (last > 0u && last <= PERSONSEAL_ADDED_BYTES) return 0;
    return sealed_bytes - pieces_of(sealed_bytes, SEALED_PIECE_BYTES) * PERSONSEAL_ADDED_BYTES;
}

static personseal_rc begin(personseal_pieces *pieces, core_str_t from, personseal_room *whole) {
    if (whole != NULL) whole->length = 0;
    if (pieces == NULL) return PERSONSEAL_E_ARG;
    *pieces = (personseal_pieces){.whole = NULL};
    if (whole == NULL || whole->bytes == NULL || from.ptr == NULL || !personseal_apart(from, whole)) return PERSONSEAL_E_ARG;
    return PERSONSEAL_OK;
}

personseal_rc personseal_pieces_seal(personseal_pieces *pieces, core_str_t text, personseal_room *sealed) {
    personseal_rc result = begin(pieces, text, sealed);
    if (result != PERSONSEAL_OK) return result;
    size_t length = personseal_sealed_bytes(text.len);
    if (length == 0u) return PERSONSEAL_E_LENGTH;
    if (sealed->capacity < length) return PERSONSEAL_E_ROOM;
    *pieces = (personseal_pieces){.rest = text, .whole = sealed, .sealing = true};
    return PERSONSEAL_OK;
}

personseal_rc personseal_pieces_open(personseal_pieces *pieces, core_str_t sealed, personseal_room *text) {
    personseal_rc result = begin(pieces, sealed, text);
    if (result != PERSONSEAL_OK) return result;
    size_t length = personseal_opened_bytes(sealed.len);
    if (length == 0u) return PERSONSEAL_DAMAGED;
    if (text->capacity < length) return PERSONSEAL_E_ROOM;
    *pieces = (personseal_pieces){.rest = sealed, .whole = text, .sealing = false};
    return PERSONSEAL_OK;
}

static void cut(personseal_pieces *pieces) {
    size_t most = pieces->sealing ? PERSONSEAL_PIECE_BYTES : SEALED_PIECE_BYTES;
    size_t length = pieces->rest.len < most ? pieces->rest.len : most;
    pieces->piece = (core_str_t){pieces->rest.ptr, length};
    pieces->rest = (core_str_t){pieces->rest.ptr + length, pieces->rest.len - length};
}

static void give_up(personseal_pieces *pieces) {
    mbedtls_platform_zeroize(pieces->whole->bytes, pieces->joined + pieces->part.capacity);
    *pieces = (personseal_pieces){.whole = NULL};
}

bool personseal_pieces_next(personseal_pieces *pieces) {
    if (pieces == NULL || pieces->whole == NULL) return false;
    if (pieces->part.length != pieces->part.capacity) {
        give_up(pieces);
        return false;
    }
    pieces->joined += pieces->part.length;
    if (pieces->rest.len == 0u) {
        pieces->whole->length = pieces->joined;
        *pieces = (personseal_pieces){.whole = NULL};
        return false;
    }
    cut(pieces);
    size_t length = pieces->sealing ? personseal_sealed_bytes(pieces->piece.len) : personseal_opened_bytes(pieces->piece.len);
    pieces->part = (personseal_room){pieces->whole->bytes + pieces->joined, length, 0};
    return true;
}

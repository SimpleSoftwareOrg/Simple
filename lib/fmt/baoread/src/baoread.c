#include "lib/fmt/baoread/baoread.h"

#include <string.h>

#include "lib/fmt/baoread/src/baoread_internal.h"

bool baoread_start(baoread *reader, baoread_want want) {
    jpull_limits_t limits = {.max_depth = BAOREAD_DEPTH, .max_string = SIZE_MAX, .skip_overlong = true};
    if (reader == NULL || want < BAOREAD_SEAL || want > BAOREAD_VERSION) return false;
    memset(reader, 0, sizeof *reader);
    reader->want = want;
    reader->found = BAOREAD_LACKS;
    return jpull_init(&reader->pull, reader->scratch, sizeof reader->scratch, &limits);
}

static bool finished(jpull_kind_t kind) { return kind == JP_NEED_MORE || kind == JP_END || kind == JP_ERROR; }

static bool feed(baoread *reader, core_str_t chunk, bool last) {
    jpull_tok_t token;
    jpull_kind_t kind;
    if (reader->broken || reader->ended || !jpull_feed(&reader->pull, chunk, last)) {
        reader->broken = true;
        return false;
    }
    for (kind = jpull_next(&reader->pull, &token); !finished(kind); kind = jpull_next(&reader->pull, &token)) {
        if (!baoread_token(reader, &token)) reader->broken = true;
    }
    reader->ended = kind == JP_END;
    if (kind == JP_ERROR) reader->broken = true;
    return !reader->broken;
}

bool baoread_feed(baoread *reader, core_str_t chunk) {
    if (reader == NULL) return false;
    return feed(reader, chunk, false);
}

static baoread_rc judge_seal(baoread *reader) {
    if (reader->seen != (BAOREAD_SAW_SEALED | BAOREAD_SAW_INITIALIZED)) return BAOREAD_BAD;
    return BAOREAD_OK;
}

static baoread_rc judge_version(baoread *reader) {
    if ((reader->seen & BAOREAD_SAW_CURRENT) == 0) return BAOREAD_BAD;
    if (reader->current == 0) return BAOREAD_LACKS;
    if (reader->newest.number != reader->current) return BAOREAD_BAD;
    return reader->newest.gone || reader->newest.destroyed ? BAOREAD_LACKS : BAOREAD_OK;
}

static baoread_rc judge_value(const baoread *reader) {
    return (reader->seen & BAOREAD_SAW_FIELDS) == 0 ? BAOREAD_BAD : reader->found;
}

baoread_rc baoread_end(baoread *reader) {
    if (reader == NULL) return BAOREAD_BAD;
    if (!feed(reader, (core_str_t){NULL, 0}, true) || !reader->ended) return BAOREAD_BAD;
    if (reader->want == BAOREAD_SEAL) reader->found = judge_seal(reader);
    if (reader->want == BAOREAD_VERSION) reader->found = judge_version(reader);
    if (reader->want == BAOREAD_VALUE) reader->found = judge_value(reader);
    reader->prepared = reader->found == BAOREAD_OK;
    return reader->found;
}

core_str_t baoread_text(const baoread *reader) {
    if (reader == NULL || !reader->prepared) return (core_str_t){NULL, 0};
    return (core_str_t){.ptr = reader->text, .len = reader->text_len};
}

bool baoread_locked(const baoread *reader) { return reader == NULL || !reader->prepared || reader->sealed; }

uint32_t baoread_number(const baoread *reader) {
    return reader == NULL || !reader->prepared ? 0u : reader->current;
}

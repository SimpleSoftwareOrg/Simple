#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/view/pagediff/pagediff.h"

enum { FUZZ_BUF = 16384, FUZZ_LINES = 12, FUZZ_LINE_COUNT = 28, FUZZ_WEIGHTS = 3, FUZZ_HEAD = 3, FUZZ_HALF = 2 };

static pagediff_room fuzz_room;
static pagediff_answer fuzz_first;
static pagediff_answer fuzz_second;
static char fuzz_left[FUZZ_BUF];
static char fuzz_right[FUZZ_BUF];

static const char *const fuzz_lines[FUZZ_LINE_COUNT] = {
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"cart\",\"catalogId\":\"c\"}}\n",
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"other\",\"catalogId\":\"c\"}}\n",
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"cart\",\"components\":"
    "[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"aaa\",\"bbb\"]}]}}\n",
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"cart\",\"components\":"
    "[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"bbb\",\"aaa\"]}]}}\n",
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"cart\",\"components\":[{\"id\":\"aaa\",\"component\":\"Text\",\"text\":\"hi\"}]}}\n",
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"cart\",\"components\":[{\"id\":\"aaa\",\"component\":\"Text\",\"text\":\"bye\"}]}}\n",
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"cart\",\"components\":"
    "[{\"id\":\"aaa\",\"component\":\"Text\",\"text\":{\"@path\":\"/x\"}}]}}\n",
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"cart\",\"components\":"
    "[{\"id\":\"aaa\",\"component\":\"Text\",\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${/x}!\"}}}]}}\n",
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"cart\",\"components\":[{\"id\":\"bbb\",\"component\":\"Divider\"}]}}\n",
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"cart\",\"components\":"
    "[{\"id\":\"bbb\",\"component\":\"Button\",\"child\":\"aaa\",\"variant\":\"primary\",\"action\":{\"event\":{\"name\":\"go\"}}}]}}\n",
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"cart\",\"components\":"
    "[{\"id\":\"bbb\",\"component\":\"List\",\"children\":{\"path\":\"/r\",\"componentId\":\"aaa\"}}]}}\n",
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"cart\",\"components\":"
    "[{\"id\":\"bbb\",\"component\":\"Tabs\",\"tabs\":[{\"title\":\"One\",\"child\":\"aaa\"}]}]}}\n",
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"cart\",\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"root\"]}]}}\n",
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"cart\",\"components\":[{\"id\":\"aaa\",\"component\":\"Balloon\"}]}}\n",
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"cart\",\"components\":[{\"id\":\"ccc\",\"component\":\"Divider\"}]}}\n",
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"cart\",\"components\":[{\"id\":\"bbb\",\"component\":\"Card\",\"child\":\"ccc\"}]}}\n",
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"cart\",\"value\":{\"x\":\"one\",\"r\":[{\"x\":\"two\"}]}}}\n",
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"cart\",\"value\":{\"x\":\"three\",\"r\":[]}}}\n",
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"cart\",\"path\":\"/x\",\"value\":\"four\"}}\n",
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"cart\",\"path\":\"/r/0/x\",\"value\":5}}\n",
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"cart\",\"path\":\"/a~1b\",\"value\":1}}\n",
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"cart\",\"value\":{\"x\":{\"@path\":\"/x\"}}}}\n",
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"cart\",\"path\":\"/x\",\"value\":null}}\n",
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"cart\",\"path\":\"/r\",\"value\":null}}\n",
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"cart\",\"path\":\"/r/0\",\"value\":null}}\n",
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"cart\",\"path\":\"/r/1/x\",\"value\":6}}\n",
    "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"cart\"}}\n",
    "not json\n",
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool in_pool(const pagediff_side *side, core_str_t text) {
    if (text.len == 0) return true;
    return text.ptr >= side->pool && text.ptr + text.len <= side->pool + PAGEDIFF_PAGE_BYTES;
}

static void check_findings(const pagediff_answer *answer) {
    uint32_t expected_named = answer->counted < PAGEDIFF_NAMED_MOST ? answer->counted : PAGEDIFF_NAMED_MOST;
    require(answer->named == expected_named);
    for (uint32_t index = 0; index < answer->named; index++) {
        const pagediff_finding *item = &answer->findings[index];
        require(in_pool(&fuzz_room.sides[0], item->agreed));
        require(in_pool(&fuzz_room.sides[1], item->finished));
        require(in_pool(&fuzz_room.sides[0], item->property) || in_pool(&fuzz_room.sides[1], item->property));
    }
}

static void check_self(core_str_t page) {
    pagediff_ask ask = {.agreed = page, .finished = page, .weights = FUZZ_WEIGHTS};
    bool equal = pagediff_compare(&ask, &fuzz_room, &fuzz_first);
    bool both_read = fuzz_first.agreed == PAGEDIFF_READ && fuzz_first.finished == PAGEDIFF_READ;
    require(equal == fuzz_first.equal);
    require(equal == both_read);
    check_findings(&fuzz_first);
    if (!equal) return;
    for (uint32_t sort = 0; sort < PAGEDIFF_SORTS; sort++) require(fuzz_first.counts[sort] == 0);
}

static void check_pair(core_str_t left, core_str_t right) {
    pagediff_ask forward = {.agreed = left, .finished = right, .weights = FUZZ_WEIGHTS};
    pagediff_ask backward = {.agreed = right, .finished = left, .weights = FUZZ_WEIGHTS};
    bool fwd_ok = pagediff_compare(&forward, &fuzz_room, &fuzz_first);
    bool busy = fuzz_room.sides[0].work > PAGEDIFF_WORK_MOST / FUZZ_HALF ||
                fuzz_room.sides[1].work > PAGEDIFF_WORK_MOST / FUZZ_HALF;
    bool bwd_ok;
    bool all_read;
    check_findings(&fuzz_first);
    if (busy) return;
    bwd_ok = pagediff_compare(&backward, &fuzz_room, &fuzz_second);
    check_findings(&fuzz_second);
    all_read = fuzz_first.agreed == PAGEDIFF_READ && fuzz_first.finished == PAGEDIFF_READ &&
               fuzz_second.agreed == PAGEDIFF_READ && fuzz_second.finished == PAGEDIFF_READ;
    if (!all_read) {
        require(!fwd_ok && !bwd_ok);
        return;
    }
    require(fuzz_first.counts[PAGEDIFF_MISSING] == fuzz_second.counts[PAGEDIFF_NEW]);
    require(fuzz_first.counts[PAGEDIFF_NEW] == fuzz_second.counts[PAGEDIFF_MISSING]);
    for (uint32_t sort = PAGEDIFF_KIND; sort < PAGEDIFF_SORTS; sort++) {
        require(fuzz_first.counts[sort] == fuzz_second.counts[sort]);
    }
}

static core_str_t build_lines(char *storage, const uint8_t *data, size_t count) {
    core_buf_t out;
    (void)core_buf_init(&out, storage, FUZZ_BUF);
    for (size_t index = 0; index < count; index++) {
        core_buf_put_str(&out, core_str_from_cstr(fuzz_lines[data[index] % FUZZ_LINE_COUNT]));
    }
    return core_buf_str(&out);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t left;
    core_str_t right;
    if (size < FUZZ_HEAD) return 0;
    if ((data[0] & 1u) != 0) {
        size_t body = size - FUZZ_HEAD;
        size_t split = ((size_t)data[1] * 256u + (size_t)data[2]) % (body + 1u);
        left = (core_str_t){(const char *)data + FUZZ_HEAD, split};
        right = (core_str_t){(const char *)data + FUZZ_HEAD + split, body - split};
    } else {
        size_t total = size - 1u < FUZZ_LINES ? size - 1u : FUZZ_LINES;
        size_t half = total / FUZZ_HALF;
        left = build_lines(fuzz_left, data + 1u, half);
        right = build_lines(fuzz_right, data + 1u + half, total - half);
    }
    check_self(left);
    check_self(right);
    check_pair(left, right);
    return 0;
}

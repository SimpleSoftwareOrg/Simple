#include <string.h>

#include "lib/view/pagediff/tests/pagediff_kit.h"

enum { PAGE_ROOM = 2097152, SAID_ROOM = 16384, WEIGHTS_ALL = 3 };

const char pagediff_kit_parts[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"title\",\"lines\",\"note\",\"box\"]},"
    "{\"id\":\"box\",\"component\":\"Column\",\"children\":[\"pay\",\"more\"]},"
    "{\"id\":\"title\",\"component\":\"Text\",\"text\":\"Cart\"},"
    "{\"id\":\"lines\",\"component\":\"List\",\"children\":{\"path\":\"/lines\",\"componentId\":\"line\"}},"
    "{\"id\":\"line\",\"component\":\"Text\",\"text\":{\"@path\":\"name\"}},"
    "{\"id\":\"note\",\"component\":\"Divider\"},"
    "{\"id\":\"pay\",\"component\":\"Button\",\"child\":\"pay_words\",\"variant\":\"primary\","
    "\"action\":{\"event\":{\"name\":\"order.pay\",\"context\":{\"table\":{\"@path\":\"/table\"}}}}},"
    "{\"id\":\"pay_words\",\"component\":\"Text\",\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Pay ${/sum}\"}}},"
    "{\"id\":\"more\",\"component\":\"MenuItem\",\"label\":\"More at 21:00\",\"action\":{\"event\":{\"name\":\"more.open\"}}},"
    "{\"id\":\"extra\",\"component\":\"Divider\"}";

const char pagediff_kit_data[] = "{\"sum\":\"12.00\",\"table\":4,\"lines\":[{\"name\":\"Tea\"},{\"name\":\"Cake\"}]}";

static pagediff_room kit_room;
static pagediff_answer kit_answer;
static char kit_pages[2][PAGE_ROOM];
static char kit_swap[PAGE_ROOM];
static char kit_said_bytes[SAID_ROOM];
static core_str_t kit_loose_names[PAGEDIFF_LOOSE_MOST];
static uint32_t kit_loose_count;
static uint32_t kit_weights = WEIGHTS_ALL;

static const char *state_word(pagediff_state state) {
    static const char *const words[] = {
        "read",
        "too long",
        "not json",
        "not a page",
        "not known",
        "no root",
        "two places",
        "too many",
    };
    return words[state];
}

static const char *sort_word(pagediff_sort sort) {
    static const char *const words[] = {
        "missing",
        "new",
        "kind",
        "parent",
        "order",
        "words",
        "action",
        "setting",
    };
    return words[sort];
}

core_str_t pagediff_kit_page(uint32_t place, const char *parts, const char *data) {
    core_buf_t out;
    CORE_BUF_START(&out, kit_pages[place]);
    core_buf_put_str(&out, core_str_from_cstr("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"cart\",\"catalogId\":\"c\"}}\n"));
    core_buf_put_str(&out, core_str_from_cstr("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"cart\",\"components\":["));
    core_buf_put_str(&out, core_str_from_cstr(parts));
    core_buf_put_str(&out, core_str_from_cstr("]}}\n{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"cart\",\"value\":"));
    core_buf_put_str(&out, core_str_from_cstr(data));
    core_buf_put_str(&out, core_str_from_cstr("}}\n"));
    return core_buf_str(&out);
}

static void put_state(core_buf_t *out, const char *side, pagediff_state state, uint32_t line) {
    core_buf_put_str(out, core_str_from_cstr(side));
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, core_str_from_cstr(state_word(state)));
    if (line > 0) {
        core_buf_put_char(out, ' ');
        core_buf_put_u64(out, line);
    }
}

static void put_finding(core_buf_t *out, const pagediff_finding *item) {
    core_buf_put_str(out, core_str_from_cstr(sort_word(item->sort)));
    core_buf_put_char(out, ' ');
    if (item->sort == PAGEDIFF_NEW) {
        core_buf_put_str(out, item->finished);
        return;
    }
    core_buf_put_str(out, item->agreed);
    if (item->sort == PAGEDIFF_ORDER) {
        core_buf_put_char(out, ' ');
        core_buf_put_str(out, item->finished);
        return;
    }
    if (item->property.len > 0) {
        core_buf_put_char(out, '.');
        core_buf_put_str(out, item->property);
    }
}

static const char *kit_format(core_buf_t *out) {
    if (kit_answer.agreed != PAGEDIFF_READ) {
        put_state(out, "agreed", kit_answer.agreed, kit_answer.agreed_line);
        return core_buf_cstr(out);
    }
    if (kit_answer.finished != PAGEDIFF_READ) {
        put_state(out, "finished", kit_answer.finished, kit_answer.finished_line);
        return core_buf_cstr(out);
    }
    for (uint32_t index = 0; index < kit_answer.named; index++) {
        if (index > 0) core_buf_put_str(out, core_str_from_cstr("; "));
        put_finding(out, &kit_answer.findings[index]);
    }
    return core_buf_cstr(out);
}

const char *pagediff_kit_said(core_str_t agreed, core_str_t finished) {
    pagediff_ask ask = {
        .agreed = agreed,
        .finished = finished,
        .loose = kit_loose_names,
        .loose_count = kit_loose_count,
        .weights = kit_weights,
    };
    core_buf_t out;
    CORE_BUF_START(&out, kit_said_bytes);
    bool compared = pagediff_compare(&ask, &kit_room, &kit_answer);
    if (!compared && kit_answer.agreed == PAGEDIFF_READ && kit_answer.finished == PAGEDIFF_READ) return "kit: not compared";
    return kit_format(&out);
}

const char *pagediff_kit_changed(const char *old, const char *with) {
    core_str_t agreed = pagediff_kit_page(0, pagediff_kit_parts, pagediff_kit_data);
    core_str_t base = pagediff_kit_page(1, pagediff_kit_parts, pagediff_kit_data);
    core_str_t needle = core_str_from_cstr(old);
    core_str_t tail;
    core_buf_t out;
    size_t place = core_str_find(base, needle);
    if (place == CORE_NPOS) return "kit: not once";
    tail = (core_str_t){base.ptr + place + needle.len, base.len - place - needle.len};
    if (core_str_find(tail, needle) != CORE_NPOS) return "kit: not once";
    CORE_BUF_START(&out, kit_swap);
    core_buf_put(&out, base.ptr, place);
    core_buf_put_str(&out, core_str_from_cstr(with));
    core_buf_put_str(&out, tail);
    return pagediff_kit_said(agreed, core_buf_str(&out));
}

void pagediff_kit_loose(const char *name) {
    if (name == NULL) {
        kit_loose_count = 0;
        return;
    }
    if (kit_loose_count < PAGEDIFF_LOOSE_MOST) {
        kit_loose_names[kit_loose_count] = core_str_from_cstr(name);
        kit_loose_count++;
    }
}

void pagediff_kit_weights(uint32_t weights) {
    kit_weights = weights;
}

const pagediff_answer *pagediff_kit_answer(void) {
    return &kit_answer;
}

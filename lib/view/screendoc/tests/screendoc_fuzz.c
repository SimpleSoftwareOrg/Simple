#include <stdlib.h>
#include <string.h>

#include "lib/view/screendoc/channels_json.h"
#include "lib/view/screendoc/mynights_json.h"
#include "lib/view/screendoc/today_json.h"
#include "lib/view/screendoc/week_json.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { FUZZ_BYTES = 65536, FUZZ_EDIT_BYTES = 3, FUZZ_EDITS_MAX = 4, FUZZ_DOCUMENTS = 5, FUZZ_RAW = 255 };

static const char *const fuzz_words[] = {
    "null", "[]", "{}", "\"\"", "0", "-1", "1", "40", "true", "\"root\"", "\"_x\"", "\"/alerts/rows\"", "\"/alerts/none\"", "\"/alerts/may\"",
    "\"/nights/rows\"", "\"title\"", "\"what\"", "\"text\"", "\"steps\"", "\"step\"", "\"post\"", "\"content_hash\"", "\"picture\"", "\"words\"",
    "{\"@path\":\"what\"}", "{\"@path\":\"title\"}", "{\"@path\":\"picture\"}", "{\"@path\":\"/alerts/rows\"}",
    "{\"path\":\"/alerts/rows\",\"componentId\":\"alert\"}", "{\"path\":\"/alerts/may\",\"componentId\":\"alerts\"}",
    "{\"path\":\"steps\",\"componentId\":\"alert_do\"}", "{\"@call\":\"formatString\",\"args\":{\"value\":\"${title}: ${what}\"}}",
    "{\"@call\":\"formatString\",\"args\":{\"value\":\"${\"}}", "{\"@call\":\"formatString\",\"args\":{\"value\":\"\\\\${}\"}}", "\"www.x\"",
        "\"0888 123 456\"",
    "\"31/12/2026 22:00\"", "\"\\u2764\\ufe0f\"", "\"a@b\"", "\"\\uff10\\uff18\\uff18\\uff18 123 456\"", "\"Approve\"", "\"Row\"", "9", "[\"list\"]",
    "\"a\\u200db\"", "\"\\ud83d\\udc69\\u200d\\ud83d\\udcbb\"", "\"a\\n\\n\\n\\nb\"", "\"Text\"", "\"juiVerbatim\"", "\"Card\"", "\"Column\"", "\"Divider\"",
        "\"Button\"", "\"Image\"",
    "\"caption\"", "\"contain\"", "\"center\"", "\"home\"", "\"screens.open\"", "\"desk.approve\"", "\"desk.alerts\"", "\"cases.list\"",
    "{\"event\":{\"name\":\"screens.open\",\"context\":{\"screen\":\"week\"}}}",
    "\"PaceBar\"", "\"io.github.simplesoftwareorg.jui.work.v1\"", "{\"@path\":\"used\"}", "{\"@path\":\"/pace/rows\"}",
    "{\"path\":\"/pace/rows\",\"componentId\":\"line\"}", "\"accent\""};

static const char fuzz_data[] =
    "{\"alerts\":{\"rows\":[{\"what\":\"Late\",\"why\":\"No\",\"steps\":[{\"words\":\"Do\",\"step\":1}]},{\"what\":\"Gap\",\"steps\":[]}],\"none\":[],"
    "\"may\":[{}]},\"waiting\":{\"rows\":[{\"title\":\"One\",\"look\":[{\"words\":\"Look\"}]}],\"none\":[],\"may\":[{}]},"
    "\"nights\":{\"rows\":[{\"title\":\"N\",\"posts\":[{\"ready\":[{\"text\":\"x\"}]}]}],\"none\":[{\"text\":\"Free\"}],\"may\":[]},"
    "\"channels\":{\"rows\":[{\"channel_name\":\"A\",\"switch\":[{\"words\":\"Off\",\"enabled\":true}]}]}}";

static const char fuzz_pace[] =
    "{\"surfaceId\":\"today\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":"
    "{\"extensions\":{\"simple_screen\":{\"title\":\"Pace\",\"icon\":\"home\",\"sources\":{\"pace\":{\"read\":\"desk.pace\"}}}}},"
    "\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/pace/rows\",\"componentId\":\"line\"}},"
    "{\"id\":\"line\",\"component\":\"Column\",\"children\":[\"name\",\"bar\"]},"
    "{\"id\":\"name\",\"component\":\"Text\",\"text\":{\"@path\":\"title\"},\"juiVerbatim\":true},"
    "{\"id\":\"bar\",\"component\":\"PaceBar\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.work.v1\",\"label\":\"\","
    "\"value\":{\"@path\":\"used\"},\"tone\":\"accent\"}]}";

static char fuzz_text[2][FUZZ_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void screendoc_fuzz_require(bool holds) {
    if (!holds) abort();
}

static const char *screendoc_fuzz_document(uint8_t which) {
    static const char *const documents[] = {(const char *)today_json, (const char *)week_json, (const char *)channels_json,
                                            (const char *)mynights_json, fuzz_pace};
    return documents[which % FUZZ_DOCUMENTS];
}

static size_t fuzz_value_end(const char *text, size_t start) {
    if (text[start] != '"') return start + strcspn(text + start, ",]}");
    size_t end = start + 1;
    while (text[end] != '\0' && text[end] != '"') end += text[end] == '\\' && text[end + 1] != '\0' ? 2 : 1;
    return text[end] == '\0' ? end : end + 1;
}

static void fuzz_edit(char *into, const char *from, const uint8_t *edit) {
    size_t length = strlen(from);
    size_t place = (size_t)(edit[0] | (uint32_t)edit[1] << 8u) % length;
    size_t start = place + strcspn(from + place, "\"");
    const char *word = fuzz_words[edit[2] % (sizeof fuzz_words / sizeof *fuzz_words)];
    size_t end = start < length ? fuzz_value_end(from, start) : length;
    core_buf_t text;
    screendoc_fuzz_require(core_buf_init(&text, into, FUZZ_BYTES));
    core_buf_put(&text, from, start);
    core_buf_put_str(&text, core_str_from_cstr(word));
    core_buf_put(&text, from + end, length - end);
    screendoc_fuzz_require(!core_buf_overflow(&text));
}

static bool fuzz_row_named(const rows_table *table, uint32_t shape) {
    for (uint32_t index = 0; index < table->column_count; index++) {
        if (table->columns[index].shape == shape && strcmp(table->columns[index].name, "id") == 0) return true;
    }
    return false;
}

static void fuzz_button(const screendoc_part *part) {
    core_str_t component = {0};
    json_get_str(json_obj_get(part->value, core_str_from_cstr("component")), &component);
    if (part->scope != 1 || !core_str_eq(component, core_str_from_cstr("Button"))) return;
    uint32_t shape = part->shape;
    screendoc_fuzz_require(fuzz_row_named(part->table, shape));
    for (uint32_t index = part->table->list_count; index > 0; index--) {
        const rows_list *list = &part->table->lists[index - 1];
        if (list->shape != shape) continue;
        shape = list->parent;
        screendoc_fuzz_require(fuzz_row_named(part->table, shape));
    }
    screendoc_fuzz_require(shape == part->table->shape);
}

static void screendoc_fuzz_counts(void) {
    uint64_t found[SCREENDOC_SOURCES_MAX];
    screendoc *doc = screendoc_kit_read();
    screendoc_feed feed = screendoc_kit_feed(fuzz_data);
    screendoc_fuzz_require(feed.data != NULL && doc->part_count <= SCREENDOC_PARTS_MAX && doc->source_count <= SCREENDOC_SOURCES_MAX);
    screendoc_fuzz_require(screendoc_stored(doc, NULL) <= SCREENDOC_STORED_MAX);
    screendoc_fuzz_require(screendoc_drawn(doc, &feed) >= 1 && screendoc_drawn(doc, &feed) <= 2 * SCREENDOC_PARTS_MAX);
    screendoc_found(doc, &feed, core_str_from_cstr("desk.alerts"), found);
    for (uint32_t index = 0; index < SCREENDOC_SOURCES_MAX; index++) screendoc_fuzz_require((found[index] & ~UINT64_C(3)) == 0);
    for (uint32_t index = 0; index < doc->part_count; index++) {
        screendoc_fuzz_require(doc->parts[index].button <= doc->part_count && doc->parts[index].placed);
        fuzz_button(&doc->parts[index]);
    }
}

static bool fuzz_judge(const char *document, uint8_t which) {
    static const char *const screens[] = {"today", "week", "channels", "mynights", "today"};
    bool paced = which % FUZZ_DOCUMENTS == FUZZ_DOCUMENTS - 1;
    const screendoc_rules *rules = paced ? &screendoc_kit_pace_rules : &screendoc_kit_rules;
    const char *said = screendoc_kit_judged(rules, document, screens[which % FUZZ_DOCUMENTS]);
    screendoc_fuzz_require(!screendoc_kit_broke(said));
    if (*said != '\0') return false;
    screendoc_fuzz_counts();
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0) return 0;
    if (data[0] == FUZZ_RAW) {
        size_t length = size - 1 < FUZZ_BYTES - 1 ? size - 1 : FUZZ_BYTES - 1;
        memcpy(fuzz_text[0], data + 1, length);
        fuzz_text[0][length] = '\0';
        fuzz_judge(fuzz_text[0], 0);
        return 0;
    }
    const char *text = screendoc_fuzz_document(data[0]);
    size_t edits = (size - 1) / FUZZ_EDIT_BYTES < FUZZ_EDITS_MAX ? (size - 1) / FUZZ_EDIT_BYTES : FUZZ_EDITS_MAX;
    for (size_t index = 0; index < edits; index++) {
        fuzz_edit(fuzz_text[index % 2], text, data + 1 + index * FUZZ_EDIT_BYTES);
        text = fuzz_text[index % 2];
    }
    screendoc_fuzz_require(fuzz_judge(text, data[0]) || edits > 0);
    return 0;
}

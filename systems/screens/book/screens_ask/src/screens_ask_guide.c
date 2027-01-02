#include <stdbool.h>
#include <stdint.h>

#include "lib/view/screendoc/kinds/screendoc_kinds.h"
#include "systems/screens/book/screens_ask/src/screens_ask_part.h"

enum { TOPIC_START, TOPIC_DOCUMENT, TOPIC_READS, TOPIC_ACTIONS };

static const char guide_way[] =
    "The screens are configuration. A page is a list of blocks at an address; a block shows what one to three reads give. Both are JSON "
    "documents of at most 32768 bytes. No build and no deploy is needed to change one.\n"
    "The way: 1. list names all of them. 2. show gives the document and its number. 3. Change that text and give it to try with made_from "
    "(that number) and a reason. Every fault comes back with its place. 4. Look at the address try gives; only the owners see it. "
    "5. keep shows what would change, and with confirm and seen it stands for everybody at once. 6. undo goes one step back at once.\n"
    "Rights never come from a document: every read checks the person, and what somebody may not see stays out. A new page is kept only by "
    "an owner's own press on Keep.\n"
    "Arguments: name is small letters, digits and _; one that exists changes that one, another makes a new one. document is the whole one, as "
    "an object or its text. made_from is 0 for the one in the program. reason says what changes and why, at most 200 bytes, and stays in the "
    "history. keep needs confirm true and seen, the number the look named. show with built_in gives the one in the program also when "
    "another stands; a document over 30000 bytes comes in parts, and from gives the next. drop makes room when the store is full.\n";

static const char guide_block[] =
    "\nA block, keys in any order:\n"
    "name: small letters, digits, _, at most 24. title: its words above it, at most 40 bytes. says: what it is, at most 80 bytes.\n"
    "need: who may see it: [\"basic\"], [\"own\"], [\"owner\"], or areas with a level such as [\"stock 1\"]. It must be what its reads ask; the "
    "fault says the right one.\n"
    "card: true draws a card around it. self_titled: true when it writes its title itself. quiet: true leaves it out when it is empty. "
    "beside, aside, broad: its place on a wide screen. icon: see about document.\n"
    "settings: values a page may set, [] for none: {\"key\",\"title\",\"counts\",\"first\",\"least\",\"most\",\"step\"} or with \"choices\".\n"
    "sources: one to three of {\"name\":\"nights\",\"read\":\"calendar.upcoming\",\"arguments\":{\"limit\":3},\"rows\":3,\"also\":[\"id\"]}. An "
    "argument is a value or {\"param\":\"night\"}, a value of the page's address or of a setting. also: columns wanted beside the shown ones, "
    "such as id. words: {\"name\",\"area\",\"calm\",\"one\",\"many\",\"more\"}, what is written when there is nothing or more.\n"
    "document: the parts, see about document. narrow: the parts that are different on a phone.\n";

static const char guide_page[] =
    "\nA page, keys in any order:\n"
    "name, title, says, need: as for a block. address: such as /nights or /night/{night}. parent: the page the way back leads to.\n"
    "menu: {\"place\":2,\"icon\":\"calendarToday\"}; left out, it stands in no menu.\n"
    "blocks: 1 to 12 of {\"block\":\"month\",\"title\":\"\",\"width\":\"half\",\"settings\":{\"days\":\"31\"}}. width: full, half, third or broad; "
    "left out, the block's own. Each block is in the program or kept already: keep a new block before the page that names it. The page at / "
    "has need [\"basic\"].\n";

static const char guide_document[] =
    "The document of a block is a list of parts. The part with the id root is the first; every other part has one place, named by its id in "
    "children or child of another one.\n"
    "Rows: \"children\":{\"path\":\"/nights/rows\",\"componentId\":\"one\"} draws the part one for every row of the source nights. In such a part "
    "{\"@path\":\"title\"} is a fact of the row, and {\"path\":\"tips\",\"componentId\":\"tip\"} a list inside it.\n"
    "Nothing there: \"/nights/none\" has one row with the fact text, the calm words of the source, when there is no row.\n"
    "A Text with a fact needs \"juiVerbatim\": true. Words of the block itself are written as they are, without addresses and telephone "
    "numbers.\n"
    "\nThe parts and their settings; * must be there:";

static const char guide_chart[] =
    "\n\nA chart stands in the part that is drawn for a row of a source, and takes one list of that row, at most 31 points (a PieChart 8), at most 6 "
    "charts in a block. The server writes the numbers, also as text; a point that is not known keeps its place with a mark and is named under the chart. "
    "A value with a fact beside it that says whether it is whole names that one, such as \"known\":{\"@path\":\"known\"}. "
    "Put \"rows\":1 at a source that has one row: each row counts for what a block can hold. Example:\n"
    "{\"id\":\"days\",\"component\":\"BarChart\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\",\"@accessibility\":{\"label\":\"Requests a day\"},"
    "\"rows\":{\"path\":\"days\"},\"label\":{\"@path\":\"day\"},\"unknown\":\"not known\",\"children\":[\"asked\"]},\n"
    "{\"id\":\"asked\",\"component\":\"Series\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.chart.v1\",\"label\":\"Requests\","
    "\"value\":{\"@path\":\"request_count\"}}";

static const char guide_forms[] =
    "\n\nForms in rows:\n"
    "- Row id in a form button: an asked form button inside a row may take a column of its own row for a field in days (kind day) or ids "
    "(the row's id or server key text, ROWS_RANK_ALWAYS, never sign-in).\n"
    "- Fields inside rows: TextField, MoneyInput, Select and CheckBox may stand in an outer row bound by relative path to a column the read "
    "marks as a field (the row needs an open id column; DateTimeInput stays outside rows). One button outside the rows with a field in lists "
    "takes {\"@path\":\"/<source>/rows\"} of a source in its own block only, with 1 to 12 field columns, within the 16384-byte browser payload limit.\n"
    "- Form with a page value: a button that sends both a /form/<name> field and another @path needs a source asked with the night, the month or "
    "the thing of the address (never a setting of the block), and may only stand on a page whose address gives that value.";

static void put_example(const screens_ask_run *run, uint8_t kind) {
    core_str_t smallest = {0};
    core_str_t name;
    core_str_t text;
    for (uint32_t index = 0; screens_of_the_club.standard_at(kind, index, &name, &text); index++) {
        if (smallest.len == 0 || text.len < smallest.len) smallest = text;
    }
    if (smallest.len == 0) return;
    screens_ask_say(run, kind == SCREENBOOK_PAGE ? "\nA page that works, as it is in the program:\n" : "\nA block that works, as it is in the program:\n");
    screens_ask_put(run, smallest);
    screens_ask_say(run, "\n");
}

static void guide_start(const screens_ask_run *run) {
    screens_ask_say(run, guide_way);
    screens_ask_say(run, guide_block);
    put_example(run, SCREENBOOK_BLOCK);
    screens_ask_say(run, guide_page);
    put_example(run, SCREENBOOK_PAGE);
    screens_ask_say(run, "\nMore: guide with about document (the parts), reads (what can be shown), actions (what a button can do), or with read and "
                         "a name for every fact of one read.");
}

static const char *kind_words(uint8_t kind) {
    static const char *const words[] = {[SCREENDOC_WORDS] = "text or fact", [SCREENDOC_PICTURE] = "picture of a row", [SCREENDOC_ICON] = "name of an icon",
                                        [SCREENDOC_CHOICE] = "", [SCREENDOC_CHILD] = "id of a part", [SCREENDOC_CHILDREN] = "ids or rows",
                                        [SCREENDOC_PRESS] = "see about actions", [SCREENDOC_NUMBER] = "number", [SCREENDOC_FLAG] = "true or false",
                                        [SCREENDOC_FIELD] = "row field or /form/name", [SCREENDOC_FAULT] = "/form/faults/name",
                                        [SCREENDOC_ROWS] = "list of the row", [SCREENDOC_POINT] = "day, words or juiPick",
                                        [SCREENDOC_AMOUNT] = "number or money, or juiDivide", [SCREENDOC_WRITTEN] = "written words",
                                        [SCREENDOC_STATE] = "true when the value is whole"};
    return kind < sizeof words / sizeof words[0] && words[kind] != NULL ? words[kind] : "value";
}

static void put_setting(const screens_ask_run *run, const screendoc_setting *setting) {
    screens_ask_say(run, " ");
    screens_ask_say(run, setting->name);
    screens_ask_say(run, setting->needed ? "* (" : " (");
    screens_ask_say(run, kind_words(setting->kind));
    for (uint32_t choice = 0; choice < setting->choice_count; choice++) {
        if (choice != 0) screens_ask_say(run, ", ");
        screens_ask_say(run, setting->choices[choice]);
    }
    if (setting->kind == SCREENDOC_NUMBER) {
        screens_ask_say(run, " ");
        screens_ask_number(run, setting->least);
        screens_ask_say(run, " to ");
        screens_ask_number(run, setting->most);
    }
    screens_ask_say(run, ")");
}

static void guide_parts(const screens_ask_run *run) {
    screens_ask_say(run, guide_document);
    for (uint32_t kind = 0; kind < screendoc_kind_count; kind++) {
        screens_ask_say(run, "\n");
        screens_ask_say(run, screendoc_kinds[kind].name);
        screens_ask_say(run, ":");
        for (uint32_t index = 0; index < screendoc_kinds[kind].setting_count; index++) put_setting(run, &screendoc_kinds[kind].settings[index]);
        if (screendoc_kinds[kind].catalog == NULL) continue;
        screens_ask_say(run, " with \"@catalogId\": \"");
        screens_ask_say(run, screendoc_kinds[kind].catalog);
        screens_ask_say(run, "\"");
    }
    screens_ask_say(run, guide_chart);
    screens_ask_say(run, guide_forms);
    screens_ask_say(run, "\nIcons:");
    for (uint32_t icon = 0; icon < screendoc_icon_count; icon++) {
        screens_ask_say(run, " ");
        screens_ask_say(run, screendoc_icons[icon]);
    }
}

static bool guide_topic(const screens_ask_run *run, core_str_t about) {
    static const char *const topics[] = {"start", "document", "reads", "actions"};
    uint32_t topic = 0;
    while (topic < sizeof topics / sizeof topics[0] && !core_str_eq(about, core_str_from_cstr(topics[topic]))) topic++;
    switch (topic) {
    case TOPIC_START: guide_start(run); return true;
    case TOPIC_DOCUMENT: guide_parts(run); return true;
    case TOPIC_READS: screens_ask_guide_reads(run); return true;
    case TOPIC_ACTIONS: screens_ask_guide_actions(run); return true;
    default: return false;
    }
}

void screens_ask_guide(screens_ask_run *run) {
    static const char *const names[] = {"about", "read"};
    static const args_field about_field = {.name = "about", .wrong = "about is start, document, reads or actions."};
    static const args_field read_field = {.name = "read", .wrong = "read is the name of a read, such as calendar.upcoming."};
    core_str_t about = core_str_from_cstr("start");
    core_str_t read;
    screens_ask_known(run, names, sizeof names / sizeof names[0]);
    args_rc one = args_string(&run->reader, &read_field, &read);
    if (args_string(&run->reader, &about_field, &about) == ARGS_FAILED || args_failing(&run->reader)) return;
    if (one == ARGS_GIVEN) {
        screens_ask_guide_read(run, read);
        return;
    }
    if (!guide_topic(run, about)) screens_ask_refuse(run, about_field.wrong);
}

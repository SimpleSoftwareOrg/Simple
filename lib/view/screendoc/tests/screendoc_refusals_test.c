#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screendoc/channels_json.h"
#include "lib/view/screendoc/today_json.h"
#include "lib/view/screendoc/week_json.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { REFUSALS_CHECKED_BYTES = 32768 };

typedef struct refusals_case {
    const char *old;
    const char *fresh;
    const char *said;
} refusals_case;

typedef struct refusals_base {
    const char *document;
    const char *screen;
} refusals_base;

static void refusals_each(ctest_t *test, refusals_base base, const refusals_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        const char *edited = screendoc_kit_edited(base.document, (screendoc_kit_edit){.old = cases[index].old, .fresh = cases[index].fresh});
        const char *said = screendoc_kit_reasons(edited, base.screen);
        CHECK(test, screendoc_kit_holds(said, cases[index].said));
        if (!screendoc_kit_holds(said, cases[index].said)) CHECK_EQ_STR(test, said, cases[index].said);
    }
}

static const char *refusals_today(void) {
    return (const char *)today_json;
}

static refusals_base refusals_today_base(void) {
    return (refusals_base){.document = refusals_today(), .screen = "today"};
}

static const refusals_case refusals_values[] = {
    {"\"rows\":10", "\"rows\":0", "source alerts, rows: must be a whole number from 1 to 40.\n"},
    {"\"rows\":10", "\"rows\":41", "source alerts, rows: must be a whole number from 1 to 40.\n"},
    {"\"rows\":10", "\"rows\":1000000000000000000000", "source alerts, rows: must be a whole number from 1 to 40.\n"},
    {"\"rows\":10", "\"rows\":1.5", "source alerts, rows: must be a whole number from 1 to 40.\n"},
    {"\"rows\":10", "\"rows\":null", "source alerts, rows: must be a whole number from 1 to 40.\n"},
    {"\"rows\":10", "\"row\":10", "source alerts: \"row\" is not known. Possible: read, args, hide, only, rows."},
    {"{\"read\":\"desk.alerts\",\"rows\":10}", "null", "source alerts: must be an object with read, "},
    {"\"read\":\"desk.alerts\"", "\"read\":7", "source alerts, read: needs the name of a read as text."},
    {"\"read\":\"desk.alerts\"", "\"read\":\"desk.alert\"", "source alerts, read: \"desk.alert\" is not a read. Close to it: desk.alerts.\n"},
    {"\"read\":\"desk.alerts\"", "\"read\":\"cases.list\"", "\"cases.list\" cannot be used: every look at it is written down."},
    {"\"read\":\"desk.alerts\"", "\"read\":\"rota.list\"", "\"rota.list\" cannot be used: nobody decided yet who may see this."},
    {"\"rows\":10", "\"args\":{\"days\":3}", "source alerts, args: \"days\" is not known. Possible: nothing."},
    {"\"rows\":10", "\"hide\":{\"why\":[\"x\"]}", "source alerts, hide: \"why\" is not known. Possible: channel, kind."},
    {"\"rows\":10", "\"only\":{\"channel\":[]}", "source alerts, only: is a list of 1 to 16 values as text"},
    {"\"rows\":10", "\"only\":{\"channel\":[3]}", "source alerts, only: is a list of 1 to 16 values as text"},
    {"\"rows\":10", "\"only\":{\"channel\":\"3\"}", "source alerts, only: is a list of 1 to 16 values as text"},
    {"\"rows\":10", "\"only\":[\"3\"]", "source alerts, only: must be an object with channel, kind."},
    {"{\"alerts\":{\"read\"", "{\"answers\":{\"read\"", "source answers: is a name the page keeps for itself."},
    {"{\"alerts\":{\"read\"", "{\"Alerts\":{\"read\"", "source Alerts: needs a name of at most 32 small letters"},
    {"{\"alerts\":{\"read\"", "{\"alerts_\":{\"read\"", "source alerts_: needs a name of at most 32 small letters"},
    {"{\"alerts\":{\"read\"", "{\"alerts__t\":{\"read\"", "digits and _, a letter first. It holds no __ and does not end in _.\n"},
    {"\"id\":\"alert_b\"", "\"id\":\"alert__b\"", "part alert__b: needs an id of at most 48 small letters"},
    {"\"id\":\"alert_b\"", "\"id\":\"alert_b_\"", "digits and _, a letter first. It holds no __ and does not end in _.\n"},
    {"\"title\":\"Today\"", "\"title\":\"\"", "title: must be text of 1 to 40 letters."},
    {"\"title\":\"Today\"", "\"title\":\"  \"", "title: must be text of 1 to 40 letters."},
    {"\"title\":\"Today\"", "\"title\":\"01234567890123456789012345678901234567890\"", "title: must be text of 1 to 40 letters."},
    {"\"title\":\"Today\"", "\"title\":{\"@path\":\"x\"}", "title: must be text of 1 to 40 letters."},
    {"\"title\":\"Today\"", "\"title\":\"See evil.example\"", "title: holds a web or e-mail address."},
    {"\"rows\":10", "\"only\":{\"kind\":[\"01234567890123456789012345678901234567890123456789012345678901234\"]}", "source alerts, only: is a list of 1 to 16"},
    {"\"rows\":10", "\"only\":{\"kind\":[\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\",\"\"]}",
     "source alerts, only: is a list of 1 to 16"},
    {"\"icon\":\"home\"", "\"icon\":\"skull\"", "icon: there is no icon \"skull\".\n"},
    {"\"icon\":\"home\"", "\"icon\":\"abcdefghijabcdefghijabcdefghijabcdefghijabcdefghijabcdefghij\"", "icon: there is no icon \"abcdefghij"},
    {"\"icon\":\"home\"", "\"icon\":null", "icon: there is no icon \"\".\n"},
    {"\"icon\":\"home\"", "\"icon\":\"home\",\"default\":true", "simple_screen: \"default\" is not known. Possible: title, icon, sources."},
    {"{\"extensions\":{", "{\"made_by\":\"Ash\",\"extensions\":{", "metadata: \"made_by\" is not known. Possible: extensions."},
    {"{\"extensions\":{", "{\"extensions\":{\"other\":{},", "extensions: \"other\" is not known. Possible: simple_screen."},
    {"\"surfaceId\":\"today\"", "\"surfaceId\":\"_ask\"", "surfaceId: must be \"today\", the name of the screen."},
    {"\"surfaceId\":\"today\"", "\"surfaceId\":null", "surfaceId: must be \"today\", the name of the screen."},
    {"catalogs/basic/", "catalogs/other/", "catalogId: must be https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\n"},
    {"\"components\":[", "\"components\":[null,", "components: holds something that is no part."},
    {"\"components\":[", "\"components\":[{\"id\":\"root\",\"component\":\"Divider\"},", "part root: is there twice."},
    {"\"id\":\"root\"", "\"id\":\"rooted\"", "root: is missing."},
};

static void t_wrong_values_are_refused_at_every_level(ctest_t *test) {
    refusals_each(test, refusals_today_base(), refusals_values, sizeof refusals_values / sizeof *refusals_values);
    CHECK(test, screendoc_kit_holds(screendoc_kit_reasons("null", "today"), "screen: must be an object with surfaceId, "));
    CHECK(test, screendoc_kit_holds(screendoc_kit_reasons("[]", "today"), "screen: must be an object with surfaceId, "));
    CHECK(test, screendoc_kit_holds(screendoc_kit_reasons("{", "today"), "screen: this is not complete JSON; the mistake is at or before byte 1.\n"));
    CHECK(test, screendoc_kit_holds(screendoc_kit_reasons("{\"a\":1,\"a\":2}", "today"),
    "screen: this is not complete JSON; the mistake is at or before byte 7.\n"));
    CHECK(test, screendoc_kit_holds(screendoc_kit_reasons("[[[[[[[[[[[[[[[[[[[[[]]]]]]]]]]]]]]]]]]]]]", "today"),
                                    "screen: holds too many values, or lists inside"));
    CHECK(test, screendoc_kit_holds(screendoc_kit_reasons("{\"metadata\":null}", "today"), "metadata: must be an object with extensions."));
    CHECK(test, screendoc_kit_holds(screendoc_kit_reasons("{\"components\":null}", "today"), "components: must be a list of at most 160 parts."));
}

static void t_arguments_stay_inside_the_limits_of_the_read(ctest_t *test) {
    static const refusals_case cases[] = {
        {"\"days\":7", "\"days\":9999", "source nights, days: must be a whole number from 1 to 14.\n"},
        {"\"days\":7", "\"days\":0", "source nights, days: must be a whole number from 1 to 14.\n"},
        {"\"days\":7", "\"days\":\"7\"", "source nights, days: must be a whole number from 1 to 14.\n"},
        {"{\"days\":7}", "null", "source nights, args: must be an object with days."},
        {"\"read\":\"desk.week\"", "\"read\":\"desk.week\",\"rows\":40,\"only\":{}", ""},
    };
    refusals_each(test, (refusals_base){(const char *)week_json, "week"}, cases, sizeof cases / sizeof *cases);
    screendoc_kit_edit most = {"\"days\":7", "\"days\":14"};
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_edited((const char *)week_json, most), "week"), "");
}

static const refusals_case refusals_settings[] = {
    {"\"name\":\"warning\"", "\"name\":{\"@path\":\"kind\"}", "part alert_i, name: is chosen by name in the screen, not from the data."},
    {"\"name\":\"warning\"", "\"name\":\"warn\"", "part alert_i, name: there is no icon \"warn\". Close to it: warning."},
    {"{\"@path\":\"why\"},\"variant\":\"caption\"", "{\"@path\":\"why\"},\"variant\":{\"@path\":\"kind\"}",
     "part alert_why, variant: is chosen by name in the screen, never taken from the data. Possible: body, caption."},
    {"{\"@path\":\"why\"},\"variant\":\"caption\"", "{\"@path\":\"why\"},\"variant\":\"h1\"", "part alert_why, variant: is chosen by name"},
    {"{\"@path\":\"why\"},\"variant\":\"caption\"", "{\"@path\":\"why\"},\"color\":\"red\"",
     "part alert_why, color: is not known here. Possible: text, variant, weight, juiTone, juiStrong, juiSize."},
    {"{\"@path\":\"why\"},\"variant\":\"caption\"", "{\"@path\":\"why\"},\"juiTone\":{\"@path\":\"kind\"}",
     "part alert_why, juiTone: is chosen by name in the screen, never taken from the data. Possible: quiet, accent, success, warning, error."},
    {"{\"@path\":\"why\"},\"variant\":\"caption\"", "{\"@path\":\"why\"},\"juiTone\":\"red\"", "part alert_why, juiTone: is chosen by name"},
    {"{\"@path\":\"why\"},\"variant\":\"caption\"", "{\"@path\":\"why\"},\"juiStrong\":false",
     "part alert_why, juiStrong: is written true in the screen, or left out."},
    {"{\"@path\":\"why\"},\"variant\":\"caption\"", "{\"@path\":\"why\"},\"juiStrong\":{\"@path\":\"kind\"}",
     "part alert_why, juiStrong: is written true in the screen, or left out."},
    {"{\"@path\":\"why\"},\"variant\":\"caption\"", "{\"@path\":\"why\"},\"juiTone\":\"quiet\",\"juiStrong\":true", ""},
    {"{\"@path\":\"why\"},\"variant\":\"caption\"", "{\"@path\":\"why\"},\"juiSize\":\"figure\"", ""},
    {"{\"@path\":\"why\"},\"variant\":\"caption\"", "{\"@path\":\"why\"},\"juiSize\":\"huge\"", "part alert_why, juiSize: is chosen by name"},
    {"\"name\":\"warning\"", "\"name\":\"warning\",\"juiTone\":\"warning\"", ""},
    {"\"name\":\"warning\"", "\"name\":\"warning\",\"juiStrong\":true", "part alert_i, juiStrong: is not known here."},
    {"\"name\":\"warning\"", "\"name\":\"warning\",\"juiSize\":\"figure\"", "part alert_i, juiSize: is not known here."},
    {"\"fit\":\"contain\",", "", "part post_image: needs \"fit\". Possible: contain, cover."},
    {"\"fit\":\"contain\"", "\"fit\":\"fill\"", "part post_image, fit: is chosen by name in the screen"},
    {"\"description\":{\"@path\":\"picture_words\"},", "", "part post_image: needs \"description\"."},
    {"\"description\":{\"@path\":\"picture_words\"}", "\"description\":{\"@path\":\"picture\"}",
     "part post_image, description: the address of a picture is not shown as text."},
    {"{\"@path\":\"what\"},\"weight\":1", "{\"@path\":\"what\"},\"weight\":10", "part alert_what, weight: must be a whole number from 1 to 9.\n"},
    {"{\"@path\":\"what\"},\"weight\":1", "{\"@path\":\"what\"},\"weight\":0", "part alert_what, weight: must be a whole number from 1 to 9.\n"},
    {"{\"@path\":\"what\"},\"weight\":1", "{\"@path\":\"what\"},\"weight\":{\"@path\":\"alert\"}",
    "part alert_what, weight: must be a whole number from 1 to 9.\n"},
    {"{\"@path\":\"what\"},\"weight\":1", "{\"@path\":\"what\",\"else\":1}", "part alert_what, text: \"else\" is not known. Possible: @path."},
    {"{\"@path\":\"what\"},\"weight\":1", "{\"@path\":7}", "part alert_what, text: needs a path as text."},
    {"{\"@path\":\"what\"},\"weight\":1", "7", "part alert_what, text: must be text, "},
    {"{\"@path\":\"what\"},\"weight\":1", "{\"@path\":\"steps\"}", "part alert_what, text: is given a list, not a value."},
    {"{\"@path\":\"what\"},\"weight\":1", "{\"@path\":\"/alerts/none\"}",
     "part alert_what, text: \"/alerts/none\" starts at the top, but this part stands inside a list. Columns of its row: alert, kind, "},
    {"{\"id\":\"alert\",\"component\":\"Card\"", "{\"id\":\"alert\",\"component\":\"Card\",\"@catalogId\":\"x\"", "part alert: takes no \"@catalogId\"."},
    {"\"title\":\"Needs you\",\"children\":[]", "\"title\":\"Needs you\",\"children\":[],\"@catalogId2\":1",
     "part alerts_head, @catalogId2: is not known here."},
    {"\"text\":{\"@path\":\"what\"},\"weight\":1", "\"text\":\"-\",\"@accessibility\":{\"hidden\":true},\"weight\":1", ""},
    {"\"text\":{\"@path\":\"what\"},\"weight\":1", "\"text\":{\"@path\":\"what\"},\"@accessibility\":{\"hidden\":true},\"weight\":1",
     "part alert_what, @accessibility: \"hidden\" is not known."},
    {"\"text\":{\"@path\":\"what\"},\"weight\":1", "\"text\":\"-\",\"@accessibility\":{\"hidden\":false},\"weight\":1",
     "part alert_what, @accessibility: \"hidden\" is not known."},
    {"\"@accessibility\":{\"label\"", "\"@accessibility\":{\"hidden\":true,\"label\"", "part post_look, @accessibility: \"hidden\" is not known."},
    {"\"@accessibility\":{\"label\"", "\"@accessibility\":{\"role\":\"alert\",\"label\"", "part post_look, @accessibility: \"role\" is not known."},
    {"\"@accessibility\":{\"label\":{\"@path\":\"words_long\"}}", "\"@accessibility\":{\"label\":\"call 0888 123 456\"}",
     "part post_look, @accessibility: holds digits that look like a telephone number."},
    {"\"@accessibility\":{\"label\":{\"@path\":\"words_long\"}}", "\"@accessibility\":{\"description\":{\"@path\":\"nobody\"}}",
     "part post_look, @accessibility: the row has no \"nobody\"."},
    {"{\"id\":\"alerts_head\",\"component\":\"Descriptions\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.table.v1\",",
     "{\"id\":\"alerts_head\",\"component\":\"Descriptions\",", "part alerts_head: needs \"@catalogId\": io.github.simplesoftwareorg.jui.table.v1\n"},
    {"{\"id\":\"alerts_head\",\"component\":\"Descriptions\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.table.v1\",",
     "{\"id\":\"alerts_head\",\"component\":\"Descriptions\",\"@catalogId\":\"other\",", "part alerts_head: needs \"@catalogId\": "},
    {"{\"@path\":\"what\"},\"weight\":1", "{\"@call\":\"formatString\",\"args\":{\"value\":\"${steps}\"}}",
     "part alert_what, text: is given a list, not a value."},
    {"\"path\":\"/alerts/rows\"", "\"path\":\"/alert/rows\"",
     "part alerts_list, children: there is no source \"alert\". Sources of this screen: alerts, waiting, shifts, nights."},
    {"\"path\":\"/alerts/rows\"", "\"path\":\"/alerts/all\"",
     "part alerts_list, children: there is no list \"all\". A source has the lists: rows, none, may."},
    {"\"path\":\"/alerts/rows\"", "\"path\":\"/alerts/rows/0\"", "part alerts_list, children: there is no list \"rows/0\"."},
    {"\"path\":\"/alerts/rows\"", "\"path\":\"rows\"", "part alerts_list, children: \"rows\" is a path inside a row, but this part is not inside a list."},
    {"\"path\":\"steps\"", "\"path\":\"why\"", "part alert_steps, children: needs the path of a list."},
    {"\"path\":\"steps\"", "\"path\":\"/alerts/rows\"", "part alert_steps, children: \"/alerts/rows\" starts at the top"},
    {"\"componentId\":\"alert_do\"", "\"componentId\":\"alert_gone\"", "part alert_steps, children: \"alert_gone\" is not a part of this screen."},
    {"\"child\":\"alert_b\"", "\"child\":[\"alert_b\"]", "part alert, child: \"\" is not a part of this screen."},
    {"[\"alerts_may\",\"waiting_may\",\"shifts\",\"nights\"]", "[\"alerts_may\",\"waiting_may\",\"shifts\"]", "part nights: stands nowhere."},
    {"\"context\":{\"post\":{\"@path\":\"post\"},", "\"context\":{", "part post_look, post: is missing in the context of the action."},
    {"\"context\":{\"post\":{\"@path\":\"post\"},", "\"context\":{\"who\":\"Ash\",",
     "part post_look, action: \"who\" is not known. Possible: post, content_hash."},
    {"{\"@path\":\"text\"},\"weight\":1},\n{\"id\":\"alerts_list\"", "{\"@path\":\"what\"},\"weight\":1},\n{\"id\":\"alerts_list\"",
     "part alerts_calm_t, text: the row has no \"what\". It has: text."},
    {"{\"id\":\"alerts_head\",\"component\":\"Descriptions\",",
     "{\"id\":\"alerts_head\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},"
     "{\"id\":\"spare\",\"component\":\"Descriptions\",",
     "part alerts_head, text: \"text\" is a path inside a row, but this part is not inside a list."},
};

static void t_settings_paths_and_places_are_closed(ctest_t *test) {
    refusals_each(test, refusals_today_base(), refusals_settings, sizeof refusals_settings / sizeof *refusals_settings);
}

static const char *refusals_titled(const char *words) {
    const char *title = screendoc_kit_joined("\"title\":\"", words, "\"");
    return screendoc_kit_reasons(screendoc_kit_edited(refusals_today(), (screendoc_kit_edit){.old = "\"title\":\"Waiting posts\"", .fresh = title}), "today");
}

static void t_addresses_are_not_written(ctest_t *test) {
    static const char *const addresses[] = {
        "open evil.example/club", "open EVIL.Example now", "x.com", "http://a", "WWW.x", "see a-b.info.", "shop.museum/x", "evil.bg",
        "name@evil.de", "write to ash@club", "evil.de", "evil.ru", "evil.co.uk", "evil.shop", "\320\272\320\273\321\203\320\261.com",
        "\320\272\320\273\321\203\320\261.\320\261\320\263", "\320\232\320\233\320\243\320\221.\320\221\320\223",
        "evil\343\200\202com", "evil\342\200\244com", "evil\357\274\216com", "evil.\357\275\203\357\275\217\357\275\215", "evil.\321\201\320\276m",
        "evil.com\360\237\216\211", "(evil.com)", "evil\314\201.com", "\303\251.com"};
    for (size_t index = 0; index < sizeof addresses / sizeof *addresses; index++) {
        CHECK(test, screendoc_kit_holds(refusals_titled(addresses[index]), "part waiting_head, title: holds a web or e-mail address."));
    }
}

static void t_telephone_numbers_are_not_written(ctest_t *test) {
    static const char *const calls[] = {
        "Your sign-in is over. Call +000 000 0101 and read out the code.", "call 0888 123 456", "0888-123-456", "(0888) 123/456",
        "00359888123456", "123 456 789", "+ 0001 01",
        "+359.888.123.456", "0888.123.456", "0888\302\240123\302\240456", "0888\342\200\221123\342\200\221456", "0888\342\200\223123\342\200\223456",
        "\357\274\220\357\274\230\357\274\230\357\274\230123456", "\331\240\331\250\331\250\331\250123456", "+359 31/12/2026", "100 200 300",
        "088/12/2026 55", "32/12/2026 22", "13/13/2026 22", "31/12/2126 22", "00/12/2026 22", "31/12/02026 2", "31/012/2026 2", "031/12/2026 2",
        "31/12/1026 22", "31/12 2026 22", "5531-12-2026 12345", "0\314\201888 123 456", "02-981-1234"};
    for (size_t index = 0; index < sizeof calls / sizeof *calls; index++) {
        CHECK(test, screendoc_kit_holds(refusals_titled(calls[index]), "part waiting_head, title: holds digits that look like a telephone number. "
            "A date is written 2026-12-31; prices go on lines of their own.\n"));
    }
}

static void t_dates_hours_and_prices_are_written(ctest_t *test) {
    static const char *const plain[] = {
        "Before 2027-01-08 22:00, 20 or 25", "On 2027-01-08 03-04 05",
        "Doors at 22.00", "e.g. this", "1.5 to 2.5", "Masks. Come in", "12345678", "more.information here",
        "+5", "a.b", "10-20-30-40-50-60",
        "31/12/2026 22:00", "01-01-2027 22:00", "01.01.2027 22:00", "12/31/2026 22:00", "24 31/12/2026 22:00", "22:00 31/12/2026", "2026-12-31 22:00",
        "22:00 2026-12-31", "2026-12-31", "10\\n15\\n20\\n25\\n30", "31/12/2026 - 01/01/2027", "DJ @ 22:00", "@ash",
        "\320\263\321\200. \320\241\320\276\321\204\320\270\321\217",
        "\320\235\320\276\321\211. \320\221\320\223", "and/or", "22.00 / 23.30", "DJ @ash", "club@ 22:00",
        "21000-20-30-40", "01.02.03.04.05", "0-1-2-3-4-5-6-7-8-9", "10-02-03-04-05-06",
        "+ 12 345", "20 / 30 / 40 / 50 / 60"};
    for (size_t index = 0; index < sizeof plain / sizeof *plain; index++) CHECK_EQ_STR(test, refusals_titled(plain[index]), "");
}

static void t_hidden_marks_are_refused_and_joined_emoji_pass(ctest_t *test) {
    static const char *const hidden[] = {
        "a\\u0080b", "a\\u00adb", "a\\u061cb", "a\\u180eb", "a\\u200bb", "a\\u200cb", "a\\u200db", "a\\u200eb", "a\\u202eb", "a\\u2062b", "a\\u2066b",
        "a\\ufeffb", "a\\ufff9b", "a\\u034fb", "a\\u115fb", "a\\u1160b", "a\\u3164b", "a\\uffa0b", "a\\u17b4b", "a\\ufe00b", "a\\ufe0eb", "a\\ufe0fb",
        "0888\\ufe0f123456", "\\u2764\\ufe0f\\ufe0f", "\\ufe0fa", "a\\udb40\\udd00b", "a\\ud834\\udd73b", "a\\u2800b", "a\\ue000b", "a\\uf8ffb", "a\\ufdd0b",
        "a\\ufffeb", "a\\uffffb", "a\\ud83f\\udfffb", "a\\udbff\\udffdb", "5\\u20e3", "a\\udb40\\udc41b", "a\\tb", "a\\u0000b", "a\\u007fb",
        "a\\ufe0f\\u200d\\ud83d\\udc69", "\\ud83d\\udc69\\u200d",
        "\\ud83d\\udc69\\u200da", "\\u200d\\ud83d\\udc69"};
    static const char *const joined[] = {
        "\\ud83d\\udc69\\u200d\\ud83d\\udcbb", "\\ud83c\\udff3\\ufe0f\\u200d\\ud83c\\udf08", "\\ud83d\\udc69\\ud83c\\udffd\\u200d\\ud83d\\ude80",
        "\\u2764\\ufe0f\\u200d\\ud83d\\udd25", "\\u2764\\ufe0f", "\\ufffd", "\\u20ac", "\\u0427\\u0430\\u043a\\u0430"};
    for (size_t index = 0; index < sizeof hidden / sizeof *hidden; index++) {
        CHECK(test, screendoc_kit_holds(refusals_titled(hidden[index]), "part waiting_head, title: holds hidden marks."));
    }
    for (size_t index = 0; index < sizeof joined / sizeof *joined; index++) CHECK_EQ_STR(test, refusals_titled(joined[index]), "");
}

static void t_empty_lines_and_long_texts_are_refused(ctest_t *test) {
    const char *gap = "part waiting_head, title: holds more than two empty lines in a row";
    CHECK_EQ_STR(test, refusals_titled("a\\n\\n\\nb"), "");
    CHECK(test, screendoc_kit_holds(refusals_titled("a\\n\\n\\n\\nb"), gap));
    CHECK(test, screendoc_kit_holds(refusals_titled("a\\n \\n\\u00a0\\n\\u3000\\nb"), gap));
    CHECK_EQ_STR(test, refusals_titled("1\\n2\\n3\\n4\\n5\\n6\\n7\\n8\\n9\\n10\\n11\\n12"), "");
    CHECK(test, screendoc_kit_holds(refusals_titled("1\\n2\\n3\\n4\\n5\\n6\\n7\\n8\\n9\\n10\\n11\\n12\\n13"), gap));
    CHECK(test, screendoc_kit_holds(refusals_titled(screendoc_kit_repeated("word ", 3277)), "text: all written words are more than 16384 bytes."));
}

static void t_a_press_takes_only_identities_switches_and_a_screen_s_name(ctest_t *test) {
    const char *source = "\"waiting\":{\"read\":\"desk.waiting\"}";
    const char *list = "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/waiting/rows\",\"componentId\":\"go\"}},"
                       "{\"id\":\"say\",\"component\":\"Text\",\"text\":\"Go\"},"
                       "{\"id\":\"go\",\"component\":\"Button\",\"child\":\"say\",\"action\":{\"event\":";
    const char *words = "{\"name\":\"desk.tell\",\"context\":{\"title\":{\"@path\":\"title\"},\"pictures\":{\"@path\":\"pictures\"}}}}}";
    const char *said = screendoc_kit_reasons(screendoc_kit_small(source, screendoc_kit_joined(list, words, "")), "today");
    CHECK_EQ_STR(test, said, "part go, title: must be the column \"title\" of the row, no other.\n"
                             "part go, pictures: must be the column \"pictures\" of the row, no other.\n");
    static const char *const screens[] = {"{\"@path\":\"title\"}", "\"Week\"", "\"\"", "7", "\"_ask\"", "\"../keys\""};
    for (size_t index = 0; index < sizeof screens / sizeof *screens; index++) {
        const char *open = screendoc_kit_joined("{\"name\":\"screens.open\",\"context\":{\"screen\":", screens[index], "}}}}");
        said = screendoc_kit_reasons(screendoc_kit_small(source, screendoc_kit_joined(list, open, "")), "today");
        CHECK_EQ_STR(test, said, "part go, screen: must be the name of a screen, like week.\n");
    }
}

static const char refusals_go[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/waiting/rows\",\"componentId\":\"go\"}},{\"id\":\"go\",\"component\":\"Button\","
    "\"child\":\"in\",\"action\":{\"event\":{";
static const char refusals_approve[] =
    "\"name\":\"desk.approve\",\"context\":{\"post\":{\"@path\":\"post\"},\"content_hash\":{\"@path\":\"content_hash\"}}}}},";
static const char refusals_open[] = "\"name\":\"screens.open\",\"context\":{\"screen\":\"week\"}}}},";

static const char *refusals_button(const char *action, const char *inside) {
    const char *parts = screendoc_kit_joined(refusals_go, action, inside);
    return screendoc_kit_reasons(screendoc_kit_small("\"waiting\":{\"read\":\"desk.waiting\"}", parts), "today");
}

static void t_a_button_says_something_and_holds_no_other_button(ctest_t *test) {
    static const char *const silent[] = {
        "{\"id\":\"in\",\"component\":\"Divider\"}", "{\"id\":\"in\",\"component\":\"Text\",\"text\":\"\"}",
        "{\"id\":\"in\",\"component\":\"Text\",\"text\":\" \\u00a0\\n\\u3000\"}", "{\"id\":\"in\",\"component\":\"Column\",\"children\":[]}",
        "{\"id\":\"in\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"  \"}}}"};
    static const char row[] =
        "{\"id\":\"in\",\"component\":\"Row\",\"children\":[\"line\",\"mark\"]},{\"id\":\"line\",\"component\":\"Divider\"},"
        "{\"id\":\"mark\",\"component\":\"Icon\",\"name\":\"edit\"}";
    static const char *const saying[] = {
        row,
        "{\"id\":\"in\",\"component\":\"Icon\",\"name\":\"edit\"}", "{\"id\":\"in\",\"component\":\"Text\",\"text\":\" x\"}",
        "{\"id\":\"in\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}",
        "{\"id\":\"in\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\" ${title}\"}}}",
        "{\"id\":\"in\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\" Go\"}}}"};
    for (size_t index = 0; index < sizeof silent / sizeof *silent; index++) {
        CHECK_EQ_STR(test, refusals_button(refusals_open, silent[index]), "part go: is a button without words. Put a Text or an Icon into it.\n");
    }
    for (size_t index = 0; index < sizeof saying / sizeof *saying; index++) CHECK_EQ_STR(test, refusals_button(refusals_open, saying[index]), "");
    const char *nested = "{\"id\":\"in\",\"component\":\"Column\",\"children\":[\"say\",\"deep\"]},{\"id\":\"say\",\"component\":\"Text\",\"text\":\"Out\"},"
                         "{\"id\":\"deep\",\"component\":\"Button\",\"child\":\"word\",\"action\":{\"event\":{\"name\":\"screens.open\","
                         "\"context\":{\"screen\":\"week\"}}}},{\"id\":\"word\",\"component\":\"Text\",\"text\":\"In\"}";
    CHECK_EQ_STR(test, refusals_button(refusals_open, nested), "part deep: stands inside the button \"go\". A button holds no other button.\n");
    CHECK_EQ_STR(test, refusals_button(refusals_approve, silent[0]), "part go: is a button without words. Put a Text or an Icon into it.\n");
}

static void t_a_button_that_approves_says_so_beside_other_words(ctest_t *test) {
    const char *missing = "part go: needs a Text of its own that says only \"Approve\", because the button does that. Other words can stand beside it.\n";
    static const char deeper[] =
        "{\"id\":\"in\",\"component\":\"Column\",\"children\":{\"path\":\"look\",\"componentId\":\"say\"}},"
        "{\"id\":\"say\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"words\"}}";
    static const char *const other[] = {
        deeper,
        "{\"id\":\"in\",\"component\":\"Text\",\"text\":\"Read more\"}", "{\"id\":\"in\",\"component\":\"Text\",\"text\":\"Do not Approve\"}",
        "{\"id\":\"in\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}",
        "{\"id\":\"in\",\"component\":\"Icon\",\"name\":\"edit\"}"};
    for (size_t index = 0; index < sizeof other / sizeof *other; index++) {
        CHECK_EQ_STR(test, refusals_button(refusals_approve, other[index]), missing);
    }
    CHECK_EQ_STR(test, refusals_button(refusals_approve, "{\"id\":\"in\",\"component\":\"Text\",\"text\":\"Approve\"}"), "");
    CHECK_EQ_STR(test, refusals_button(refusals_approve, "{\"id\":\"in\",\"component\":\"Column\",\"children\":[\"say\",\"word\"]},"
        "{\"id\":\"say\",\"component\":\"Text\",\"text\":\"Read more\"},{\"id\":\"word\",\"component\":\"Text\",\"text\":\"Approve\"}"), "");
}

static void t_words_of_another_button_do_not_help(ctest_t *test) {
    const char *pair = "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/waiting/rows\",\"componentId\":\"pair\"}},"
                       "{\"id\":\"pair\",\"component\":\"Column\",\"children\":[\"word\",\"go\",\"other\"]},"
                       "{\"id\":\"word\",\"component\":\"Text\",\"text\":\"Withdraw\"},"
                       "{\"id\":\"go\",\"component\":\"Button\",\"child\":\"in\",\"action\":{\"event\":{\"name\":\"desk.withdraw\",\"context\":"
                       "{\"post\":{\"@path\":\"post\"},\"content_hash\":{\"@path\":\"content_hash\"}}}}},"
                       "{\"id\":\"other\",\"component\":\"Button\",\"child\":\"said\",\"action\":{\"event\":{\"name\":\"desk.withdraw\",\"context\":"
                       "{\"post\":{\"@path\":\"post\"},\"content_hash\":{\"@path\":\"content_hash\"}}}}},"
                       "{\"id\":\"said\",\"component\":\"Text\",\"text\":\"Withdraw\"},";
    const char *source = "\"waiting\":{\"read\":\"desk.waiting\"}";
    const char *plain = screendoc_kit_joined(pair, "{\"id\":\"in\",\"component\":\"Text\",\"text\":\"Read more\"}", "");
    const char *silent = screendoc_kit_joined(pair, "{\"id\":\"in\",\"component\":\"Divider\"}", "");
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_small(source, plain), "today"),
                 "part go: needs a Text of its own that says only \"Withdraw\", because the button does that. Other words can stand beside it.\n");
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_small(source, silent), "today"),
                 "part go: is a button without words. Put a Text or an Icon into it.\n");
}

static const char *refusals_open_in(const char *read, const char *list, const char *inner) {
    const char *source = screendoc_kit_joined("\"one\":{\"read\":\"", read, "\"}");
    const char *root = screendoc_kit_joined("{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/one/", list,
                                            "\",\"componentId\":\"box\"}},");
    const char *box = screendoc_kit_joined("{\"id\":\"box\",\"component\":\"Column\",\"children\":", inner, "},");
    const char *week = "{\"id\":\"say\",\"component\":\"Text\",\"text\":\"Week\"},{\"id\":\"go\",\"component\":\"Button\",\"child\":\"say\","
                       "\"action\":{\"event\":{\"name\":\"screens.open\",\"context\":{\"screen\":\"week\"}}}}";
    return screendoc_kit_reasons(screendoc_kit_small(source, screendoc_kit_joined(root, box, week)), "today");
}

static void t_a_button_stands_only_in_rows_that_have_an_id(ctest_t *test) {
    const char *refused = "part go: is a button in rows without an \"id\", so a press could reach the row beside it. Each of these rows, and each row "
                          "around them, needs a column \"id\" from its read. Until then put the button outside the list.\n";
    const char *steps = "{\"path\":\"steps\",\"componentId\":\"go\"}";
    const char *posts = "{\"path\":\"posts\",\"componentId\":\"go\"}";
    const char *needs = "{\"path\":\"needs\",\"componentId\":\"go\"}";
    CHECK_EQ_STR(test, refusals_open_in("desk.week", "rows", "[\"go\"]"), refused);
    CHECK_EQ_STR(test, refusals_open_in("desk.week", "rows", posts), refused);
    CHECK_EQ_STR(test, refusals_open_in("desk.waiting", "rows", needs), refused);
    CHECK_EQ_STR(test, refusals_open_in("desk.waiting", "rows", "[\"go\"]"), "");
    CHECK_EQ_STR(test, refusals_open_in("desk.alerts", "rows", steps), "");
    CHECK_EQ_STR(test, refusals_open_in("desk.week", "none", "[\"go\"]"), "");
    CHECK_EQ_STR(test, refusals_open_in("desk.week", "may", "[\"go\"]"), "");
}

static void t_a_formatted_text_holds_only_columns_of_its_row(ctest_t *test) {
    static const refusals_case cases[] = {
        {"${day_words}, ${time_words}", "${/nights/rows}, ${time_words}", "\"/nights/rows\" starts at the top"},
        {"${day_words}, ${time_words}", "${now()}, ${time_words}", "there is no function \"now\". Possible: formatString"},
        {"${day_words}, ${time_words}", "${day_words, x", "between ${ and } the writing breaks off before"},
        {"${day_words}, ${time_words}", "\\\\${day_words}", "between ${ and } stands a path or a function"},
        {"${day_words}, ${time_words}", "${}", "between ${ and } stands a path or a function"},
        {"${day_words}, ${time_words}", "${", "between ${ and } the writing breaks off before"},
        {"${day_words}, ${time_words}", "${nobody}", "the row has no \"nobody\". It has: title, day_words, time_words, position."},
        {"${day_words}, ${time_words}", "www.x ${title}", "part shift_when, text: holds a web or e-mail address."},
        {"${day_words}, ${time_words}", "${title}.com", "part shift_when, text: holds a web or e-mail address."},
        {"\"@call\":\"formatString\"", "\"@call\":\"openUrl\"", "part shift_when, text: there is no function \"openUrl\". Possible: formatString"},
        {"{\"@call\":\"formatString\",\"args\":{\"value\"", "{\"@call\":\"formatString\",\"args\":{\"more\":1,\"value\"",
         "part shift_when, text: \"more\" is not known."},
        {"\"args\":{\"value\":\"${day_words}, ${time_words}, ${position}\"}", "\"args\":{\"value\":null}",
         "part shift_when, text: the function formatString needs args.value as text."},
    };
    refusals_each(test, refusals_today_base(), cases, sizeof cases / sizeof *cases);
}

static void t_what_a_document_says_comes_back_only_in_plain_letters(ctest_t *test) {
    screendoc_kit_edit marked = {"\"icon\":\"home\"", "\"icon\":\"a\\u202e\\n\\\"b\\u0436\""};
    const char *said = screendoc_kit_reasons(screendoc_kit_edited(refusals_today(), marked), "today");
    CHECK(test, screendoc_kit_holds(said, "icon: there is no icon \"a???\?'b?\?\".\n"));
}

static const refusals_case refusals_checks[] = {
    {"\"@checks\":[]", "\"@checks\":[{\"condition\":{\"@path\":\"enabled\"},\"message\":\"It is off.\"}]",
     ""},
    {"\"@checks\":[]", "\"@checks\":true",
     "part channel_switch, @checks: is a list of one check: a condition from the data and a written message."},
    {"\"@checks\":[]", "\"@checks\":[]",
     "part channel_switch, @checks: is a list of one check: a condition from the data and a written message."},
    {"\"@checks\":[]", "\"@checks\":[{\"condition\":{\"@path\":\"enabled\"}}]",
     "part channel_switch, @checks: is a list of one check: a condition from the data and a written message."},
    {"\"@checks\":[]", "\"@checks\":[{\"condition\":{\"@path\":\"enabled\"},\"message\":{\"@path\":\"words\"}}]",
     "part channel_switch, @checks: is a list of one check: a condition from the data and a written message."},
    {"\"@checks\":[]", "\"@checks\":[{\"condition\":{\"@path\":\"enabled\"},\"message\":\"a\"},{\"condition\":{\"@path\":\"enabled\"},\"message\":\"a\"}]",
     "part channel_switch, @checks: is a list of one check: a condition from the data and a written message."},
    {"\"@checks\":[]", "\"@checks\":[{\"condition\":{\"@path\":\"words\"},\"message\":\"It is off.\"}]",
     "part channel_switch, @checks: its condition must be a switch of the row."},
    {"\"@checks\":[]", "\"@checks\":[{\"condition\":false,\"message\":\"It is off.\"}]",
     "part channel_switch, @checks: its condition must be a switch of the row."},
    {"\"@checks\":[]", "\"@checks\":[{\"condition\":{\"@path\":\"enabled\",\"else\":1},\"message\":\"It is off.\"}]",
     "part channel_switch, @checks: its condition must be a switch of the row."},
    {"\"@checks\":[]", "\"@checks\":[{\"condition\":{\"@path\":\"nobody\"},\"message\":\"It is off.\"}]",
     "part channel_switch, @checks: the row has no \"nobody\"."},
    {"\"@checks\":[]", "\"@checks\":[{\"condition\":{\"@path\":\"enabled\"},\"message\":\"See evil.example\"}]",
     "part channel_switch, @checks: holds a web or e-mail address."},
    {"\"@checks\":[]", "\"@checks\":[{\"condition\":{\"@path\":\"enabled\"},\"message\":\"a\",\"code\":1}]",
     "part channel_switch, @checks: \"code\" is not known."},
};

static void t_a_button_is_put_out_of_use_only_by_a_switch_of_its_row(ctest_t *test) {
    static char edited[REFUSALS_CHECKED_BYTES];
    screendoc_kit_edit put = {"\"child\":\"channel_switch_t\"", "\"child\":\"channel_switch_t\",\"@checks\":[]"};
    const char *with = screendoc_kit_edited((const char *)channels_json, put);
    CHECK(test, strlen(with) < sizeof edited);
    (void)snprintf(edited, sizeof edited, "%s", with);
    refusals_each(test, (refusals_base){edited, "channels"}, refusals_checks, sizeof refusals_checks / sizeof *refusals_checks);
    screendoc_kit_edit text = {"\"id\":\"channel_switch_t\"", "\"id\":\"channel_switch_t\",\"@checks\":[]"};
    CHECK(test, screendoc_kit_holds(screendoc_kit_reasons(screendoc_kit_edited((const char *)channels_json, text), "channels"),
                                    "part channel_switch_t, @checks: is not known here."));
}

CTEST_SUITE("screendoc_refusals", {"a_button_is_put_out_of_use_only_by_a_switch_of_its_row", t_a_button_is_put_out_of_use_only_by_a_switch_of_its_row},
            {"wrong_values_are_refused_at_every_level", t_wrong_values_are_refused_at_every_level},
            {"arguments_stay_inside_the_limits_of_the_read", t_arguments_stay_inside_the_limits_of_the_read},
            {"settings_paths_and_places_are_closed", t_settings_paths_and_places_are_closed},
            {"addresses_are_not_written", t_addresses_are_not_written},
            {"telephone_numbers_are_not_written", t_telephone_numbers_are_not_written},
            {"dates_hours_and_prices_are_written", t_dates_hours_and_prices_are_written},
            {"hidden_marks_are_refused_and_joined_emoji_pass", t_hidden_marks_are_refused_and_joined_emoji_pass},
            {"empty_lines_and_long_texts_are_refused", t_empty_lines_and_long_texts_are_refused},
            {"a_formatted_text_holds_only_columns_of_its_row", t_a_formatted_text_holds_only_columns_of_its_row},
            {"a_press_takes_only_identities_switches_and_a_screen_s_name", t_a_press_takes_only_identities_switches_and_a_screen_s_name},
            {"a_button_says_something_and_holds_no_other_button", t_a_button_says_something_and_holds_no_other_button},
            {"a_button_that_approves_says_so_beside_other_words", t_a_button_that_approves_says_so_beside_other_words},
            {"a_button_stands_only_in_rows_that_have_an_id", t_a_button_stands_only_in_rows_that_have_an_id},
            {"words_of_another_button_do_not_help", t_words_of_another_button_do_not_help},
            {"what_a_document_says_comes_back_only_in_plain_letters", t_what_a_document_says_comes_back_only_in_plain_letters})

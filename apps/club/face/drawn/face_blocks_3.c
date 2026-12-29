#include "apps/club/face/drawn/face_blocks.h"

#include <stddef.h>

#include "apps/club/face/looks.h"

static const char face_block_night_left_document[] =
    "{\"surfaceId\":\"night_left\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metada"
    "ta\":{\"extensions\":{\"simple_screen\":{\"title\":\"What is left\",\"icon\":\"info\",\"sources\":{\"costs\":{\"read\":"
    "\"money.night_costs\",\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"comp"
    "onent\":\"Column\",\"children\":{\"path\":\"/costs/rows\",\"componentId\":\"a\"}},{\"id\":\"a\",\"component\":\"Column\""
    ",\"children\":[\"card\",\"q\"]},{\"id\":\"card\",\"component\":\"Card\",\"child\":\"inside\"},{\"id\":\"inside\",\"compo"
    "nent\":\"Column\",\"children\":[\"good\",\"b\",\"e\",\"g\",\"k\",\"n\"]},{\"id\":\"good\",\"component\":\"Column\",\"chi"
    "ldren\":{\"path\":\"good\",\"componentId\":\"goodrow\"}},{\"id\":\"goodrow\",\"component\":\"Column\",\"children\":[\"go"
    "odsum\",\"goodwords\"]},{\"id\":\"goodsum\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiSize\":\"figure\",\"juiTone"
    "\":\"success\",\"text\":{\"@path\":\"amount\"}},{\"id\":\"goodwords\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiT"
    "one\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"b\",\"component\":\"Column\",\"children\":{\"path\":\"lead\",\""
    "componentId\":\"c\"}},{\"id\":\"c\",\"component\":\"Column\",\"children\":[\"d\",\"f\"]},{\"id\":\"d\",\"component\":\"T"
    "ext\",\"juiVerbatim\":true,\"juiSize\":\"figure\",\"text\":{\"@path\":\"amount\"}},{\"id\":\"f\",\"component\":\"Text\","
    "\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"e\",\"component\":\"Column\",\"child"
    "ren\":{\"path\":\"wait\",\"componentId\":\"h\"}},{\"id\":\"h\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":"
    "\"warning\",\"text\":{\"@path\":\"text\"}},{\"id\":\"g\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path"
    "\":\"rows\",\"componentId\":\"i\"}},{\"id\":\"i\",\"component\":\"Row\",\"justify\":\"spaceBetween\",\"align\":\"center"
    "\",\"children\":[\"j\",\"l\"]},{\"id\":\"j\",\"component\":\"Column\",\"weight\":1,\"children\":[\"m\",\"o\"]},{\"id\":"
    "\"m\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}},{\"id\":\"o\",\"component\":\"Text\",\""
    "juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"about\"}},{\"id\":\"l\",\"component\":\"Text\",\"juiVerba"
    "tim\":true,\"text\":{\"@path\":\"amount\"}},{\"id\":\"k\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path"
    "\":\"last\",\"componentId\":\"p\"}},{\"id\":\"p\",\"component\":\"Row\",\"justify\":\"spaceBetween\",\"align\":\"center"
    "\",\"children\":[\"r\",\"s\"]},{\"id\":\"r\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"juiStrong\":true"
    ",\"text\":{\"@path\":\"name\"}},{\"id\":\"s\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"text\":{"
    "\"@path\":\"amount\"}},{\"id\":\"n\",\"component\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":\"t\"}},{"
    "\"id\":\"t\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\""
    "q\",\"component\":\"Column\",\"children\":{\"path\":\"missing\",\"componentId\":\"gapcard\"}},{\"id\":\"gapcard\",\"comp"
    "onent\":\"Card\",\"child\":\"u\"},{\"id\":\"u\",\"component\":\"Column\",\"children\":[\"v\",\"w\"]},{\"id\":\"v\",\"com"
    "ponent\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"juiTone\":\"warning\",\"text\":{\"@path\":\"head\"}},{\"id\""
    ":\"w\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"gaps\",\"componentId\":\"x\"}},{\"id\":\"x\","
    "\"component\":\"Row\",\"justify\":\"spaceBetween\",\"align\":\"center\",\"children\":[\"y\",\"z\"]},{\"id\":\"y\",\"comp"
    "onent\":\"Column\",\"weight\":1,\"children\":[\"ya\",\"yb\"]},{\"id\":\"ya\",\"component\":\"Text\",\"juiVerbatim\":true"
    ",\"text\":{\"@path\":\"name\"}},{\"id\":\"yb\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text"
    "\":{\"@path\":\"about\"}},{\"id\":\"z\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"warning\",\"text\":{\""
    "@path\":\"why\"}}]}";
static const face_source face_block_night_left_sources[] = {
    {.name = "costs", .look = &club_look_money_night_costs},
};

static const char face_block_night_tips_document[] =
    "{\"surfaceId\":\"night_tips\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metada"
    "ta\":{\"extensions\":{\"simple_screen\":{\"title\":\"Tips, for the staff\",\"icon\":\"info\",\"sources\":{\"money\":{\"r"
    "ead\":\"money.night_tips\",\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1}}}}},\"components\":[{\"id\":\"root\","
    "\"component\":\"Column\",\"children\":{\"path\":\"/money/rows\",\"componentId\":\"a\"}},{\"id\":\"a\",\"component\":\"Co"
    "lumn\",\"children\":[\"b\",\"f\"]},{\"id\":\"b\",\"component\":\"Column\",\"juiRows\":true,\"children\":{\"path\":\"tips"
    "\",\"componentId\":\"c\"}},{\"id\":\"c\",\"component\":\"Row\",\"justify\":\"spaceBetween\",\"align\":\"center\",\"child"
    "ren\":[\"d\",\"e\"]},{\"id\":\"d\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"name\""
    "}},{\"id\":\"e\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"amount\"}},{\"id\":\"f\",\"component"
    "\":\"Column\",\"children\":{\"path\":\"notes\",\"componentId\":\"g\"}},{\"id\":\"g\",\"component\":\"Text\",\"juiVerbati"
    "m\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}}]}";
static const face_source face_block_night_tips_sources[] = {
    {.name = "money", .look = &club_look_money_night_tips},
};

static const char face_block_month_below_document[] =
    "{\"surfaceId\":\"month_below\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metad"
    "ata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Not in the result\",\"icon\":\"info\",\"sources\":{\"money\":{\"re"
    "ad\":\"money.month\",\"args\":{\"month\":{\"param\":\"month\"},\"card\":2},\"rows\":1}}}}},\"components\":[{\"id\":\"roo"
    "t\",\"component\":\"Column\",\"children\":{\"path\":\"/money/rows\",\"componentId\":\"card\"}},{\"id\":\"card\",\"compon"
    "ent\":\"Card\",\"child\":\"all\",\"@accessibility\":{\"label\":\"Not in the result\"}},{\"id\":\"all\",\"component\":\"C"
    "olumn\",\"children\":[\"title\",\"rows\"]},{\"id\":\"title\",\"component\":\"Text\",\"text\":\"### Not in the result\"},"
    "{\"id\":\"rows\",\"component\":\"Column\",\"children\":[\"below\",\"more\",\"tips\"],\"juiRows\":true},{\"id\":\"below\""
    ",\"component\":\"Column\",\"children\":{\"path\":\"below\",\"componentId\":\"line\"},\"juiRows\":true},{\"id\":\"more\","
    "\"component\":\"Column\",\"children\":{\"path\":\"more_below\",\"componentId\":\"rest\"},\"juiRows\":true},{\"id\":\"lin"
    "e\",\"component\":\"Row\",\"children\":[\"line_words\",\"line_amount\"]},{\"id\":\"line_words\",\"component\":\"Column\""
    ",\"children\":[\"line_name\",\"line_how\"],\"weight\":1},{\"id\":\"line_name\",\"component\":\"Text\",\"juiVerbatim\":tr"
    "ue,\"text\":{\"@call\":\"juiKnown\",\"args\":{\"value\":{\"@path\":\"name\"},\"otherwise\":\"A cost without a name\"}}},"
    "{\"id\":\"line_how\",\"component\":\"Text\",\"text\":\"an investment\",\"juiTone\":\"quiet\"},{\"id\":\"line_amount\",\""
    "component\":\"Column\",\"children\":[\"line_known\",\"line_unknown\"]},{\"id\":\"line_known\",\"component\":\"Column\","
    "\"juiShown\":{\"@call\":\"required\",\"args\":{\"value\":{\"@path\":\"cents\"}}},\"children\":[\"line_known_t\"]},{\"id"
    "\":\"line_known_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\""
    ":\"${formatMinorUnits(value: cents, currency: 'EUR')}\"}}},{\"id\":\"line_unknown\",\"component\":\"Column\",\"juiShown"
    "\":{\"@call\":\"not\",\"args\":{\"value\":{\"@call\":\"required\",\"args\":{\"value\":{\"@path\":\"cents\"}}}}},\"childr"
    "en\":[\"line_unknown_t\"]},{\"id\":\"line_unknown_t\",\"component\":\"Text\",\"text\":\"not known yet\",\"juiTone\":\"wa"
    "rning\"},{\"id\":\"rest\",\"component\":\"Row\",\"children\":[\"rest_words\",\"rest_amount\"]},{\"id\":\"rest_words\",\""
    "component\":\"Column\",\"children\":[\"rest_name\",\"rest_how\"],\"weight\":1},{\"id\":\"rest_name\",\"component\":\"Tex"
    "t\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${formatNumber(value: lines_count)} "
    "${pluralize(value: lines_count, one: 'more investment', other: 'more investments')}\"}}},{\"id\":\"rest_how\",\"componen"
    "t\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${juiChoose(if: juiGreater("
    "a: unknown_count, b: 0), then: formatNumber(value: unknown_count), else: '')}${juiChoose(if: juiGreater(a: unknown_count"
    ", b: 0), then: pluralize(value: unknown_count, one: ' of them is not known yet', other: ' of them are not known yet'), e"
    "lse: 'the smaller ones')}\"}},\"juiTone\":\"quiet\"},{\"id\":\"rest_amount\",\"component\":\"Text\",\"juiVerbatim\":true"
    ",\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${juiKnown(value: formatMinorUnits(value: cents, currency: '"
    "EUR'), otherwise: 'more than can be counted')}\"}}},{\"id\":\"tips\",\"component\":\"Column\",\"juiShown\":{\"@call\":\""
    "or\",\"args\":{\"values\":[{\"@call\":\"juiLess\",\"args\":{\"a\":{\"@path\":\"tips_cents\"},\"b\":0}},{\"@call\":\"juiG"
    "reater\",\"args\":{\"a\":{\"@path\":\"tips_cents\"},\"b\":0}}]}},\"children\":[\"tips_row\"],\"juiRows\":true},{\"id\":"
    "\"tips_row\",\"component\":\"Row\",\"children\":[\"tips_words\",\"tips_amount\"]},{\"id\":\"tips_words\",\"component\":"
    "\"Column\",\"children\":[\"tips_name\",\"tips_how\"],\"weight\":1},{\"id\":\"tips_name\",\"component\":\"Text\",\"text\""
    ":\"Tips\"},{\"id\":\"tips_how\",\"component\":\"Text\",\"text\":\"for the staff\",\"juiTone\":\"quiet\"},{\"id\":\"tips_"
    "amount\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${format"
    "MinorUnits(value: tips_cents, currency: 'EUR')}\"}}}]}";
static const face_source face_block_month_below_sources[] = {
    {.name = "money", .look = &club_look_money_month},
};

const screenblock_drawn face_blocks_3[FACE_BLOCKS_3] = {
    {.name = "night_left", .document = face_block_night_left_document, .sources = face_block_night_left_sources, .number = 45, .source_count = 1},
    {.name = "night_tips", .document = face_block_night_tips_document, .sources = face_block_night_tips_sources, .number = 46, .source_count = 1},
    {.name = "month_below", .document = face_block_month_below_document, .sources = face_block_month_below_sources, .number = 47, .source_count = 1},
};

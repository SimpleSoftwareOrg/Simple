#include "apps/club/face/drawn/face_blocks.h"

#include <stddef.h>

#include "apps/club/face/looks.h"

static const char face_block_keys_wrong_document[] =
    "{\"surfaceId\":\"keys_wrong\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metada"
    "ta\":{\"extensions\":{\"simple_screen\":{\"title\":\"Keys for posting\",\"icon\":\"info\",\"sources\":{\"keys\":{\"read"
    "\":\"posting.key_store\",\"args\":{\"show\":0},\"rows\":1}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\""
    ",\"children\":{\"path\":\"/keys/rows\",\"componentId\":\"card\"}},{\"id\":\"card\",\"component\":\"Card\",\"juiTone\":\""
    "warning\",\"child\":\"all\"},{\"id\":\"all\",\"component\":\"Column\",\"children\":[\"title\",\"text\",\"un\",\"add_1\","
    "\"add_2\",\"add_3\",\"rows\"]},{\"id\":\"title\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiStrong\":true,\"juiSiz"
    "e\":\"title\",\"juiTone\":\"warning\",\"text\":{\"@path\":\"title\"}},{\"id\":\"text\",\"component\":\"Text\",\"juiVerba"
    "tim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"text\"}},{\"id\":\"un\",\"component\":\"Column\",\"children\":{\""
    "path\":\"unlock\",\"componentId\":\"un_b\"}},{\"id\":\"un_b\",\"component\":\"Button\",\"variant\":\"primary\",\"child\""
    ":\"un_t\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:unlock\"}}}},{\"id\":\"un_t\",\"component\""
    ":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"label\"}},{\"id\":\"add_1\",\"component\":\"Column\",\"children\":{"
    "\"path\":\"add_1\",\"componentId\":\"add_1_b\"}},{\"id\":\"add_1_b\",\"component\":\"Button\",\"variant\":\"primary\",\""
    "child\":\"add_1_t\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:key_1\"}}}},{\"id\":\"add_1_t\","
    "\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"label\"}},{\"id\":\"add_2\",\"component\":\"Column\","
    "\"children\":{\"path\":\"add_2\",\"componentId\":\"add_2_b\"}},{\"id\":\"add_2_b\",\"component\":\"Button\",\"variant\":"
    "\"primary\",\"child\":\"add_2_t\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:key_2\"}}}},{\"id\""
    ":\"add_2_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"label\"}},{\"id\":\"add_3\",\"component\""
    ":\"Column\",\"children\":{\"path\":\"add_3\",\"componentId\":\"add_3_b\"}},{\"id\":\"add_3_b\",\"component\":\"Button\","
    "\"variant\":\"primary\",\"child\":\"add_3_t\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:key_3\""
    "}}}},{\"id\":\"add_3_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"label\"}},{\"id\":\"rows\",\""
    "component\":\"Column\",\"juiRows\":true,\"children\":[\"k2\",\"k3\",\"k1\",\"bare\"]},{\"id\":\"k2\",\"component\":\"Col"
    "umn\",\"children\":{\"path\":\"key_2\",\"componentId\":\"b2\"}},{\"id\":\"b2\",\"component\":\"Button\",\"variant\":\"bo"
    "rderless\",\"child\":\"r2\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:key_2\"}}}},{\"id\":\"r2"
    "\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"n2\",\"w2\",\"y2\"]},{\"id\":\"n2\",\"component\":\"Text\""
    ",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"name\"}},{\"id\":\"w2\",\"component\":\"Text\",\"juiVerbatim\":"
    "true,\"juiTone\":\"warning\",\"text\":{\"@path\":\"wants\"}},{\"id\":\"y2\",\"component\":\"Text\",\"juiVerbatim\":true,"
    "\"juiTone\":\"quiet\",\"text\":{\"@path\":\"way\"}},{\"id\":\"k3\",\"component\":\"Column\",\"children\":{\"path\":\"key"
    "_3\",\"componentId\":\"b3\"}},{\"id\":\"b3\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"r3\",\"acti"
    "on\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:key_3\"}}}},{\"id\":\"r3\",\"component\":\"Row\",\"align\":"
    "\"center\",\"children\":[\"n3\",\"w3\",\"y3\"]},{\"id\":\"n3\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,"
    "\"text\":{\"@path\":\"name\"}},{\"id\":\"w3\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"warning\",\"text"
    "\":{\"@path\":\"wants\"}},{\"id\":\"y3\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@"
    "path\":\"way\"}},{\"id\":\"k1\",\"component\":\"Column\",\"children\":{\"path\":\"key_1\",\"componentId\":\"b1\"}},{\"id"
    "\":\"b1\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"r1\",\"action\":{\"event\":{\"name\":\"_go\","
    "\"context\":{\"to\":\"link:key_1\"}}}},{\"id\":\"r1\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"n1\",\""
    "w1\",\"y1\"]},{\"id\":\"n1\",\"component\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"name\"}},{\""
    "id\":\"w1\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"warning\",\"text\":{\"@path\":\"wants\"}},{\"id\":"
    "\"y1\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\",\"text\":{\"@path\":\"way\"}},{\"id\":\"bare\","
    "\"component\":\"Column\",\"children\":{\"path\":\"bare\",\"componentId\":\"line\"}},{\"id\":\"line\",\"component\":\"Tex"
    "t\",\"juiVerbatim\":true,\"text\":{\"@path\":\"line\"}}]}";
static const face_source face_block_keys_wrong_sources[] = {
    {.name = "keys", .look = &club_look_posting_key_store},
};

const screenblock_drawn face_blocks_4[FACE_BLOCKS_4] = {
    {.name = "keys_wrong", .document = face_block_keys_wrong_document, .sources = face_block_keys_wrong_sources, .number = 87, .source_count = 1},
};

#include "apps/club/face/drawn/face_blocks.h"

#include <stddef.h>

#include "apps/club/face/looks.h"

static const char face_block_keys_wrong_document[] =
    "{\"surfaceId\":\"keys_wrong\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metada"
    "ta\":{\"extensions\":{\"simple_screen\":{\"title\":\"Keys for posting\",\"icon\":\"info\",\"sources\":{\"keys\":{\"read"
    "\":\"posting.key_store\",\"args\":{\"show\":0}}}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children"
    "\":{\"path\":\"/keys/rows\",\"componentId\":\"card\"}},{\"id\":\"card\",\"component\":\"Card\",\"juiTone\":\"warning\","
    "\"child\":\"all\"},{\"id\":\"all\",\"component\":\"Column\",\"children\":[\"title\",\"text\",\"unlock\",\"add_1\",\"add_"
    "2\",\"add_3\",\"rows\"]},{\"id\":\"title\",\"component\":\"Text\",\"juiVerbatim\":true,\"variant\":\"h4\",\"juiTone\":\""
    "warning\",\"text\":{\"@path\":\"title\"}},{\"id\":\"text\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"qui"
    "et\",\"text\":{\"@path\":\"text\"}},{\"id\":\"unlock\",\"component\":\"Column\",\"children\":{\"path\":\"unlock\",\"comp"
    "onentId\":\"unlock_go\"}},{\"id\":\"unlock_go\",\"component\":\"Button\",\"variant\":\"primary\",\"child\":\"unlock_word"
    "s\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:unlock\"}}}},{\"id\":\"unlock_words\",\"component"
    "\":\"Text\",\"text\":\"Unlock\"},{\"id\":\"add_1\",\"component\":\"Column\",\"children\":{\"path\":\"add_1\",\"component"
    "Id\":\"add_go_1\"}},{\"id\":\"add_go_1\",\"component\":\"Button\",\"variant\":\"primary\",\"child\":\"add_words\",\"acti"
    "on\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:key_1\"}}}},{\"id\":\"add_2\",\"component\":\"Column\",\"ch"
    "ildren\":{\"path\":\"add_2\",\"componentId\":\"add_go_2\"}},{\"id\":\"add_go_2\",\"component\":\"Button\",\"variant\":\""
    "primary\",\"child\":\"add_words\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:key_2\"}}}},{\"id\""
    ":\"add_3\",\"component\":\"Column\",\"children\":{\"path\":\"add_3\",\"componentId\":\"add_go_3\"}},{\"id\":\"add_go_3\""
    ",\"component\":\"Button\",\"variant\":\"primary\",\"child\":\"add_words\",\"action\":{\"event\":{\"name\":\"_go\",\"cont"
    "ext\":{\"to\":\"link:key_3\"}}}},{\"id\":\"add_words\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":"
    "\"label\"}},{\"id\":\"rows\",\"component\":\"Column\",\"juiRows\":true,\"children\":[\"gone_2\",\"there_2\",\"gone_3\","
    "\"there_3\",\"gone_1\",\"there_1\",\"bare\"]},{\"id\":\"there_1\",\"component\":\"Column\",\"children\":{\"path\":\"ther"
    "e_1\",\"componentId\":\"there_go_1\"}},{\"id\":\"there_go_1\",\"component\":\"Button\",\"variant\":\"borderless\",\"chil"
    "d\":\"there_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:key_1\"}}}},{\"id\":\"gone_1\",\"c"
    "omponent\":\"Column\",\"children\":{\"path\":\"gone_1\",\"componentId\":\"gone_go_1\"}},{\"id\":\"gone_go_1\",\"componen"
    "t\":\"Button\",\"variant\":\"borderless\",\"child\":\"gone_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{"
    "\"to\":\"link:key_1\"}}}},{\"id\":\"there_2\",\"component\":\"Column\",\"children\":{\"path\":\"there_2\",\"componentId"
    "\":\"there_go_2\"}},{\"id\":\"there_go_2\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"there_line\","
    "\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:key_2\"}}}},{\"id\":\"gone_2\",\"component\":\"Column"
    "\",\"children\":{\"path\":\"gone_2\",\"componentId\":\"gone_go_2\"}},{\"id\":\"gone_go_2\",\"component\":\"Button\",\"va"
    "riant\":\"borderless\",\"child\":\"gone_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:key_2"
    "\"}}}},{\"id\":\"there_3\",\"component\":\"Column\",\"children\":{\"path\":\"there_3\",\"componentId\":\"there_go_3\"}},"
    "{\"id\":\"there_go_3\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"there_line\",\"action\":{\"event"
    "\":{\"name\":\"_go\",\"context\":{\"to\":\"link:key_3\"}}}},{\"id\":\"gone_3\",\"component\":\"Column\",\"children\":{\""
    "path\":\"gone_3\",\"componentId\":\"gone_go_3\"}},{\"id\":\"gone_go_3\",\"component\":\"Button\",\"variant\":\"borderles"
    "s\",\"child\":\"gone_line\",\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":\"link:key_3\"}}}},{\"id\":\"the"
    "re_line\",\"component\":\"Row\",\"align\":\"center\",\"children\":[\"name\",\"there_word\"]},{\"id\":\"name\",\"componen"
    "t\":\"Text\",\"juiVerbatim\":true,\"weight\":1,\"text\":{\"@path\":\"name\"}},{\"id\":\"there_word\",\"component\":\"Tex"
    "t\",\"juiTone\":\"quiet\",\"text\":\"Replace\"},{\"id\":\"gone_line\",\"component\":\"Row\",\"align\":\"center\",\"child"
    "ren\":[\"name\",\"gone_word\"]},{\"id\":\"gone_word\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"warning"
    "\",\"text\":{\"@path\":\"word\"}},{\"id\":\"bare\",\"component\":\"Column\",\"children\":{\"path\":\"bare\",\"componentI"
    "d\":\"bare_line\"}},{\"id\":\"bare_line\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"line\"}}]}";
static const face_source face_block_keys_wrong_sources[] = {
    {.name = "keys", .look = &club_look_posting_key_store},
};

const screenblock_drawn face_blocks_4[FACE_BLOCKS_4] = {
    {.name = "keys_wrong", .document = face_block_keys_wrong_document, .sources = face_block_keys_wrong_sources, .number = 87, .source_count = 1},
};

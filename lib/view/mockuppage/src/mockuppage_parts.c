#include "lib/view/mockuppage/src/mockuppage_internal.h"

static const char parts_look[] = "{\"event\":{\"name\":\"mockuppage.look\",\"context\":{\"view\":{\"@path\":\"view\"}}}}";
static const char parts_mark[] = "{\"event\":{\"name\":\"mockuppage.look\",\"context\":{\"view\":\"mark\"}}}";
static const char parts_keep[] = "{\"event\":{\"name\":\"mockuppage.keep\","
    "\"context\":{\"text\":{\"@path\":\"text\"},\"number\":{\"@path\":\"number\"}}}}";

static const mockuppage_part parts_table[] = {
    {.label = "LookAsked", .type = "Text", .key = "text", .json = "{\"@path\":\"/look/asked\"}"},
    {.label = "LookProposals", .type = "List", .key = "children", .json = "{\"path\":\"/look/proposals\",\"componentId\":\"LookProposal\"}"},
    {.label = "LookProposals", .type = "List", .key = "direction", .json = "\"horizontal\""},
    {.label = "LookProposal", .type = "Button", .key = "child", .json = "\"LookProposalWords\""},
    {.label = "LookProposal", .type = "Button", .key = "variant", .json = "\"borderless\""},
    {.label = "LookProposal", .type = "Button", .key = "action", .json = parts_look},
    {.label = "LookProposalWords", .type = "Text", .key = "text", .json = "{\"@path\":\"words\"}"},
    {.label = "LookSizes", .type = "List", .key = "children", .json = "{\"path\":\"/look/sizes\",\"componentId\":\"LookSize\"}"},
    {.label = "LookSizes", .type = "List", .key = "direction", .json = "\"horizontal\""},
    {.label = "LookSize", .type = "Button", .key = "child", .json = "\"LookSizeWords\""},
    {.label = "LookSize", .type = "Button", .key = "variant", .json = "\"borderless\""},
    {.label = "LookSize", .type = "Button", .key = "action", .json = parts_look},
    {.label = "LookSizeWords", .type = "Text", .key = "text", .json = "{\"@path\":\"words\"}"},
    {.label = "LookNotes", .type = "Column", .key = "children", .json = "{\"path\":\"/look/notes\",\"componentId\":\"LookNote\"}"},
    {.label = "LookNotes", .type = "Column", .key = "@accessibility", .json = "{\"live\":\"polite\"}"},
    {.label = "LookNote", .type = "Text", .key = "text", .json = "{\"@path\":\"words\"}"},
    {.label = "LookNote", .type = "Text", .key = "variant", .json = "\"caption\""},
    {.label = "LookMark", .type = "Button", .key = "child", .json = "\"LookMarkWords\"", .asks = true},
    {.label = "LookMark", .type = "Button", .key = "action", .json = parts_mark, .asks = true},
    {.label = "LookMarkWords", .type = "Text", .key = "text", .json = "{\"@path\":\"/look/mark\"}", .asks = true},
    {.label = "LookField", .type = "Column", .key = "children", .json = "{\"path\":\"/look/field\",\"componentId\":\"LookFieldCard\"}", .asks = true},
    {.label = "LookFieldCard", .type = "Card", .key = "child", .json = "\"LookFieldLines\"", .asks = true},
    {.label = "LookFieldLines", .type = "Column", .key = "children", .json = "[\"LookWhere\",\"LookText\",\"LookFieldActs\"]", .asks = true},
    {.label = "LookWhere", .type = "Text", .key = "text", .json = "{\"@path\":\"/look/where\"}", .asks = true},
    {.label = "LookText", .type = "TextField", .key = "label", .json = "\"What is wrong here?\"", .asks = true},
    {.label = "LookText", .type = "TextField", .key = "value", .json = "{\"@path\":\"text\"}", .asks = true},
    {.label = "LookText", .type = "TextField", .key = "variant", .json = "\"longText\"", .asks = true},
    {.label = "LookFieldActs", .type = "Row", .key = "children", .json = "[\"LookKeep\",\"LookLeave\"]", .asks = true},
    {.label = "LookKeep", .type = "Button", .key = "child", .json = "\"LookKeepWords\"", .asks = true},
    {.label = "LookKeep", .type = "Button", .key = "action", .json = parts_keep, .asks = true},
    {.label = "LookKeepWords", .type = "Text", .key = "text", .json = "\"Keep the remark\"", .asks = true},
    {.label = "LookLeave", .type = "Button", .key = "child", .json = "\"LookLeaveWords\"", .asks = true},
    {.label = "LookLeave", .type = "Button", .key = "variant", .json = "\"borderless\"", .asks = true},
    {.label = "LookLeave", .type = "Button", .key = "action", .json = "{\"event\":{\"name\":\"mockuppage.leave\"}}", .asks = true},
    {.label = "LookLeaveWords", .type = "Text", .key = "text", .json = "\"Leave it\"", .asks = true},
    {.label = "LookRemarks", .type = "Column", .key = "children", .json = "{\"path\":\"/look/remarks\",\"componentId\":\"LookRemark\"}", .asks = true},
    {.label = "LookRemark", .type = "Row", .key = "children", .json = "[\"LookRemarkWords\",\"LookRemarkActs\"]", .asks = true},
    {.label = "LookRemarkWords", .type = "Text", .key = "text", .json = "{\"@path\":\"words\"}", .asks = true},
    {.label = "LookRemarkWords", .type = "Text", .key = "weight", .json = "1", .asks = true},
    {.label = "LookRemarkActs", .type = "Row", .key = "children", .json = "{\"path\":\"acts\",\"componentId\":\"LookDrop\"}", .asks = true},
    {.label = "LookDrop", .type = "Button", .key = "child", .json = "\"LookDropWords\"", .asks = true},
    {.label = "LookDrop", .type = "Button", .key = "variant", .json = "\"borderless\"", .asks = true},
    {.label = "LookDrop", .type = "Button", .key = "action",
     .json = "{\"event\":{\"name\":\"mockuppage.drop\",\"context\":{\"number\":{\"@path\":\"number\"}}}}", .asks = true},
    {.label = "LookDropWords", .type = "Text", .key = "text", .json = "\"Take it back\"", .asks = true},
};

const mockuppage_part *mockuppage_part_at(size_t index) {
    return index < sizeof parts_table / sizeof *parts_table ? &parts_table[index] : NULL;
}

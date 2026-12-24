#include "lib/view/screenframe/screenframe_put.h"
#include "lib/view/screenquestion/src/screenquestion_work.h"

static const char parts_table[] = "'@catalogId':'io.github.simplesoftwareorg.jui.table.v1'";
static const char parts_context[] = "'number':{'@path':'/_/number'},'hash':{'@path':'/_/hash'}";

static void parts_number(core_buf_t *out, const char *before, uint32_t number, const char *after) {
    frame_put(out, before, (core_str_t){0});
    core_buf_put_u64(out, number);
    frame_put(out, after, (core_str_t){0});
}

static void parts_says(ask_work *work) {
    frame_put(work->out, ",{'id':'says','component':'Column','children':{'path':'/says','componentId':'say'}},{'id':'say','component':'Card','child':'say_r'}",
              (core_str_t){0});
    frame_put(work->out, ",{'id':'say_r','component':'Row','children':['say_i','say_t']},{'id':'say_i','component':'Icon','name':'warning'}", (core_str_t){0});
    frame_put(work->out, ",{'id':'say_t','component':'Text','weight':1,'juiVerbatim':true,'text':{'@path':'text'}}", (core_str_t){0});
}

static uint32_t parts_pictures(const ask_work *work) {
    return ask_sound(work, SCREENQUESTION_PICTURES) ? work->asks->picture_count : 0;
}

static void parts_fact(ask_work *work, uint32_t item) {
    parts_number(work->out, ",{'id':'fact", item, "','component':'DescriptionItem',");
    frame_put(work->out, parts_table, (core_str_t){0});
    frame_put(work->out, ",'label':'~'", core_str_from_cstr(ask_fact_of(item)->label));
    parts_number(work->out, ",'child':'fact", item, "_t'}");
    parts_number(work->out, ",{'id':'fact", item, "_t','component':'Text','juiVerbatim':true,");
    parts_number(work->out, "'text':{'@path':'/facts/", item, "'}}");
    work->bound |= 1U << item;
}

static bool parts_has(const ask_work *work, uint32_t item) {
    return !work->bare && ask_needs(work, item);
}

static void parts_does(ask_work *work) {
    bool picture = work->deed->picture != NULL && work->asks->pictures_state == SCREENQUESTION_THERE;
    frame_put(work->out, ",{'id':'fact_does','component':'DescriptionItem',", (core_str_t){0});
    frame_put(work->out, parts_table, (core_str_t){0});
    frame_put(work->out, ",'label':'What happens','child':'fact_does_t'}", (core_str_t){0});
    frame_put(work->out, ",{'id':'fact_does_t','component':'Text','text':'~", core_str_from_cstr(work->deed->does));
    frame_put(work->out, "~'}", core_str_from_cstr(picture ? work->deed->picture : ""));
}

static void parts_facts(ask_work *work) {
    const char *head = ask_open(work) ? work->deed->head : work->deed->closed;
    frame_put(work->out, ",{'id':'facts','component':'Descriptions',", (core_str_t){0});
    frame_put(work->out, parts_table, (core_str_t){0});
    if (!ask_waits(work)) frame_put(work->out, ",'title':'~'", core_str_from_cstr(head));
    frame_put(work->out, ",'columns':1,'children':['fact_who'", (core_str_t){0});
    for (uint32_t item = 0; item < SCREENQUESTION_FACTS_MAX; item++) {
        if (parts_has(work, item)) parts_number(work->out, ",'fact", item, "'");
    }
    frame_put(work->out, ",'fact_does']},{'id':'fact_who','component':'DescriptionItem',", (core_str_t){0});
    frame_put(work->out, parts_table, (core_str_t){0});
    frame_put(work->out, ",'label':'Signed in as','child':'fact_who_t'},{'id':'fact_who_t','component':'Text','juiVerbatim':true,'text':{'@path':'/_/who'}}",
              (core_str_t){0});
    for (uint32_t item = 0; item < SCREENQUESTION_FACTS_MAX; item++) {
        if (parts_has(work, item)) parts_fact(work, item);
    }
    parts_does(work);
}

static void parts_picture(ask_work *work, uint32_t index) {
    const char *size = parts_pictures(work) > 2 ? "smallFeature" : "largeFeature";
    parts_number(work->out, ",{'id':'picture", index, "','component':'Image','fit':'contain','description':'A picture of the post',");
    frame_put(work->out, "'variant':'~',", core_str_from_cstr(size));
    parts_number(work->out, "'url':{'@path':'/pictures/", index, "'}}");
    parts_number(work->out, ",{'id':'whole", index, "','component':'Button',");
    parts_number(work->out, "'child':'whole", index, "_t','action':{'event':{'name':'_picture','context':{'number':{'@path':'/_/number'},");
    parts_number(work->out, "'at':'", index, "'}}}}");
    parts_number(work->out, ",{'id':'whole", index, "_t','component':'Text','text':'See the whole picture");
    if (parts_pictures(work) > 1) {
        parts_number(work->out, " ", index + 1, "");
        parts_number(work->out, " of ", parts_pictures(work), "");
    }
    frame_put(work->out, "'}", (core_str_t){0});
}

static void parts_text(ask_work *work) {
    const screenquestion_asked *asked = work->asked;
    frame_put(work->out, ",{'id':'text_head','component':'Text','variant':'caption','text':'The text of the post", (core_str_t){0});
    if (asked->parts > 1) {
        parts_number(work->out, ", part ", asked->part, "");
        parts_number(work->out, " of ", asked->parts, "");
    }
    frame_put(work->out, ". Long lines are broken to fit.'},{'id':'text','component':'Column','children':{'path':'/pieces','componentId':'piece'}}",
              (core_str_t){0});
    frame_put(work->out, ",{'id':'piece','component':'Text','juiVerbatim':true,'text':{'@path':'text'}}", (core_str_t){0});
    work->bound |= 1U << SCREENQUESTION_TEXT;
}

static void parts_waits(ask_work *work) {
    frame_put(work->out, ",{'id':'waits','component':'Descriptions',", (core_str_t){0});
    frame_put(work->out, parts_table, (core_str_t){0});
    frame_put(work->out, ",'title':'~','children':[]}", core_str_from_cstr(work->deed->waits));
    frame_put(work->out, ",{'id':'where','component':'Text','juiVerbatim':true,'text':{'@path':'/_/waits'}}", (core_str_t){0});
}

static void parts_closed(ask_work *work) {
    uint32_t unsure = SCREENQUESTION_NO_HIDDEN | SCREENQUESTION_NO_TEXT | SCREENQUESTION_NO_HASH | SCREENQUESTION_NO_FACT | SCREENQUESTION_NO_DEED;
    uint32_t silent = SCREENQUESTION_NO_LAST_PART | SCREENQUESTION_NO_BUNDLE;
    const char *way = "";
    if ((work->asked->why & ~silent) != 0) way = (work->asked->why & unsure) != 0 ? " Ask Claude to look at it." : work->deed->way;
    if (!work->asks->may) way = "";
    frame_put(work->out, ",{'id':'where','component':'Text','variant':'caption','text':'You cannot say yes on this page.~'}", core_str_from_cstr(way));
}

static void parts_where(ask_work *work) {
    const char *end = "stands at the end.'}";
    if (work->text.piece_count > 0) end = "stands at the end, after the whole text. To change the text, ask Claude in the chat.'}";
    if (ask_offers_next(work)) end = "stands at the end of the last part. To change the text, ask Claude in the chat.'}";
    frame_put(work->out, ",{'id':'where','component':'Text','variant':'caption','text':'\\'~\\' ", core_str_from_cstr(work->deed->yes));
    frame_put(work->out, end, (core_str_t){0});
}

static void parts_ends(ask_work *work) {
    if (work->yes) {
        frame_put(work->out, ",{'id':'yes_~','component':'Button','variant':'primary','child':'yes_t',", work->asks->number);
        frame_put(work->out, "'action':{'event':{'name':'_yes','context':{", (core_str_t){0});
        frame_put(work->out, parts_context, (core_str_t){0});
        frame_put(work->out, "}}}},{'id':'yes_t','component':'Text','text':'~'}", core_str_from_cstr(work->deed->yes));
    }
    if (ask_offers_next(work)) {
        frame_put(work->out, ",{'id':'next_~','component':'Button','child':'next_t','action':{'event':{'name':'_more','context':{", work->asks->number);
        frame_put(work->out, parts_context, (core_str_t){0});
        parts_number(work->out, "}}}},{'id':'next_t','component':'Text','text':'Next: part ", work->asked->part + 1, " of ");
        parts_number(work->out, "", work->asked->parts, "'}");
    }
    frame_put(work->out, ",{'id':'no_~','component':'Button','child':'no_t','action':{'event':{'name':'_no','context':{'number':{'@path':'/_/number'}}}}}",
              work->asks->number);
    frame_put(work->out, ",{'id':'no_t','component':'Text','text':'~'}", core_str_from_cstr(work->yes ? "Not now" : "Back"));
}

static void parts_order(ask_work *work, bool text) {
    frame_put(work->out, "{'id':'root','component':'Column','children':['body','no_~']}", work->asks->number);
    frame_put(work->out, ",{'id':'body','component':'List','weight':1,'children':['says',", (core_str_t){0});
    frame_put(work->out, ask_waits(work) ? "'waits','where','facts'" : "'facts','where'", (core_str_t){0});
    for (uint32_t index = 0; index < parts_pictures(work); index++) {
        parts_number(work->out, ",'picture", index, "'");
        parts_number(work->out, ",'whole", index, "'");
    }
    if (ask_sound(work, SCREENQUESTION_PICTURES)) frame_put(work->out, ",'small'", (core_str_t){0});
    if (text) frame_put(work->out, ",'text_head','text'", (core_str_t){0});
    if (work->yes) frame_put(work->out, ",'yes_~'", work->asks->number);
    if (ask_offers_next(work)) frame_put(work->out, ",'next_~'", work->asks->number);
    frame_put(work->out, ",'_answers']}", (core_str_t){0});
}

static void parts_body(ask_work *work) {
    bool text = ask_sound(work, SCREENQUESTION_TEXT);
    parts_order(work, text);
    if (ask_open(work)) {
        parts_where(work);
    } else if (ask_waits(work)) {
        parts_waits(work);
    } else {
        parts_closed(work);
    }
    if (text) parts_text(work);
}

static void parts_small(ask_work *work) {
    bool there = parts_pictures(work) > 0;
    for (uint32_t index = 0; index < parts_pictures(work); index++) parts_picture(work, index);
    frame_put(work->out, ",{'id':'small','component':'Text','variant':'caption','text':'~'}",
              core_str_from_cstr(there ? "Shown small here. Compare it with the day, start and prices above." : "This post has no picture."));
    work->bound |= 1U << SCREENQUESTION_PICTURES;
}

void ask_parts(ask_work *work) {
    parts_body(work);
    parts_says(work);
    parts_facts(work);
    if (ask_sound(work, SCREENQUESTION_PICTURES)) parts_small(work);
    parts_ends(work);
    frame_answers(work->out);
}

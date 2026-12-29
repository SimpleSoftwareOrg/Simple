#include "posting_switch_source_stories.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static const char *const switch_story_bases[] = {
    "hleaIAm", "hlea^IAm", "hsd", "hsm", "leac", "leac^", "leas", "leasO", "leasV", "leasd", "leask", "leasm",
    "leasq", "leax", "lea", "hk", "hz", "WH", "WHs", "3Tw", "3Ow", "3cwx", "3xHw", "3ck", "3lk", "3lCk",
    "3lOw", "3lwT", "lz", "3xCw", "3xk", "hsk", "hsz", "3x", "4x", "3xs", "4xs", "4c", "4v", "Qq", "Wq",
    "n", "nl", "nle", "nlea", "nc", "nx", "ns", "nIv", "nI", "n^", "Q", "QNv", "Qp",
    "n5", "n6", "n7", "n8", "n9", "n0", "nl5", "nl6", "nl7", "nl8", "nl9", "nle5", "nle6", "nle7", "nle8", "nle9",
    "nlea5", "nlea6", "nlea7", "nlea8", "nlea9", "nlea0", "nc5", "nc6", "nc7", "nc8", "nc9", "nx5", "nx6", "nx7",
    "nx8", "nx9", "ns5", "ns6", "ns7", "ns8", "ns9", "nI5v", "nI6v", "nI7v", "nI8v", "nI9v", "nI5", "nI6", "nI7",
    "nI8", "nI9", "n^5", "n^6", "n^7", "n^8", "n^9", "Q5", "Q6", "Q7", "Q8", "Q9", "Q0", "Qv5", "Qv6", "Qv7",
    "Qv8", "Qv9", "Qp5", "Qp6", "Qp7", "Qp8", "Qp9", "h", "hq", "hd", "hV", "hm", "h^", "Zd", "Zdq", "Zdv",
    "ZdUV", "Zdm", "Zdk", "QN", "Qd", "QV", "QX", "ZL", "Qvv", "QN", "QNq", "QNd", "QNV", "QBv", "hsVmv", "Qv",
    "QB", "QBq", "QBd", "QBV", "hsVm", "l", "nI", "lw", "lwq", "lwd", "lwV", "lwm", "lwk", "lw^", "lew",
    "lewq", "lewd", "lewV", "lewm", "lewk", "lew^", "leaw", "leawq", "leawd", "leawV", "leawm", "leawk", "leaw^",
    "hsVm", "hsVmq", "hsVmd", "hsVmV", "hsVmm", "hsVmk", "nIv5", "hC", "hCq", "hCd", "hCV", "hCm", "hCk", "hC^",
    "hS", "hSq", "hSd", "hSV", "hSm", "hSk", "hS^", "WN", "WL", "E", "W", "C", "S", "WX",
    "cwT", "3ywT", "hcRke", "W~L", "Q~+", "3l~JaRqS", "cwea", "nTwea"
};

static char switch_stories[SWITCH_STORIES_MAX][SWITCH_STORY_BYTES];
static uint32_t switch_story_count;

size_t switch_stories_prefix(const char *base) {
    size_t length = strlen(base);
    size_t prefix = 0u;
    if (length == 0u) return 0u;
    if (strchr("342", base[0]) != NULL) prefix++;
    if (prefix < length && strchr("hnWQZ", base[prefix]) != NULL) prefix++;
    return prefix;
}

static bool switch_story_is_known(const char *story) {
    for (uint32_t index = 0u; index < switch_story_count; index++) {
        if (strcmp(switch_stories[index], story) == 0) return true;
    }
    return false;
}

static void switch_story_keep(const char *story) {
    if (switch_story_is_known(story)) return;
    if (switch_story_count >= SWITCH_STORIES_MAX) return;
    (void)snprintf(switch_stories[switch_story_count], SWITCH_STORY_BYTES, "%s", story);
    switch_story_count++;
}

uint32_t switch_stories_count(void) {
    if (switch_story_count != 0u) return switch_story_count;
    for (uint32_t base_index = 0u; base_index < sizeof switch_story_bases / sizeof switch_story_bases[0]; base_index++) {
        const char *base = switch_story_bases[base_index];
        size_t length = strlen(base);
        size_t prefix = switch_stories_prefix(base);
        char story[SWITCH_STORY_BYTES];
        for (size_t place = prefix; place <= length; place++) {
            (void)snprintf(story, sizeof story, "%.*ss%s", (int)place, base, base + place);
            switch_story_keep(story);
            (void)snprintf(story, sizeof story, "%.*ss", (int)place, base);
            switch_story_keep(story);
        }
    }
    return switch_story_count;
}

const char *switch_stories_at(uint32_t index) {
    return index < switch_stories_count() ? switch_stories[index] : NULL;
}

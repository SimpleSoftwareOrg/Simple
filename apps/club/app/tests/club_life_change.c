#include "apps/club/app/tests/club_life_change.h"

#include <string.h>

typedef struct change_service {
    const char *host;
    const char *path;
    const char *refusal;
} change_service;

static const change_service change_services[] = {
    {"api.telegram.org", "/send",
     "{\"ok\":false,\"error_code\":403,\"description\":\"Forbidden: bot is not a member of the channel chat\"}"},
    {"api.telegram.org", "/edit",
     "{\"ok\":false,\"error_code\":403,\"description\":\"Forbidden: bot is not a member of the channel chat\"}"},
    {"api.telegram.org", "/delete",
     "{\"ok\":false,\"error_code\":403,\"description\":\"Forbidden: bot is not a member of the channel chat\"}"},
    {"mybusiness.googleapis.com", "/localPosts",
     "{\"error\":{\"code\":403,\"message\":\"The caller does not have permission\",\"status\":\"PERMISSION_DENIED\"}}"},
    {"graph.facebook.com", "/",
     "{\"error\":{\"message\":\"(#200) Permissions error\",\"type\":\"OAuthException\",\"code\":200}}"},
};

club_life_change_far club_life_change;

static const change_service *change_find(const https_exchange *call) {
    if (core_str_eq(call->wire->method, core_str_from_cstr("GET"))) return NULL;
    for (size_t index = 0; index < sizeof change_services / sizeof change_services[0]; index++) {
        const change_service *service = &change_services[index];
        if (!core_str_eq(call->wire->host, core_str_from_cstr(service->host))) continue;
        if (core_str_find(call->wire->path, core_str_from_cstr(service->path)) != CORE_NPOS) return service;
    }
    return NULL;
}

club_life_change_answer club_life_change_take(const https_exchange *call) {
    club_life_change_answer answer = club_life_change.next;
    if (change_find(call) == NULL) return CLUB_LIFE_CHANGE_WELL;
    club_life_change.calls++;
    club_life_change.next = CLUB_LIFE_CHANGE_WELL;
    return answer;
}

https_outcome club_life_change_refuse(const https_exchange *call, https_reply *reply) {
    const change_service *service = change_find(call);
    size_t length = service == NULL ? 0 : strlen(service->refusal);
    if (length == 0u || length > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, service->refusal, length);
    reply->exchanged = 1u;
    reply->status = 403;
    reply->body_len = length;
    return HTTPS_ANSWERED;
}

https_outcome club_life_change_lose(https_reply *reply) {
    memset(reply, 0, sizeof *reply);
    reply->exchanged = 1u;
    return HTTPS_TIMEOUT;
}

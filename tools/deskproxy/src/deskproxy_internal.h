#ifndef TOOLS_DESKPROXY_SRC_DESKPROXY_INTERNAL_H
#define TOOLS_DESKPROXY_SRC_DESKPROXY_INTERNAL_H

#include "tools/deskproxy/deskproxy.h"

typedef struct deskproxy_place {
    const pnet_addr_t *address;
    uint16_t port;
} deskproxy_place;

deskproxy_verdict deskproxy_head_receive(deskproxy_work *work);
deskproxy_verdict deskproxy_judge(const deskproxy_work *work, const deskproxy_request *request);
bool deskproxy_is_test(const deskproxy_options *options, core_str_t name);
deskproxy_verdict deskproxy_open(deskproxy_work *work, const deskproxy_request *request);
bool deskproxy_connect(const deskproxy_world *world, const deskproxy_place *place, int32_t *out);
void deskproxy_relay(deskproxy_work *work);
void deskproxy_refuse(deskproxy_work *work);
void deskproxy_log_append(const char *path, const deskproxy_record *record);
bool deskproxy_hosts_load(const char *path, deskproxy_hosts *hosts);

#endif

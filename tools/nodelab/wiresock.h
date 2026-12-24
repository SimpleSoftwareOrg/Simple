#ifndef TOOLS_NODELAB_WIRESOCK_H
#define TOOLS_NODELAB_WIRESOCK_H

#include <stdint.h>

int32_t wiresock_listen(const char *address, uint16_t port);
uint16_t wiresock_port(int32_t listener);
int32_t wiresock_accept(int32_t listener, uint32_t *node);
void wiresock_finish(int32_t caller);

#endif

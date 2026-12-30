#ifndef LIB_DRV_LINELINK_SRC_LINELINK_INTERNAL_H
#define LIB_DRV_LINELINK_SRC_LINELINK_INTERNAL_H

#include "lib/drv/linelink/linelink.h"

__attribute__((warn_unused_result)) bool linelink_can_push(const linelink *link);
__attribute__((warn_unused_result)) bool linelink_opening(const linelink *link, uint32_t connection);
void linelink_push(linelink *link, uint16_t kind, const void *fixed, uint32_t len);
void linelink_doom(linelink_slot *slot, uint8_t reason);
void linelink_read(linelink *link, uint32_t index);
void linelink_send(linelink *link, uint32_t index);
void linelink_judge(linelink *link, uint32_t index);
void linelink_tell(linelink *link);
void linelink_accept(linelink *link);

#endif

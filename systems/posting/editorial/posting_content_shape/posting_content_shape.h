#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_CONTENT_SHAPE_POSTING_CONTENT_SHAPE_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_CONTENT_SHAPE_POSTING_CONTENT_SHAPE_H

#include "systems/posting/shared/posting_content/posting_content.h"

bool posting_content_shape(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                           const posting_content_shape_req *req, posting_content_shape_out *out);

#endif

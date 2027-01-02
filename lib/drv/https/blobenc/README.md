# lib/drv/https/blobenc: blob part encoding and validation

Pure helpers extracted from `lib/drv/https` for `outcall.request_blobs`: validating blob part descriptors, checking path
segments, and encoding blob bytes as `json_string`, `base64`, or `urlencoded` into a caller-supplied `https_blob_sink`.
It holds no driver state, reads no store or clock, and does no I/O. The base64 bit accumulator is zeroed through a
volatile `memset` pointer after each group.

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <sys/syscall.h>
#include <unistd.h>

extern int64_t syscall(int64_t number, ...);

int main(void) {
    int64_t added = syscall(SYS_add_key, 0L, 0L, 0L);
    int32_t added_errno = errno;
    int64_t asked = syscall(SYS_request_key, 0L, 0L, 0L);
    int32_t asked_errno = errno;
    int64_t ctl = syscall(SYS_keyctl, 0L, 0L, 0L);
    int32_t ctl_errno = errno;
    printf("add_key [%" PRId64 ", %" PRId32 "]\nrequest_key [%" PRId64 ", %" PRId32 "]\nkeyctl [%" PRId64 ", %" PRId32 "]\n",
           added, added_errno, asked, asked_errno, ctl, ctl_errno);
    return 0;
}

#include <errno.h>
#include <stdio.h>
#include <sys/syscall.h>
#include <unistd.h>

extern long int syscall(long int number, ...);

int main(void) {
    long added = syscall(SYS_add_key, 0L, 0L, 0L);
    int added_errno = errno;
    long asked = syscall(SYS_request_key, 0L, 0L, 0L);
    int asked_errno = errno;
    long ctl = syscall(SYS_keyctl, 0L, 0L, 0L);
    int ctl_errno = errno;
    printf("add_key [%ld, %d]\nrequest_key [%ld, %d]\nkeyctl [%ld, %d]\n",
           added, added_errno, asked, asked_errno, ctl, ctl_errno);
    return 0;
}

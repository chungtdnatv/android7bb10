/*
 * Android 7 libcore compatibility declarations for the QNX 6.5 toolchain.
 * Linux-only APIs return ENOSYS/ENOTSUP when QNX has no equivalent; portable
 * operations are implemented using the POSIX interfaces available on QNX.
 */
#ifndef PASSPORT_LIBCORE_QNX_COMPAT_H
#define PASSPORT_LIBCORE_QNX_COMPAT_H

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <unistd.h>

/* Constants exported by Android's OsConstants even when QNX lacks the API. */
#ifndef AF_NETLINK
#define AF_NETLINK 16
#endif
#ifndef AF_PACKET
#define AF_PACKET 17
#endif
#ifndef AI_ALL
#define AI_ALL 0x0010
#endif
#ifndef AI_ADDRCONFIG
#define AI_ADDRCONFIG 0x0020
#endif
#ifndef AI_V4MAPPED
#define AI_V4MAPPED 0x0008
#endif
#ifndef ARPHRD_LOOPBACK
#define ARPHRD_LOOPBACK 772
#endif
#ifndef F_DUPFD_CLOEXEC
#define F_DUPFD_CLOEXEC F_DUPFD
#endif
#ifndef IP_RECVTOS
#define IP_RECVTOS 13
#endif
#ifndef MAP_POPULATE
#define MAP_POPULATE 0
#endif
#ifndef NETLINK_ROUTE
#define NETLINK_ROUTE 0
#endif
#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0
#endif
#ifndef DEFFILEMODE
#define DEFFILEMODE 0666
#endif
#ifndef RT_SCOPE_UNIVERSE
#define RT_SCOPE_UNIVERSE 0
#define RT_SCOPE_SITE 200
#define RT_SCOPE_LINK 253
#define RT_SCOPE_HOST 254
#define RT_SCOPE_NOWHERE 255
#endif
#ifndef RTMGRP_LINK
#define RTMGRP_LINK 1
#define RTMGRP_NOTIFY 2
#define RTMGRP_NEIGH 4
#define RTMGRP_IPV4_IFADDR 0x10
#define RTMGRP_IPV4_MROUTE 0x20
#define RTMGRP_IPV4_ROUTE 0x40
#define RTMGRP_IPV4_RULE 0x80
#define RTMGRP_IPV6_IFADDR 0x100
#define RTMGRP_IPV6_MROUTE 0x200
#define RTMGRP_IPV6_ROUTE 0x400
#define RTMGRP_IPV6_IFINFO 0x800
#define RTMGRP_IPV6_PREFIX 0x20000
#define RTMGRP_TC 0x40000
#endif
#ifndef ST_MANDLOCK
#define ST_MANDLOCK 0x40
#define ST_NODEV 0x4
#define ST_NODIRATIME 0x800
#define ST_RELATIME 0x1000
#define ST_SYNCHRONOUS 0x10
#endif
#ifndef MADV_NORMAL
#define MADV_NORMAL POSIX_MADV_NORMAL
#endif
#ifndef MADV_RANDOM
#define MADV_RANDOM POSIX_MADV_RANDOM
#endif
#ifndef MADV_SEQUENTIAL
#define MADV_SEQUENTIAL POSIX_MADV_SEQUENTIAL
#endif
#ifndef MADV_WILLNEED
#define MADV_WILLNEED POSIX_MADV_WILLNEED
#endif
#ifndef MADV_DONTNEED
#define MADV_DONTNEED POSIX_MADV_DONTNEED
#endif

#ifndef __QNX_UCRED_COMPAT
#define __QNX_UCRED_COMPAT
struct ucred { pid_t pid; uid_t uid; gid_t gid; };
#endif
#ifndef __QNX_IP_MREQN_COMPAT
#define __QNX_IP_MREQN_COMPAT
struct ip_mreqn {
  struct in_addr imr_multiaddr;
  struct in_addr imr_address;
  int imr_ifindex;
};
typedef struct ip_mreqn ip_mreqn;
#endif
#ifndef __QNX_GROUP_REQ_COMPAT
#define __QNX_GROUP_REQ_COMPAT
struct group_req {
  uint32_t gr_interface;
  struct sockaddr_storage gr_group;
};
struct group_source_req {
  uint32_t gsr_interface;
  struct sockaddr_storage gsr_group;
  struct sockaddr_storage gsr_source;
};
#endif

static inline int asprintf(char** result, const char* format, ...) {
  va_list args;
  va_start(args, format);
  va_list copy;
  va_copy(copy, args);
  int length = vsnprintf(NULL, 0, format, copy);
  va_end(copy);
  if (length < 0) { va_end(args); return -1; }
  *result = (char*)malloc((size_t)length + 1);
  if (*result == NULL) { va_end(args); errno = ENOMEM; return -1; }
  int written = vsnprintf(*result, (size_t)length + 1, format, args);
  va_end(args);
  if (written < 0) { free(*result); *result = NULL; }
  return written;
}
static inline int madvise(void* addr, size_t length, int advice) {
  int rc = posix_madvise(addr, length, advice);
  if (rc != 0) { errno = rc; return -1; }
  return 0;
}
static inline int pipe2(int fds[2], int flags) {
  if (pipe(fds) != 0) return -1;
  for (int i = 0; i < 2; ++i) {
    if ((flags & O_CLOEXEC) && fcntl(fds[i], F_SETFD, FD_CLOEXEC) == -1) goto fail;
    if ((flags & O_NONBLOCK) && fcntl(fds[i], F_SETFL, fcntl(fds[i], F_GETFL) | O_NONBLOCK) == -1) goto fail;
  }
  return 0;
fail:
  { int saved = errno; close(fds[0]); close(fds[1]); errno = saved; return -1; }
}
static inline int mincore(void* addr, size_t length, unsigned char* vector) {
  (void)addr; (void)length; (void)vector; errno = ENOSYS; return -1;
}
#ifndef PR_SET_DUMPABLE
#define PR_SET_DUMPABLE 4
#endif
static inline int prctl(int option, unsigned long arg2, unsigned long arg3,
                        unsigned long arg4, unsigned long arg5) {
  (void)arg2; (void)arg3; (void)arg4; (void)arg5;
  if (option == PR_SET_DUMPABLE) return 0;
  errno = ENOSYS; return -1;
}
#ifndef __NR_gettid
#define __NR_gettid 224
#endif
static inline long syscall(long number, ...) {
  if (number == __NR_gettid) return (long)pthread_self();
  errno = ENOSYS; return -1;
}
static inline ssize_t getxattr(const char* path, const char* name, void* value, size_t size) {
  (void)path; (void)name; (void)value; (void)size; errno = ENOTSUP; return -1;
}
static inline int setxattr(const char* path, const char* name, const void* value,
                           size_t size, int flags) {
  (void)path; (void)name; (void)value; (void)size; (void)flags; errno = ENOTSUP; return -1;
}
static inline int removexattr(const char* path, const char* name) {
  (void)path; (void)name; errno = ENOTSUP; return -1;
}
static inline ssize_t sendfile(int out_fd, int in_fd, off_t* offset, size_t count) {
  char buffer[16384];
  size_t total = 0;
  while (total < count) {
    size_t want = count - total < sizeof(buffer) ? count - total : sizeof(buffer);
    ssize_t got = offset ? pread(in_fd, buffer, want, *offset) : read(in_fd, buffer, want);
    if (got <= 0) return total == 0 ? got : (ssize_t)total;
    size_t written = 0;
    while (written < (size_t)got) {
      ssize_t n = write(out_fd, buffer + written, (size_t)got - written);
      if (n <= 0) return total + written == 0 ? n : (ssize_t)(total + written);
      written += (size_t)n;
    }
    if (offset) *offset += got;
    total += (size_t)got;
  }
  return (ssize_t)total;
}

#endif /* PASSPORT_LIBCORE_QNX_COMPAT_H */

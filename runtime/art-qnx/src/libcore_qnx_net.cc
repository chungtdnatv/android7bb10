/*
 * POSIX socket wrappers for the Android 7.1.2 OpenJDK native sources on QNX.
 * The return values and timeout behavior match the JVM_* contract expected by
 * libcore; close interruption is tracked by AOSP's AsynchronousCloseMonitor.
 */
#include <errno.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/time.h>

#include "AsynchronousCloseMonitor.h"
#include "jvm.h"

extern "C" JNIEXPORT jint JNICALL JVM_Timeout(int fd, long timeout) {
  if (fd < 0) {
    errno = EBADF;
    return JVM_IO_ERR;
  }

  long remaining = timeout;
  struct timeval start;
  if (timeout > 0 && gettimeofday(&start, NULL) != 0) return JVM_IO_ERR;
  long long deadline = timeout > 0
      ? (long long)start.tv_sec * 1000 + start.tv_usec / 1000 + timeout
      : 0;

  for (;;) {
    struct pollfd pfd;
    pfd.fd = fd;
    pfd.events = POLLIN | POLLERR;
    pfd.revents = 0;

    int result;
    int savedErrno;
    bool closeSignaled;
    {
      AsynchronousCloseMonitor monitor(fd);
      result = poll(&pfd, 1, remaining < 0 ? -1 : (int)remaining);
      savedErrno = errno;
      closeSignaled = monitor.wasSignaled();
    }
    errno = closeSignaled ? EBADF : savedErrno;

    if (result < 0 && errno == EINTR && !closeSignaled) {
      if (timeout > 0) {
        struct timeval now;
        if (gettimeofday(&now, NULL) != 0) return JVM_IO_ERR;
        long long nowMs = (long long)now.tv_sec * 1000 + now.tv_usec / 1000;
        long long left = deadline - nowMs;
        if (left <= 0) return 0;
        remaining = left > 0x7fffffffLL ? 0x7fffffffL : (long)left;
      }
      continue;
    }
    return result;
  }
}

extern "C" JNIEXPORT jint JNICALL JVM_Accept(jint fd, struct sockaddr* addr,
                                               jint* addrlen) {
  socklen_t length = (socklen_t)*addrlen;
  for (;;) {
    int result;
    int savedErrno;
    bool closeSignaled;
    {
      AsynchronousCloseMonitor monitor(fd);
      result = accept(fd, addr, &length);
      savedErrno = errno;
      closeSignaled = monitor.wasSignaled();
    }
    errno = closeSignaled ? EBADF : savedErrno;
    if (result >= 0) {
      *addrlen = (jint)length;
      return result;
    }
    if (errno == EINTR && !closeSignaled) continue;
    return JVM_IO_ERR;
  }
}

extern "C" JNIEXPORT jint JNICALL JVM_RecvFrom(jint fd, char* buf, int nbytes,
                                                 int flags, struct sockaddr* from,
                                                 int* fromlen) {
  socklen_t length = fromlen != NULL ? (socklen_t)*fromlen : 0;
  for (;;) {
    int result;
    int savedErrno;
    bool closeSignaled;
    {
      AsynchronousCloseMonitor monitor(fd);
      result = (int)recvfrom(fd, buf, (size_t)nbytes, flags, from,
                             fromlen != NULL ? &length : NULL);
      savedErrno = errno;
      closeSignaled = monitor.wasSignaled();
    }
    errno = closeSignaled ? EBADF : savedErrno;
    if (result >= 0) {
      if (fromlen != NULL) *fromlen = (int)length;
      return result;
    }
    if (errno == EINTR && !closeSignaled) continue;
    return JVM_IO_ERR;
  }
}

extern "C" JNIEXPORT jint JNICALL JVM_SendTo(jint fd, char* buf, int len,
                                               int flags, struct sockaddr* to,
                                               int tolen) {
  for (;;) {
    int result;
    int savedErrno;
    bool closeSignaled;
    {
      AsynchronousCloseMonitor monitor(fd);
      result = (int)sendto(fd, buf, (size_t)len, flags, to, (socklen_t)tolen);
      savedErrno = errno;
      closeSignaled = monitor.wasSignaled();
    }
    errno = closeSignaled ? EBADF : savedErrno;
    if (result >= 0) return result;
    if (errno == EINTR && !closeSignaled) continue;
    return JVM_IO_ERR;
  }
}

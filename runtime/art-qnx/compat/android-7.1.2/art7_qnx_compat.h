/* Android 7.1.2-specific QNX compatibility additions. */
#ifndef ART7_QNX_COMPAT_H
#define ART7_QNX_COMPAT_H

#define ART_QNX_ANDROID_7 1
#include "../art_qnx_compat.h"

#include <math.h>
#include <signal.h>

#ifdef __QNXNTO__
#include "../qnx_sigcontext.h"
#endif

/* QNX's CMSG_SPACE is not an integer constant expression on this toolchain;
 * ART uses it as a compile-time buffer size for ancillary data. */
#ifdef CMSG_SPACE
#undef CMSG_SPACE
#endif
#define CMSG_SPACE(len) (sizeof(struct cmsghdr) + 2 * sizeof(size_t) + (len))

#endif /* ART7_QNX_COMPAT_H */

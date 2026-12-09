/* QNX's signal context type is struct __ucontext_t, not struct ucontext. */
#ifndef ART7_QNX_SYS_UCONTEXT_H
#define ART7_QNX_SYS_UCONTEXT_H
#include <ucontext.h>
#ifndef ucontext
#define ucontext __ucontext_t
#endif
#endif

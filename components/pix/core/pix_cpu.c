// The ARM core for the C machine: arm_core.c with its memory in pages handed out by pix_machine.c (arm_mem.h).
#define ARM_PAGED_MEM 1
#ifndef PIX_ARM_DEBUG           // -DPIX_ARM_DEBUG keeps the instruction trace and breakpoints (arm_trace, arm_break_add)
#define ARM_NO_DEBUG 1
#endif
// TamaNest PIX2: allow the interpreter to inline fixed-size guest loads
// even when libc builtin expansion is disabled for the rest of the SDK.
#include <string.h>
#if defined(__GNUC__)
#define memcpy(dst,src,n) __builtin_memcpy((dst),(src),(n))
#define memset(dst,v,n) __builtin_memset((dst),(v),(n))
#endif
#include "arm_core.c"

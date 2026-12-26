/* Where the Nitro SDK's thread system is in this ROM: made by tools/find_sdk.py
 * into the generated code (sdk_config.c), read by runtime/threads.c. */
#pragma once
#include <stdint.h>
typedef struct SdkThreads {
    uint32_t cp_save, cp_restore;     /* ARM9 divider/sqrt context helpers (0 on the ARM7) */
    uint32_t resume_saved;            /* the pc+4 OS_SaveContext stores */
    uint32_t threadinfo;              /* OSi_ThreadInfo: +0 isNeedRescheduling, +4 current, +8 list, +0xC switch callback */
    uint32_t irq_queue;               /* OSThreadQueue of threads woken by interrupts */
    uint32_t off_state, off_list_next, off_q1, off_q2, off_link;   /* OSThread fields */
} SdkThreads;
extern const SdkThreads g_sdk9, g_sdk7;

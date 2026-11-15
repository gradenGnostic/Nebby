// Keep CTR guest ABI aliases distinct from Horizon's real libnx SVC symbols.
// Include libnx before renaming donor declarations/calls, never rename libnx.
#pragma once
#ifdef NEBBY_CTR_WITH_LIBNX
#include <switch.h>
#endif
#define svcSendSyncRequest nebby_ctr_svcSendSyncRequest
#define svcCloseHandle nebby_ctr_svcCloseHandle
#define getThreadCommandBuffer nebby_ctr_getThreadCommandBuffer

/**---------------------------------------------------------------------------
@file   TaktKernel.h

@brief  TaktOS private kernel API  internal header for kernel objects

Included transitively by kernel object headers that need the arch-inline
critical-section and scheduler helpers.  Application code must NOT include
this header directly.

Kernel ownership boundary:
  IN   Scheduler, thread lifecycle, semaphore, mutex, queue
  OUT  Timers, interrupt routing, peripheral drivers, POSIX layer

Safety boundary: IN  MC/DC coverage required.

@author Nguyen Hoan Hoang
@date   Apr. 2026

@license

MIT License

Copyright (c) 2026 I-SYST inc. All rights reserved.

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

----------------------------------------------------------------------------*/
#ifndef __TAKTKERNEL_H__
#define __TAKTKERNEL_H__

#include <stddef.h>

#include "TaktOS.h"
#include "TaktOSCriticalSection.h"
#include "TaktKernelCore.h"

// Stack sizing / alignment are architecture-defined in TaktKernelCore.h.
//
// Required macros:
//   TAKTOS_STACK_GUARD_ALIGN
//   TAKTOS_THREAD_MEM_SIZE(StackSize)
//
// The alignment value is the required alignment for pStackBottom when the
// architecture uses it as a hardware stack-limit / no-access guard base.
// The size macro must include the complete memory required for a new thread,
// including any pStackBottom alignment slack, reserved guard-region bytes,
// stack-top alignment slack, and the initial frame built by TaktKernelStackInit().
#ifndef TAKTOS_STACK_GUARD_ALIGN
#  error "TAKTOS_STACK_GUARD_ALIGN must be defined by TaktKernelCore.h"
#endif

#if ((TAKTOS_STACK_GUARD_ALIGN & (TAKTOS_STACK_GUARD_ALIGN - 1u)) != 0u)
#  error "TAKTOS_STACK_GUARD_ALIGN must be a power of two"
#endif

// Other ports retain their switch request plus a compiler barrier. A port
// with a deferred interrupt must supply its own hardware ordering if needed.
#if !defined(TAKT_HAS_CTX_SWITCH_BLOCK)
TAKT_ALWAYS_INLINE void TaktOSCtxSwitchBlock(void)
{
    TaktOSCtxSwitch();
    __asm__ volatile ("" ::: "memory");
}
#endif

//--- Wakeup reason -------------------------------------------------
// Written before blocking; read after wakeup to distinguish a normal
// event (sem Give / mutex Unlock) from a tick-ISR timeout expiry.
#define TAKT_WOKEN_BY_EVENT    0u
#define TAKT_WOKEN_BY_TIMEOUT  1u
#define TAKT_WOKEN_BY_RESUME   2u   // thread woken by external Resume/HandOff,
                                    //   not by the blocking kernel object

typedef struct __TaktOSThread_s 	TaktOSThread_t;

#pragma pack(push, 4)

//--- Common wait list -----------------------------------------
// Embedded by every kernel object that blocks threads.
// Using an embedded struct (not a raw pointer) lets the TCB store
// TaktKernelWaitList_t *pWaitList  a single typed pointer  instead of
// TaktOSThread_t **ppWaitHead (pointer-to-pointer).  The address-of
// is taken once inside the wait-list helpers, not scattered at every
// call site.
typedef struct __TaktKernelWaitList_s {
	TaktOSThread_t *pHead;  // highest-priority waiter at front
} TaktKernelWaitList_t;



struct __TaktOSThread_s {
	void *pSp;							//!< offset  0  loaded by context switch handler
	uint8_t Priority;					//!< offset  4  current EFFECTIVE priority (may be boosted by IPCP)
	uint8_t	State;						//!< offset  5  uint8_t enum; no padding before WakeTick
	uint8_t WakeReason;					//!< offset  6 - TAKT_WOKEN_BY_EVENT / _TIMEOUT / _RESUME
	uint8_t BasePriority;				//!< offset  7  original priority (set in Create); IPCP unboost target
	uint32_t WakeTick;					//!< offset  8
	struct __TaktOSThread_s *pNext;		//!< offset 12  run queue and sleep list
	void *pStackBottom;					//!< offset 16  aligned stack floor / guard base
	                                    //!<   MPU guard base when the arch binds the MPU-aware handler path
	                                    //!<   PSPLIM value (M33/M55)
	struct __TaktOSThread_s *pWaitNext;	//!< offset 20  semaphore / mutex wait list only
	TaktKernelWaitList_t *pWaitList;	//!< offset 24  wait list this thread is blocked on (null if none)
	                                	//!<   tick ISR uses this to remove on timeout
	void *pMsg;							//!< offset 28  queue direct-handoff: src ptr (sender) / dst ptr (receiver)
	                                	//!<   set before blocking on queue send/recv; cleared by wake path
	uint8_t HeldCeilings[TAKTOS_MAX_HELD_PCP_MUTEXES]; //!< offset 32  IPCP stack of held-mutex ceilings
	uint8_t HeldCeilingTop;				//!< offset 36  depth of HeldCeilings stack (0 = none)
	uint8_t SigPending;                  //!< offset 37  one latched wake notification
	uint8_t _pad2[2];                    //!< offset 38  existing padding, no TCB growth
}; // 40 bytes with the default held-ceiling count on 32-bit targets


typedef struct {
	TaktOSThread_t *pCurrent;      // offset 0
	TaktOSThread_t *pNextThread;   // offset 4
} TaktKernelCtx_t;

#pragma pack(pop)

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief	Return the current kernel tick count.
 *
 * Reads the global tick counter without a critical section.  Safe for
 * single-core read-only access; use a critical section if the result must
 * be consistent with a subsequent scheduler operation.
 *
 * @return	Current tick count (wraps at UINT32_MAX).
 */
TAKT_ALWAYS_INLINE uint32_t TaktOSTickCount(void) {
	extern uint32_t g_TickCount;

    return g_TickCount;
}

/**
 * @brief	Compute an absolute wake tick for a timed kernel-object wait.
 *
 * WakeTick == 0 is the "not in sleep list" marker used by every early-wake
 * path (Give, Unlock, queue handoff, Resume, Suspend, HandOff, Destroy).
 * A plain TickCount + Ticks lands on 0 once per counter wrap; such a thread
 * would be linked in the sleep list while every waker skips the removal,
 * and the shared pNext link would then corrupt the run queue.  A deadline
 * that would be 0 is moved to 1 (one tick later).
 *
 * Must be called inside a critical section.
 *
 * @param	Ticks : Relative timeout (not TAKTOS_WAIT_FOREVER / TAKTOS_NO_WAIT).
 * @return	Absolute wake tick, never 0.
 */
TAKT_ALWAYS_INLINE uint32_t TaktKernelDeadline(uint32_t Ticks)
{
    uint32_t t = TaktOSTickCount() + Ticks;

    return (t != 0u) ? t : 1u;
}

//--- Scheduler --------------------------------------------------
//
// Run queue semantics:
//   pHead[pri] = TAIL of the circular singly-linked list at priority pri.
//   pHead[pri]->pNext = FRONT = next-to-run candidate at that priority.
//   Insert: O(1)  new node becomes new tail, no list walk.
//   Block:  O(n)  must find predecessor (unavoidable with singly-linked).
//
// TopPri caches the highest non-empty priority so the hot-path dispatch does
// not need CLZ on every context switch  only when the last ready thread at
// the current top leaves the queue.
//
// These primitives are defined inline in this header so every TU that calls
// them (taktos_thread, taktos_sem, taktos_mutex, taktos_queue, posix/pthread)
// sees the full body. Out-of-line BL calls across TUs cost ~12-16 cycles each
// on Cortex-M4 (push/pop of callee-saved regs + BL + pipeline refill), and
// TM3/TM2 pay that cost 8-9 times per preemptive iteration. Inlining also
// enables the compiler to fold the bitmap/state loads with the caller's
// existing register state.

typedef struct {
    uint32_t        Bitmap;                  // 32-bit priority bitmap (one bit per priority)
    uint8_t         TopPri;                  // cached highest ready priority
    TaktOSThread_t *pHead[TAKTOS_MAX_PRI];   // pHead[pri] = TAIL of circular run queue
} TaktRunQueue_t;

extern TaktRunQueue_t g_TaktRunQueue;
extern TaktKernelCtx_t g_TaktosCtx;

// Marker wait list for thread signal waits.  Never holds a thread: a thread
// in a signal wait sets pWaitList = &g_TaktSigWaitList so the existing cancel
// paths (tick timeout, Resume, Suspend, HandOff, Destroy) treat it like any
// kernel-object wait.  TaktWaitListRemove on this empty list is a no-op.
extern TaktKernelWaitList_t g_TaktSigWaitList;

//--- Bitmap helpers ---------------------------------------------
// Must be called inside a critical section.

TAKT_ALWAYS_INLINE void TaktPrioBitmapSet(uint8_t Prio)
{
    g_TaktRunQueue.Bitmap |= (1u << Prio);
}

TAKT_ALWAYS_INLINE void TaktPrioBitmapClear(uint8_t Prio)
{
    g_TaktRunQueue.Bitmap &= ~(1u << Prio);
}

// Returns the highest priority level that has at least one ready thread.
// The idle thread at priority 0 is always ready in normal operation so the
// bitmap is never zero; a zero bitmap returns 0 as a safe fallback because
// CLZ(0) == 32 on ARM and would wrap to 0xFF -> pHead[255] OOB.
TAKT_ALWAYS_INLINE uint8_t TaktPrioBitmapTop(void)
{
    uint32_t bm = g_TaktRunQueue.Bitmap;
    if (bm == 0u)
    {
        return 0u;
    }
    return (uint8_t)(31u - (uint32_t)TAKT_CLZ(bm));
}

//--- UpdateNextThread  cached-top fast path ---------------------
// Re-point g_TaktosCtx.pNextThread at the front of the current top-priority
// queue. One pHead[] lookup, no CLZ in the hot path.
TAKT_ALWAYS_INLINE void TaktUpdateNextThread(void)
{
    g_TaktosCtx.pNextThread = g_TaktRunQueue.pHead[g_TaktRunQueue.TopPri]->pNext;
}

/**
 * @brief	Move a thread to the READY run queue  O(1) insert at tail.
 *
 * Internal scheduler primitive  not for direct application use.
 * Must be called inside a critical section.
 *
 * Incremental pNextThread maintenance:
 *   - higher priority inserted   -> becomes new top, update pNextThread
 *   - same/lower priority insert -> front of current top queue unchanged in
 *                                   the common case, so no global update
 *   - initialization path        -> pNextThread may still be null; update
 *
 * @param	pThread : Thread to make ready.
 */
TAKT_ALWAYS_INLINE void TaktReadyTask(TaktOSThread_t *pThread)
{
    uint8_t pri = pThread->Priority;

    if (g_TaktRunQueue.pHead[pri] == NULL)
    {
        pThread->pNext = pThread;                            // singleton: tail->next = front = itself
        g_TaktRunQueue.pHead[pri] = pThread;
    }
    else
    {
        pThread->pNext = g_TaktRunQueue.pHead[pri]->pNext;   // new->next = old front
        g_TaktRunQueue.pHead[pri]->pNext = pThread;           // old tail->next = new
        g_TaktRunQueue.pHead[pri] = pThread;                  // new tail = new node
    }

    TaktPrioBitmapSet(pri);

    if (g_TaktosCtx.pNextThread == NULL || pri > g_TaktRunQueue.TopPri)
    {
        g_TaktRunQueue.TopPri = pri;
        g_TaktosCtx.pNextThread = g_TaktRunQueue.pHead[pri]->pNext;
    }
}

/**
 * @brief	Remove a thread from the READY run queue and mark it BLOCKED
 *          O(n) splice (unavoidable with singly-linked list).
 *
 * Kept out-of-line (defined in taktos.cpp) because the body is ~120 bytes and
 * contains the predecessor-walk loop for non-singleton priorities. Inlining at
 * every call site would cost ~600 bytes of code across the kernel for a body
 * whose loop is never taken in TM3/TM2 (every priority is singleton there).
 * The fast path is short enough that BL+prologue/epilogue is acceptable.
 *
 * Internal scheduler primitive  not for direct application use.
 * Must be called inside a critical section.
 *
 * Incremental pNextThread maintenance:
 *   - removing non-top priority thread       : no change
 *   - removing current front of top queue    : next front becomes pNextThread
 *   - removing the last thread at top prio   : recompute TopPri once
 *
 * @param	pThread : Thread to block.
 * @return	true on success, false on detected internal scheduler-ring
 *          corruption (pThread->Priority does not match the ring it is
 *          actually queued in).  The kernel reports the failure and
 *          leaves the recovery policy to the caller  halt, log,
 *          drive outputs to a safe state, attempt recovery, etc.
 *          Callers must check the return and propagate up their
 *          public API as TAKTOS_ERR_INVALID so the application sees
 *          a clean error code.
 */
bool TaktBlockTask(TaktOSThread_t *pThread);

/**
 * @brief	Migrate a READY thread between priority queues  IPCP boost / unboost helper.
 *
 * Used by the IPCP mutex path to relocate a thread (typically the currently-
 * running thread) between priority levels when its effective priority changes
 * because of a Lock-time boost or Unlock-time un-boost.  Implemented as
 * BlockTask + Priority assignment + ReadyTask  no State field change because
 * the thread remains in the runnable set.
 *
 * Caller MUST hold the kernel critical section.  No-op if the new priority
 * matches the current one.
 *
 * @param	pThread : Thread to migrate (must currently be in the run queue).
 * @param	newPri  : New priority (1..TAKTOS_MAX_PRI-1).
 * @return	true on success, false if TaktBlockTask detected scheduler-ring
 *          corruption.  Callers must propagate the false return up their
 *          public API so the application can apply its recovery policy.
 */
TAKT_ALWAYS_INLINE bool TaktMigratePriority(TaktOSThread_t *pThread, uint8_t newPri)
{
    if (pThread->Priority == newPri)
    {
        return true;
    }

    if (!TaktBlockTask(pThread))
    {
        return false;
    }
    pThread->Priority = newPri;
    TaktReadyTask(pThread);
    return true;
}

/**
 * @brief	Force a specific thread to run next (HandOff helper).
 *
 * Sets pNextThread so that the named thread is selected on the next context
 * switch, provided no thread of strictly higher priority is already waiting
 * (that case is correct priority scheduling, not a violation  leave it).
 * Called exclusively by @ref TaktOSThreadHandOff.
 * Must be called inside a critical section.
 *
 * @param	pThread : Thread to designate as next-to-run.
 */
TAKT_ALWAYS_INLINE void TaktForceNextThread(TaktOSThread_t *pThread)
{
    if (pThread->Priority >= g_TaktRunQueue.TopPri)
    {
        g_TaktosCtx.pNextThread = pThread;
    }
}

//--- Sleep list -------------------------------------------------

/**
 * @brief	Insert a thread into the ordered sleep list.
 *
 * The sleep list is sorted by WakeTick (ascending).  Called when a thread
 * enters a timed wait.  Must be called inside a critical section.
 *
 * @param	hThread : Thread to insert (WakeTick must already be set).
 */
void TaktSleepListAdd(hTaktOSThread_t hThread);

/**
 * @brief	Remove a thread from the sleep list.
 *
 * Called on timeout expiry or when a blocking kernel object wakes the thread
 * before the deadline.  Must be called inside a critical section.
 *
 * @param	hThread : Thread to remove.
 */
void TaktSleepListRemove(hTaktOSThread_t hThread);


//--- Arch port must implement ----------------------------------------
//
//  TaktOSTickInit    tick source init (weak default = SysTick).
//                     Override in the HAL for any target where the tick
//                     peripheral is not SysTick, or where its input clock
//                     cannot be expressed as a simple ratio of KernClockHz.
//                     Signature is identical regardless of peripheral used.
//  TaktOSCtxSwitch   pend PendSV (ARM) / set CLINT MSIP (RISC-V).
//                     Declared in the arch-specific TaktKernelCore.h /
//                     TaktOSCriticalSection.h header included above.
//  TaktOSStartFirst  launch the first task.  Mechanism is ISA-specific:
//                     ARM bootstraps the first task through PendSV (SVC-free,
//                     so the SVCall vector stays free for a SoftDevice);
//                     RISC-V loads the first frame and executes mret.
//                     Declared in the arch-specific header (not here) so
//                     the call site in taktos.cpp resolves it at link time
//                     without exposing arch-only launch semantics in this file.
//  TaktKernelStackInit   build initial fake exception frame.

/**
 * @brief	Initialize the arch-specific tick source.
 *
 * Weak symbol  the default implementation configures SysTick.  Override in
 * the HAL for targets without SysTick or with a non-standard clock path.
 *
 * @param	KernClockHz  : Input clock of the tick peripheral in Hz (not
 *                        necessarily the CPU frequency).
 * @param	TickHz       : Desired kernel tick rate in Hz.
 * @param	TickClockSrc : Clock path selector (TAKTOS_TICK_CLOCK_PROCESSOR or
 *                        TAKTOS_TICK_CLOCK_REFERENCE).
 * @param	TickPriority : Tick interrupt priority on the TaktOS standard
 *                        priority scale (TAKTOS_PRIORITY_LOWEST(1) ..
 *                        TAKTOS_PRIORITY_CRITICAL(31), higher = more urgent),
 *                        taken from TaktOSCfg_t.TickPriority.  The port
 *                        converts it to the interrupt controller encoding and
 *                        clamps input above TAKTOS_PRIORITY_CRITICAL.
 *                        TAKTOS_TICK_PRIORITY_DEFAULT (0) selects the port
 *                        default.  A port whose tick source has no
 *                        configurable priority ignores this parameter.
 */
void TaktOSTickInit(uint32_t KernClockHz, uint32_t TickHz, TaktOSTickClockSrc_t TickClockSrc,
                    uint32_t TickPriority);

/**
 * @brief	Build the initial fake exception frame on a new thread's stack.
 *
 * Places register values on @p pStackTop so that the first context restore
 * will call @p pThreadFct(pArg) with a valid exception-return state.
 *
 * @param	pStackTop    : Pointer to the top (highest address) of the thread stack.
 * @param	pThreadFct   : Thread entry function.
 * @param	pArg         : Argument passed to the entry function.
 * @return	Updated stack pointer after the fake frame has been pushed.
 */
void *TaktKernelStackInit(void *pStackTop, void (*pThreadFct)(void*), void *pArg);

/* Validate and copy architecture data; no MCU startup or HAL callback.
 * The default accepts ports that need no extra configuration. */
bool TaktKernelConfigure(const TaktOSCfg_t *Cfg);

/**
 * @brief	Bind the kernel exception / trap handlers to an architecture-defined base.
 *
 * Called once from TaktOSInit(). The application / system owns the storage and
 * routing of the exception table. The arch port may patch only the reserved
 * kernel handler slots it uses.
 *
 * @param	HandlerBaseAddr : Architecture-defined handler base address.
 * @return	true if an MPU-aware kernel handler path was bound, false if the
 *          default no-MPU handlers remain active.
 */
bool TaktKernelHandlerAssign(uintptr_t HandlerBaseAddr);

//--- Wait list helpers  shared by semaphore, mutex, and queue -------
// All operate on TaktKernelWaitList_t so call sites store a single typed
// pointer (TaktKernelWaitList_t *pWaitList) instead of TaktOSThread_t **.

/**
 * @brief	Insert a thread into a priority-ordered wait list.
 *
 * The list is kept in descending priority order (highest priority at head).
 * Threads of equal priority are inserted after existing threads of the same
 * priority (FIFO within a priority level).
 * Must be called inside a critical section.
 *
 * @param	pList    : Wait list to insert into.
 * @param	pThread  : Thread to insert.
 */
static inline void TaktWaitListInsert(TaktKernelWaitList_t *pList, TaktOSThread_t *pThread) {
    pThread->pWaitNext = 0;
    TaktOSThread_t **p = &pList->pHead;
    while (*p != 0 && (*p)->Priority >= pThread->Priority)
    {
        p = &(*p)->pWaitNext;
    }
    pThread->pWaitNext = *p;
    *p = pThread;
}

/**
 * @brief	Pop the highest-priority thread from a wait list.
 *
 * Removes and returns the head of the list (highest-priority waiter).
 * Returns NULL if the list is empty.
 * Must be called inside a critical section.
 *
 * @param	pList : Wait list to pop from.
 * @return	Pointer to the removed thread, or NULL if the list is empty.
 */
static inline TaktOSThread_t *TaktWaitListPop(TaktKernelWaitList_t *pList) {
    TaktOSThread_t *t = pList->pHead;
    if (t != 0)
    {
        pList->pHead = t->pWaitNext;
        t->pWaitNext = 0;
    }
    return t;
}

/**
 * @brief	Remove an arbitrary thread from a wait list (O(n)).
 *
 * Used by the tick ISR on timeout expiry to remove a thread from an object's
 * wait list, and by Give/Unlock to cancel a concurrent timed-wait entry.
 * No-op if @p pThread is not in @p pList.
 * Must be called inside a critical section.
 *
 * @param	pList    : Wait list to search.
 * @param	pThread  : Thread to remove.
 */
static inline void TaktWaitListRemove(TaktKernelWaitList_t *pList, TaktOSThread_t *pThread) {
    TaktOSThread_t **p = &pList->pHead;
    while (*p != 0 && *p != pThread)
    {
        p = &(*p)->pWaitNext;
    }
    if (*p == pThread)
    {
        *p = pThread->pWaitNext;
        pThread->pWaitNext = 0;
    }
}


#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __TAKTKERNEL_H__

/**---------------------------------------------------------------------------
@file   TaktKernelTick.h

@brief  Generic RISC-V tick handler declaration for TaktOS

Declares TaktKernelTickHandler, the portable kernel's per-tick entry point.
Application tick integration calls this from its ISR or HAL timer callback.
The HAL does not include this header or call the kernel directly. The standard
CLINT implementation also uses this entry from its trap dispatcher.
----------------------------------------------------------------------------*/
#ifndef __TAKTKERNELTICK_H__
#define __TAKTKERNELTICK_H__

#ifdef __cplusplus
extern "C" {
#endif

void TaktKernelTickHandler(void);

#ifdef __cplusplus
}
#endif

#endif // __TAKTKERNELTICK_H__

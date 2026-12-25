
#include "xil_cache.h"
#include "xil_assert.h"

#include "xstatus.h" // For XST_SUCCESS, XST_FAILURE 

#define DisableDCache() Xil_DCacheDisable()
#define InvalidateDCacheRange(base_addr, length) \
    Xil_DCacheFlushRange(base_addr, length)


#define AssertVoid(expr) Xil_AssertVoid(expr)
#define AssertNonvoid(expr) Xil_AssertNonvoid(expr)


/*
 * Interrupts
*/

#include "xscugic.h"


int SetUpInterruptSystem(XScuGic *XScuGicInstancePtr)
{
	/*
	 * Connect the interrupt controller interrupt handler to the hardware
	 * interrupt handling logic in the ARM processor.
	 */
	Xil_ExceptionRegisterHandler(XIL_EXCEPTION_ID_INT,
								 (Xil_ExceptionHandler)XScuGic_InterruptHandler,
								 XScuGicInstancePtr);
	/*
	 * Enable interrupts in the ARM
	 */
	Xil_ExceptionEnable();
	return XST_SUCCESS;
}
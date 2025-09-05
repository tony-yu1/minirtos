/*
 * k_kernel.c
 *
 *  Created on: May 21, 2025
 *      Author: ronik
 */
#include "common.h"

volatile TCB tcbs[MAX_TASKS];
volatile struct kernel_data kernel_data;

void osKernelInit(void) {
	U32 arg0 = 0, arg1 = 0, retVal = 0;
	SVC_CALL(SVC_CALL_osKernelInit);
}

int osKernelStart(void) {
	U32 arg0 = 0, arg1 = 0, retVal = 0;
	SVC_CALL(SVC_CALL_osKernelStart);

	// returning is an issue on its own. This shouldn't happen! Also handles case where kernel is not initialized
	return RTX_ERR;
}

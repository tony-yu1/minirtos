/*
 * k_mem.c
 *
 *  Created on: June 8, 2025
 *      Author: tonyyu
 */

#include "k_mem.h"
#include "k_task.h"

MBM *free_list_head = (MBM *)0;
MBM *alloc_list_head = (MBM *)0;

U8 mem_initialized = 0;

int k_mem_init(void)
{
	U32 arg0 = 0, arg1 = 0, retVal = 0;
	SVC_CALL(SVC_CALL_memInit);
	return (int) retVal;
}

void *k_mem_alloc(U32 size)
{
	U32 arg0 = 0, arg1 = 0, retVal = 0;
	arg0 = (U32) size;
	SVC_CALL(SVC_CALL_memAlloc);
	return (void *) retVal;
}

int k_mem_dealloc(void *ptr)
{
	U32 arg0 = 0, arg1 = 0, retVal = 0;
	arg0 = (U32) ptr;
	SVC_CALL(SVC_CALL_memDealloc);
	return (int) retVal;
}

int k_mem_count_extfrag(size_t size)
{
	U32 arg0 = 0, arg1 = 0, retVal = 0;
	arg0 = (U32) size;
	SVC_CALL(SVC_CALL_memCountExtfrag);
	return (int) retVal;
}

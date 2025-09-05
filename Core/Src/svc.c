/*
 * common.c
 *
 *  Created on: May 22, 2025
 *      Author: ronik
 */
#include "common.h"
#include "k_task.h"
#include "k_scheduler.h"
#include "k_mem.h"
#include "main.h"

U32 *volatile *yield_stackptr_ptr;
U32 *volatile *start_stackptr_ptr;

U32 arg0, arg1;
U32 retVal;

void scheduleNewTask(U32 *volatile *stackptr_ptr) {
	task_t tid = popFromScheduler();

	kernel_data.current_tid = tid;
	yield_stackptr_ptr = stackptr_ptr;
	start_stackptr_ptr = &tcbs[tid].stackptr;
	tcbs[tid].state = RUNNING;

	SCB->ICSR |= SCB_ICSR_PENDSVSET_Msk; // 1<<28 PendSV set
}

void *memAlloc(U32 size, task_t owner) {
	if (!mem_initialized || size == 0) {
		return NULL;
	}

	// 4‐byte align
	U32 aligned = (size + 3) & ~((U32)3);
	MBM *curr = free_list_head;

	// find first-fit free block
	while (curr && curr->size < aligned) {
		curr = curr->next_free;
	}
	if (!curr) {
		return NULL;
	}

	// split if large enough
	if (curr->size >= aligned + MBM_SIZE + 4) {
		U8 *base = (U8 *)curr;
		MBM *rem = (MBM *)(base + MBM_SIZE + aligned);

		rem->size       = curr->size - aligned - MBM_SIZE;
		rem->owner      = 0;
		rem->free       = 1;
		rem->prev_alloc = rem->next_alloc = NULL;

		// splice into free list
		rem->prev_free = curr->prev_free;
		rem->next_free = curr->next_free;
		if (rem->prev_free) {
			rem->prev_free->next_free = rem;
		} else {
			free_list_head = rem;
		}
		if (rem->next_free) {
			rem->next_free->prev_free = rem;
		}

		curr->size = aligned;
		curr->prev_free = NULL;
		curr->next_free = NULL;
	} else {
		// remove curr from free list
		if (curr->prev_free) {
			curr->prev_free->next_free = curr->next_free;
		} else {
			free_list_head = curr->next_free;
		}
		if (curr->next_free) {
			curr->next_free->prev_free = curr->prev_free;
		}
		curr->prev_free = NULL;
		curr->next_free = NULL;
	}

	// mark allocated
	curr->free  = 0;
	curr->owner = owner;

	// push onto alloc list
	curr->prev_alloc = NULL;
	curr->next_alloc = alloc_list_head;
	if (alloc_list_head) {
		alloc_list_head->prev_alloc = curr;
	}
	alloc_list_head = curr;

	// return user pointer
	return (void *)((U8 *)curr + MBM_SIZE);
}

int memDealloc(void *ptr) {
	U32 heap_start = (U32)&_img_end + 0x200 + NULL_STACK_SIZE;
	U32 heap_end = (U32)&_estack - TOTAL_STACK_SIZE;

	// checks
	if (!mem_initialized) {
		return RTX_ERR;
	}

	if (ptr == NULL) {
		return RTX_OK;
	}

	U32 address = (U32)ptr;

	if (address < heap_start + MBM_SIZE || address >= heap_end) {
		return RTX_ERR;
	}

	// metadata pointer
	MBM *metadata_pointer = (MBM *)(address - MBM_SIZE);

	// must be currently allocated
	if (metadata_pointer->free) {
		return RTX_ERR;
	}

	// must be owned by this task
	if (metadata_pointer->owner != (kernel_data.state != STARTED ? 0 : kernel_data.current_tid)) {
		return RTX_ERR;
	}

	// must be on our alloc_list
	MBM *i;
	for (i = alloc_list_head; i; i = i->next_alloc)
	{
		if (i == metadata_pointer) {
			break;
		}
	}
	if (!i) {
		return RTX_ERR;
	}

	// remove from alloc_list
	if (metadata_pointer->prev_alloc) {
		metadata_pointer->prev_alloc->next_alloc = metadata_pointer->next_alloc;
	}
	else {
		alloc_list_head = metadata_pointer->next_alloc;
	}
	if (metadata_pointer->next_alloc) {
		metadata_pointer->next_alloc->prev_alloc = metadata_pointer->prev_alloc;
	}
	metadata_pointer->prev_alloc = metadata_pointer->next_alloc = NULL;

	// mark as free
	metadata_pointer->free = 1;
	metadata_pointer->owner = 0;

	// insert into free_list
	MBM *prev = NULL, *curr = free_list_head;
	while (curr && curr < metadata_pointer)
	{
		prev = curr;
		curr = curr->next_free;
	}
	metadata_pointer->prev_free = prev;
	metadata_pointer->next_free = curr;
	if (prev) {
		prev->next_free = metadata_pointer;
	}
	else {
		free_list_head = metadata_pointer;
	}
	if (curr) {
		curr->prev_free = metadata_pointer;
	}

	// coalesce w prev block
	if (metadata_pointer->prev_free)
	{
		MBM *left = metadata_pointer->prev_free;
		U8 *left_end = (U8 *)left + MBM_SIZE + left->size;
		if (left_end == (U8 *)metadata_pointer)
		{
			left->size += MBM_SIZE + metadata_pointer->size;
			left->next_free = metadata_pointer->next_free;
			if (metadata_pointer->next_free) {
				metadata_pointer->next_free->prev_free = left;
			}
			metadata_pointer = left;
		}
	}

	// coalesce w next block
	if (metadata_pointer->next_free)
	{
		MBM *right = metadata_pointer->next_free;
		U8 *blk_end = (U8 *)metadata_pointer + MBM_SIZE + metadata_pointer->size;
		if (blk_end == (U8 *)right)
		{
			metadata_pointer->size += MBM_SIZE + right->size;
			metadata_pointer->next_free = right->next_free;
			if (right->next_free) {
				right->next_free->prev_free = metadata_pointer;
			}
		}
	}

	return RTX_OK;
}

void SVC_Handler_memInit(void) {
	if (mem_initialized || (kernel_data.state == UNINITIALIZED))
	{
		retVal = (U32) RTX_ERR;
		return;
	}

	U32 heap_start = (U32)&_img_end + 0x200 + NULL_STACK_SIZE; // + null task
	U32 heap_end = (U32)&_estack - TOTAL_STACK_SIZE;

	// big free block
	MBM *b = (MBM *)heap_start;
	b->size = (heap_end - heap_start) - MBM_SIZE;
	b->owner = 0;
	b->free = 1;
	b->prev_free = NULL;
	b->next_free = NULL;
	b->prev_alloc = NULL;
	b->next_alloc = NULL;

	free_list_head = b;
	alloc_list_head = NULL;
	mem_initialized = 1;

	retVal = (U32) RTX_OK;
	return;
}

int findAvailableMemory(TCB* task) {
	for (task_t tid = 1; tid < MAX_TASKS; tid++) {
		if (tcbs[tid].state == DORMANT) {
			// allocate via our new helper
			void *buf = memAlloc(task->stack_size, tid);
			if (buf == NULL) {
				return RTX_ERR;
			}
			// record the top of the new stack
			task->stack_high = (U32)buf + task->stack_size;
			task->tid        = tid;
			return RTX_OK;
		}
	}
	return RTX_ERR;
}


void SVC_Handler_osKernelInit(void) {
	kernel_data.MSP_INIT_VAL = *(U32**)0x0;
	kernel_data.current_tid = 0;

	for (task_t i = 0; i < MAX_TASKS; i++) {
		tcbs[i].state = DORMANT;
		tcbs[i].tid = i;
	}

	// set bottom of stack
	kernel_data.total_stack_low = (U32)kernel_data.MSP_INIT_VAL - MAIN_STACK_SIZE;
//	kernel_data.total_stack_low = (U32)kernel_data.MSP_INIT_VAL - MAIN_STACK_SIZE - NULL_STACK_SIZE;

	// set interrupt priorities

//	HAL_NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);
//	HAL_NVIC_SetPriority(SVCall_IRQn,  1, 0);   // SVC: high priority for OS calls
//	HAL_NVIC_SetPriority(SysTick_IRQn, 8, 0);   // SysTick: your tick / deadline updates
//	HAL_NVIC_SetPriority(PendSV_IRQn,  5, 0);  // PendSV: lowest preemption priority

	SHPR2 = (SHPR2 & ~(0xFFU << 24)) | (0xD0U << 24); //SVC is highest priority (lowest number)
//	SHPR3 = (SHPR3 & ~((0xFFU << 24) | (0xFFU << 16)))   // Clear SysTick and PendSV
//	       | (0xF0U << 24)                               // SysTick = 0xF0
//	       | (0xE0U << 16);                              // PendSV = 0xE0
//
	SHPR3 = (SHPR3 & ~(0xFFU << 16)) | (0xE0U << 16); //PendSV is in the middle
	SHPR3 = (SHPR3 & ~(0xFFU << 24)) | (0xF0U << 24); //SysTick is lowest priority (highest number)

	kernel_data.state = INITIALIZED;

	SVC_Handler_memInit();
	// create null task
	tcbs[TID_NULL].ptask = NULL_TASK;
//	tcbs[TID_NULL].stack_high = ((U32)kernel_data.MSP_INIT_VAL) - MAIN_STACK_SIZE; // TODO
	tcbs[TID_NULL].stack_size = NULL_STACK_SIZE;
	tcbs[TID_NULL].deadline = 0;
	tcbs[TID_NULL].time_remaining = tcbs[TID_NULL].deadline;

	tcbs[TID_NULL].stack_high = (U32)&_img_end + 0x200 + tcbs[TID_NULL].stack_size;

	// setup stack for null task
	U32 *stackptr = (U32*)tcbs[TID_NULL].stack_high;

	*(--stackptr) = 1<<24; //This is xPSR, should be Thumb mode
	*(--stackptr) = (U32)tcbs[TID_NULL].ptask; //the function name
	for (int i = 0; i < 14; i++) {
		*(--stackptr) = 0xA; //An arbitrary number
	}
	tcbs[TID_NULL].stackptr = stackptr;

	// set null task state
	tcbs[TID_NULL].state = READY;

}

void SVC_Handler_osKernelStart(void) {
	if (kernel_data.state != INITIALIZED) {
		return;
	}

	// reset timers
	for (task_t i = 0; i < MAX_TASKS; i++) {
		if (tcbs[i].state != DORMANT) {
			tcbs[i].time_remaining = tcbs[i].deadline;
		}
	}

	kernel_data.state = STARTED;

	scheduleNewTask(0);
}

int createTask(int deadline, TCB* task) {

	// check for min stack size
	if (task->stack_size < STACK_SIZE) {
		return RTX_ERR;
	}

	// update task->tid and task->stack_high
	if (findAvailableMemory(task) == RTX_ERR) {
		return RTX_ERR;
	}

	// invalid deadline
	if (deadline <= 0){
		return RTX_ERR;
	}

	task_t tid = task->tid;

	// copy relevant TCB fields (ptask and stack_size)
	tcbs[tid].ptask = task->ptask;
	tcbs[tid].stack_size = task->stack_size;

	// set tid
	tcbs[tid].tid = tid;

	// set stack_high
	tcbs[tid].stack_high = task->stack_high;

	// set default deadline
	tcbs[tid].deadline = deadline;

	// set time remaining
	tcbs[tid].time_remaining = tcbs[tid].deadline;

	// TODO: "In the case where this function is called by a running task, if the newly created task has a sooner deadline than the currently-executing task, this function must trigger a task switch to the newly created task."
	task_t old_tid = kernel_data.current_tid;
	if (tcbs[old_tid].state == RUNNING) {
		if (tcbs[tid].time_remaining < tcbs[old_tid].time_remaining) {
			tcbs[old_tid].state = READY;
			scheduleNewTask(&tcbs[old_tid].stackptr);
		}
	}

	// set state
	tcbs[tid].state = READY;

	// setup stack
	U32 *stackptr = (U32*)tcbs[tid].stack_high;

	*(--stackptr) = 1<<24; //This is xPSR, should be Thumb mode
	*(--stackptr) = (U32)tcbs[tid].ptask; //the function name
	for (int i = 0; i < 14; i++) {
		*(--stackptr) = 0xA; //An arbitrary number
	}
	tcbs[tid].stackptr = stackptr;

	return RTX_OK;
}

void SVC_Handler_osCreateTask(void) {
	TCB *task = (TCB *) arg0;
	retVal = (U32) createTask(DEFAULT_DEADLINE, task);
	return;
}

void SVC_Handler_osYield(void) {
	task_t tid = kernel_data.current_tid;
	tcbs[tid].time_remaining = tcbs[tid].deadline;
	tcbs[tid].state = READY;

	scheduleNewTask(&tcbs[tid].stackptr);
}

void SVC_Handler_osTaskExit(void) {
	task_t tid = kernel_data.current_tid;
	tcbs[tid].state = DORMANT;
	memDealloc((void *)(tcbs[tid].stack_high - tcbs[tid].stack_size));

	scheduleNewTask(0);
}

void SVC_Handler_osTaskInfo(void) {
	task_t TID = (task_t) arg0;
	TCB *task_copy = (TCB *) arg1;

	if (TID >= MAX_TASKS) {
		retVal = (U32) RTX_ERR;
		return;
	}

	if (tcbs[TID].state == DORMANT) {
		retVal = (U32) RTX_ERR;
		return;
	}

	*task_copy = tcbs[TID];
	retVal = (U32) RTX_OK;
	return;
}

void SVC_Handler_osGetTID(void) {
	if (kernel_data.state != STARTED){
		retVal = (U32) 0;
		return;
	}
	retVal = (U32) kernel_data.current_tid;
	return;
}



void SVC_Handler_memAlloc(void) {
	U32 size = (U32) arg0;
	retVal = (U32) memAlloc(size, kernel_data.state != STARTED ? 0 : kernel_data.current_tid);
	return;
}

void SVC_Handler_memDealloc(void) {
	void *ptr = (void *) arg0;

	retVal = (U32) memDealloc(ptr);
	return;
}

void SVC_Handler_memCountExtfrag(void) {
	size_t size = (size_t) arg0;

	if (!mem_initialized)
	{
		// no free blocks yet
		retVal = (U32) 0;
		return;
	}

	int count = 0;

	for (MBM *curr = free_list_head; curr != NULL; curr = curr->next_free)
	{
		size_t region = (size_t)MBM_SIZE + (size_t)curr->size;
		if (region < size)
		{
			count++;
		}
	}
	retVal = (U32) count;
	return;
}

void SVC_Handler_osSleep(void) {
	int timeInMs = (int) arg0;
	task_t tid = kernel_data.current_tid;
	tcbs[tid].state = SLEEPING;
	tcbs[tid].time_remaining = timeInMs;

	scheduleNewTask(&tcbs[tid].stackptr);
}

void SVC_Handler_osPeriodYield(void) {
	task_t tid = kernel_data.current_tid;
	tcbs[tid].state = SLEEPING;

	scheduleNewTask(&tcbs[tid].stackptr);
}

void SVC_Handler_osSetDeadline(void) {
	int deadline = (int) arg0;
	task_t TID = (task_t) arg1;

	if (!(deadline > 0 && TID > 0 && TID < MAX_TASKS && tcbs[TID].state == READY)) {
		retVal = (U32) RTX_ERR;
		return;
	}

	tcbs[TID].deadline = deadline;
	// TODO: CONFIRM, is setting deadline also mean reset timer?
	tcbs[TID].time_remaining = tcbs[TID].deadline;

	// TODO: "It is possible for this funcƟon to cause a pre-empƟve context switch in the following scenario: ..."
	task_t old_tid = kernel_data.current_tid;
	if (tcbs[old_tid].state == RUNNING) {
		if (tcbs[TID].time_remaining < tcbs[old_tid].time_remaining) {
			tcbs[old_tid].state = READY;
			scheduleNewTask(&tcbs[old_tid].stackptr);
		}
	}

	retVal = (U32) RTX_OK;
	return;
}

void SVC_Handler_osCreateDeadlineTask(void) {
	int deadline = (int) arg0;
	TCB *task = (TCB *) arg1;

	retVal = (U32) createTask(deadline, task);
	return;
}

void SVC_Handler_Main( unsigned int *svc_args )
{
  unsigned int svc_number;

  /*
  * Stack contains:
  * r0, r1, r2, r3, r12, r14, the return address and xPSR
  * First argument (r0) is svc_args[0]
  */
  svc_number = ( ( char * )svc_args[ 6 ] )[ -2 ] ;

  arg0 = svc_args[0];
  arg1 = svc_args[1];

  switch( svc_number )
  {
    case 0:  /* EnablePrivilegedMode */
		__set_CONTROL( __get_CONTROL( ) & ~CONTROL_nPRIV_Msk ) ;
		break;
    case SVC_CALL_osKernelInit:
    	SVC_Handler_osKernelInit();
		break;
    case SVC_CALL_osKernelStart:
    	SVC_Handler_osKernelStart();
		break;
    case SVC_CALL_osCreateTask:
    	SVC_Handler_osCreateTask();
    	break;
    case SVC_CALL_osYield:
    	SVC_Handler_osYield();
    	break;
    case SVC_CALL_osTaskExit:
    	SVC_Handler_osTaskExit();
    	break;
    case SVC_CALL_osTaskInfo:
    	SVC_Handler_osTaskInfo();
		break;
    case SVC_CALL_osGetTID:
    	SVC_Handler_osGetTID();
        break;
    case SVC_CALL_memInit:
    	SVC_Handler_memInit();
    	break;
    case SVC_CALL_memAlloc:
		SVC_Handler_memAlloc();
		break;
    case SVC_CALL_memDealloc:
    	SVC_Handler_memDealloc();
    	break;
    case SVC_CALL_memCountExtfrag:
    	SVC_Handler_memCountExtfrag();
    	break;
    case SVC_CALL_osSleep:
    	SVC_Handler_osSleep();
    	break;
    case SVC_CALL_osPeriodYield:
    	SVC_Handler_osPeriodYield();
    	break;
    case SVC_CALL_osSetDeadline:
    	SVC_Handler_osSetDeadline();
    	break;
    case SVC_CALL_osCreateDeadlineTask:
    	SVC_Handler_osCreateDeadlineTask();
    	break;
    default:    /* unknown SVC */
    	break;
  }

  svc_args[0] = retVal;
}

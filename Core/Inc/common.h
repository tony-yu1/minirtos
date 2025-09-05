/*
 * common.h
 *
 *  Created on: Jan 5, 2024
 *      Author: nexususer
 *
 *      NOTE: If you feel that there are common
 *      C functions corresponding to this
 *      header, then any C functions you write must go into a corresponding c file that you create in the Core->Src folder
 */

#ifndef INC_COMMON_H_
#define INC_COMMON_H_

typedef unsigned int U32;
typedef unsigned short U16;
typedef char U8;

#define TID_NULL 0 //predefined Task ID for the NULL task
#define MAX_TASKS 16 //maximum number of tasks in the system
#define STACK_SIZE 0x200 //min. size of each task’s stack
#define DORMANT 0 //state of terminated task
#define READY 1 //state of task that can be scheduled but is not running
#define RUNNING 2 //state of running task
#define SLEEPING 3 //state of sleeping task (blocked on a timer)

extern U32 _Min_Stack_Size; // extern from ld
#define TOTAL_STACK_SIZE ((U32)&_Min_Stack_Size) // TODO: THIS IS NEW AND UNTESTED, CHECK!

extern char _img_end;
extern char _estack;

#define INT_MAX 0x7FFFFFFF

#define SHPR2 (*((volatile uint32_t*)0xE000ED1C)) //SVC is bits 31-28
#define SHPR3 (*((volatile uint32_t*)0xE000ED20)) //SysTick is bits 31-28, and PendSV is bits 23-20

//#define TOTAL_STACK_SIZE 0x4000
#define MAIN_STACK_SIZE 0x400 // randomly chose, try upping if something goes wrong
#define NULL_STACK_SIZE STACK_SIZE

#define RTX_OK 0
#define RTX_ERR -1

#define DEFAULT_DEADLINE 5

// SVC Calls setup
#define SVC_CALL(num) __asm volatile   ("mov r0, %2\n" \
										"mov r1, %3\n" \
										"svc %1\n" \
										"mov %0, r0" \
										: "=r" (retVal) \
										: "I" (num), "r" (arg0), "r" (arg1) \
										: "r0", "r1")
#define SVC_CALL_osKernelInit 1
#define SVC_CALL_osKernelStart 2
#define SVC_CALL_osCreateTask 3
#define SVC_CALL_osYield 4
#define SVC_CALL_osTaskExit 5
#define SVC_CALL_osTaskInfo 6
#define SVC_CALL_osGetTID 7
#define SVC_CALL_memInit 8
#define SVC_CALL_memAlloc 9
#define SVC_CALL_memDealloc 10
#define SVC_CALL_memCountExtfrag 11
#define SVC_CALL_osSleep 12
#define SVC_CALL_osPeriodYield 13
#define SVC_CALL_osSetDeadline 14
#define SVC_CALL_osCreateDeadlineTask 15

typedef unsigned int task_t;
typedef struct task_control_block{
	void (*ptask)(void* args); //entry address
	U32 stack_high; //starting address of stack (high address)
	task_t tid; //task ID
	U8 state; //task's state
	U16 stack_size; //stack size. Must be a multiple of 8
	//your own fields at the end
	U32 *stackptr;
	int deadline;
	int time_remaining;
}TCB;


enum kernel_state {
	UNINITIALIZED = 0,
	INITIALIZED,
	STARTED
};

struct kernel_data{
	U32 *MSP_INIT_VAL;
	U32 total_stack_low;
	enum kernel_state state;
	U32 *current_stackptr;
	task_t current_tid;
};

typedef struct memory_block_metadata {
    U32 size; // usable memory (bytes)
    task_t owner; // 0 = kernel, else TID
    struct memory_block_metadata *prev_free, *next_free, *prev_alloc, *next_alloc;
    U8 free; // 1 if on free list, else 0
} MBM;

void osKernelInit(void);
int osKernelStart(void);

extern volatile struct kernel_data kernel_data;
extern volatile TCB tcbs[];

#endif /* INC_COMMON_H_ */

/*
 * k_task.c
 *
 *  Created on: May 21, 2025
 *      Author: ronik
 */

#include "common.h"
#include "k_task.h"

int osCreateTask(TCB* task) { // caller never blocks but can be pre-empted
	U32 arg0 = 0, arg1 = 0, retVal = 0;
	arg0 = (U32) task;
	SVC_CALL(SVC_CALL_osCreateTask);
	return (int) retVal;
}

void osYield(void) {
	U32 arg0 = 0, arg1 = 0, retVal = 0;
	SVC_CALL(SVC_CALL_osYield);
}

int osTaskExit(void) {
	U32 arg0 = 0, arg1 = 0, retVal = 0;
	SVC_CALL(SVC_CALL_osTaskExit);
	return RTX_ERR;
}

int osTaskInfo(task_t TID, TCB* task_copy) {
	U32 arg0 = 0, arg1 = 0, retVal = 0;
	arg0 = (U32) TID;
	arg1 = (U32) task_copy;
	SVC_CALL(SVC_CALL_osTaskInfo);
	return (int) retVal;
}

task_t osGetTID (void) {
	U32 arg0 = 0, arg1 = 0, retVal = 0;
	SVC_CALL(SVC_CALL_osGetTID);
	return (task_t) retVal;
}

void osSleep(int timeInMs) {
	U32 arg0 = 0, arg1 = 0, retVal = 0;
	arg0 = (U32) timeInMs;
	SVC_CALL(SVC_CALL_osSleep);
}

void osPeriodYield() {
	U32 arg0 = 0, arg1 = 0, retVal = 0;
	SVC_CALL(SVC_CALL_osPeriodYield);
}

int osSetDeadline(int deadline, task_t TID) {
	U32 arg0 = 0, arg1 = 0, retVal = 0;
	arg0 = (U32) deadline;
	arg1 = (U32) TID;
	SVC_CALL(SVC_CALL_osSetDeadline);
	return (int) retVal;
}

int osCreateDeadlineTask(int deadline, TCB* task) {
	U32 arg0 = 0, arg1 = 0, retVal = 0;
	arg0 = (U32) deadline;
	arg1 = (U32) task;
	SVC_CALL(SVC_CALL_osCreateDeadlineTask);
	return (int) retVal;
}

void NULL_TASK(void *) {
	while (1) {
		osYield();
	}
}

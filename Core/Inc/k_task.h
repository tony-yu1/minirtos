/*
 * k_task.h
 *
 *  Created on: Jan 5, 2024
 *      Author: nexususer
 *
 *      NOTE: any C functions you write must go into a corresponding c file that you create in the Core->Src folder
 */

#ifndef INC_K_TASK_H_
#define INC_K_TASK_H_

void NULL_TASK(void *);

int osCreateTask(TCB* task);
void osYield(void);
int osTaskExit(void);
int osTaskInfo(task_t TID, TCB* task_copy);
task_t osGetTID (void);
void osSleep(int timeInMs);
void osPeriodYield();
int osSetDeadline(int deadline, task_t TID);
int osCreateDeadlineTask(int deadline, TCB* task);

#endif /* INC_K_TASK_H_ */

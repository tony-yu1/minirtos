/*
 * k_scheduler.c
 *
 *  Created on: May 25, 2025
 *      Author: ronik
 */

#include "k_scheduler.h"

task_t popFromScheduler(){
	task_t task = TID_NULL;
	int lowest_timer = INT_MAX;

    for (int i = 1; i < MAX_TASKS; i ++){
        if (tcbs[i].state == READY){
            if (tcbs[i].time_remaining < lowest_timer){
                task = tcbs[i].tid;
                lowest_timer = tcbs[i].time_remaining;
            } else if (tcbs[i].time_remaining == lowest_timer){
                task = (tcbs[i].tid < task) ? tcbs[i].tid : task;
            }
        }
    }

    return task;
}

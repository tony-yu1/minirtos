/*
 * k_mem.h
 *
 *  Created on: Jan 5, 2024
 *      Author: nexususer
 *
 *      NOTE: any C functions you write must go into a corresponding c file that you create in the Core->Src folder
 */

#ifndef INC_K_MEM_H_
#define INC_K_MEM_H_

#include "common.h"
#include <stddef.h>

#define MBM_SIZE ((U32)sizeof(MBM))

extern MBM *free_list_head;
extern MBM *alloc_list_head;

extern U8 mem_initialized;

int   k_mem_init(void);

void* k_mem_alloc(U32 size);
int   k_mem_dealloc(void* ptr);
int   k_mem_count_extfrag(size_t size);

#endif /* INC_K_MEM_H_ */

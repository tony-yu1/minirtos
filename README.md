# minirtos

A real-time kernel I built as a pet project to explore how an RTOS actually works on ARM — scheduling, context switches, syscalls, and a simple heap — without leaning on FreeRTOS or similar.

It targets the **NUCLEO-F401RE** (STM32F401RE, Cortex-M4 @ 84 MHz). Kernel logic lives under `Core/`; `Drivers/` is STM32 HAL/CMSIS from CubeMX for clocks, UART, and startup.

---

## What it does

Application code talks to the kernel only through **SVC** (supervisor calls). Handlers run in privileged mode, update task control blocks, and pend **PendSV** for the actual context switch. PendSV saves/restores `r4–r11` on the **PSP** in assembly (`pendsv_handler.s`) — the standard Cortex-M RTOS approach.

Scheduling is **earliest-deadline-first (EDF)**. Each task has a `deadline` (period in ms) and `time_remaining` countdown. On every **SysTick** (1 ms), timers decrement; when a task’s timer hits zero or a sleeping task wakes up, the kernel picks the ready task with the smallest `time_remaining` (tie-break: lower task ID). That can preempt the currently running task.

There is a **NULL task** (TID 0) that only runs when nothing else is ready.

Memory is a single **heap** between `_img_end` and the reserved main stack. Task stacks and `k_mem_alloc` requests come from the same pool: first-fit allocation, splitting, coalescing on free, with per-task ownership on dealloc.

`main.c` runs a quick demo — two deadline tasks printing over UART so you can watch preemption on the serial port.

---

## Hardware

| | |
|---|---|
| Board | [NUCLEO-F401RE](https://www.st.com/en/evaluation-tools/nucleo-f401re.html) |
| MCU | STM32F401RET6 — 512 KB flash, 96 KB RAM |
| Console | USART2 @ 115200 (ST-LINK VCP) |
| Toolchain | STM32CubeIDE, `arm-none-eabi-gcc` |

---

## Features

**Scheduling & tasks**
- Up to 16 tasks (`MAX_TASKS`), states: dormant, ready, running, sleeping
- Preemptive EDF on SysTick; cooperative `osYield`
- `osCreateTask` / `osCreateDeadlineTask`, `osSetDeadline`, `osSleep`, `osPeriodYield`
- `osTaskExit`, `osTaskInfo`, `osGetTID`

**Cortex-M integration**
- SVC dispatch table in `svc.c` (`SVC_Handler_Main`)
- PendSV context switch; SVC > PendSV > SysTick interrupt priorities
- Synthetic stack frames for new tasks (xPSR, PC, registers)

**Memory**
- `k_mem_init`, `k_mem_alloc`, `k_mem_dealloc`, `k_mem_count_extfrag`
- Task stacks allocated from heap at create, freed on exit

**Board support**
- CubeMX project (`minirtos.ioc`), `printf` over UART in `util.c`

---

## How a context switch works

1. Task (or SysTick) triggers an API → **SVC** runs the kernel handler.
2. Handler updates TCBs, calls `scheduleNewTask()`, sets PendSV pending.
3. **PendSV** saves outgoing PSP, loads incoming task’s stack pointer, returns into the new task.

New tasks never return through `main` — `osKernelStart()` jumps into the first scheduled task and the idle loop in `main` is dead code after that.

---

## Project layout

```
minirtos/
├── Core/
│   ├── Inc/          common.h, k_task.h, k_mem.h, …
│   └── Src/
│       ├── main.c              demo tasks
│       ├── svc.c               SVC handlers, heap, scheduling glue
│       ├── k_scheduler.c       EDF picker (popFromScheduler)
│       ├── k_task.c / k_kernel.c / k_mem.c   API → SVC wrappers
│       ├── pendsv_handler.s    context switch
│       ├── svc_handler.s       SVC entry
│       └── stm32f4xx_it.c      SysTick deadline ticks
├── Drivers/                    HAL + CMSIS
├── STM32F401RETX_FLASH.ld
└── minirtos.ioc
```

Worth reading first: `common.h`, `svc.c`, `pendsv_handler.s`, `stm32f4xx_it.c`.

---

## API overview

| | |
|---|---|
| `osKernelInit()` | Init TCBs, heap, NULL task, interrupt priorities |
| `osKernelStart()` | Start scheduler (does not return) |
| `osCreateDeadlineTask(deadline, TCB*)` | Create task with period in ms |
| `osYield()` / `osSleep(ms)` / `osPeriodYield()` | Yield or block |
| `osTaskExit()` | End current task, free stack |
| `k_mem_alloc(size)` / `k_mem_dealloc(ptr)` | Heap allocate / free |

See `k_task.h` and `k_mem.h` for the full list. `TCB` in `common.h` holds entry point, stack, TID, state, deadline, and `time_remaining`.

---

## Build & run

1. Clone and import in STM32CubeIDE:
   ```bash
   git clone https://github.com/tony-yu1/minirtos.git
   ```
   **File → Import → Existing Projects into Workspace** → repo root.

2. **Project → Build Project** (Debug config → `Debug/minirtos.elf`).

3. **Run → Debug** with the NUCLEO connected over USB.

4. Open the ST-LINK serial port at **115200** — demo tasks print interleaved lines like `other` / `stall` and incrementing counters.

Optional: from `Debug/`, run `make -j` if the CubeIDE toolchain is on your PATH.

---

## Adding a task

```c
void MyTask(void *arg) {
    (void)arg;
    while (1) {
        // your work
        osPeriodYield();
    }
}

// in main, after HAL_Init, clock, GPIO, USART2:
osKernelInit();
k_mem_init();

TCB t;
t.stack_size = STACK_SIZE;   // min 0x200, multiple of 8
t.ptask = MyTask;
osCreateDeadlineTask(10, &t);  // 10 ms period

osKernelStart();
```

Call `osKernelInit()` before creating tasks, then `osKernelStart()` to enter the scheduler. Don’t return from a task entry — use `osTaskExit()` if you need to tear one down. `printf` works for debugging but isn’t safe across preemption without your own locking.

Useful `#define`s in `common.h`: `MAX_TASKS` (16), `STACK_SIZE` (0x200), `DEFAULT_DEADLINE` (5).

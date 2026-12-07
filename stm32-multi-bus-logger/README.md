# STM32 FreeRTOS Multi-Bus Telemetry & Data Logger

## 1. Project Outline

- **Goal:** Build a modular embedded gateway on an STM32 microcontroller using **FreeRTOS**, **I2C**, **SPI**, and **UART** that polls sensors, logs structured records to non-volatile SPI memory, streams telemetry, and handles serial CLI commands without blocking real-time sampling.
- **Core Peripherals:**
  - **I2C (`I2C1`):** Reads sensor identification and periodic telemetry samples.
  - **SPI (`SPI1` + GPIO `CS`):** Reads JEDEC ID, writes sequential log records (with sector erase / page boundary handling), and reads back stored entries.
  - **UART (`USART2`):** Streams key-value telemetry lines and processes ASCII commands (`STATUS`, `READ`, `ERASE`).
- **FreeRTOS Architecture:**
  - **Sensor Task:** Runs on a fixed period (`vTaskDelayUntil`), polls I2C with bounded retries, updates health flags, and pushes samples into a FreeRTOS queue.
  - **Logger / Uplink Task:** Pops samples from the queue, writes log entries to SPI flash under a SPI mutex, and prints telemetry lines under a UART mutex.
  - **CLI Task:** Wakes via task notification when a line arrives over UART RX, executes commands (`STATUS`, `READ`, `ERASE`), and replies under the UART mutex.
  - **Synchronization & Diagnostics:** Queue (drop-oldest on full), mutexes (`SPI`, `UART`), event group (bus/subsystem health & fault bits), retry/error counters, and stack high-water-mark checks.

## 2. Flow Diagram (Data & Control Flow)

```text
+-----------------------------------------------------------------------+
|                       STM32 + FreeRTOS Scheduler                      |
|                                                                       |
|  [vSensorTask] (periodic vTaskDelayUntil)                             |
|       |                                                               |
|       +---> I2C1 (bounded retries) ---> Sensor Read / ID              |
|       |                                                               |
|       +---> EventGroup (I2C_OK / ERR bits)                            |
|       |                                                               |
|       +---> xQueueSend (drop-oldest if full)                          |
|                 |                                                     |
|                 v                                                     |
|         [sample_queue]                                                |
|                 |                                                     |
|                 v                                                     |
|  [vUplinkTask] (xQueueReceive)                                        |
|       |                                                               |
|       +---> spi_mutex  ---> SPI1 + CS ---> Flash Log Write / Readback |
|       |                                                               |
|       +---> uart_mutex ---> USART2 TX ---> Key-Value Telemetry Line   |
|                                                                       |
|  [USART2 RX ISR] ---> ring/line buffer ---> xTaskNotifyGiveFromISR    |
|                                                    |                  |
|                                                    v                  |
|  [vCliTask] (ulTaskNotifyTake) ---> STATUS / READ / ERASE             |
|       |                                                               |
|       +---> spi_mutex (for READ / ERASE)                              |
|       +---> uart_mutex (for command response)                         |
+-----------------------------------------------------------------------+

## 3. End-to-End Implementation Cycle (From Scratch to Start)

  - **Hardware & Pinout Planning:** Pick your STM32 board/MCU, assign I2C1 (SCL/SDA + pull-ups), 
    SPI1 (SCK/MISO/MOSI + dedicated CS GPIO), and USART2 (TX/RX + virtual COM/USB-UART), and verify voltage levels.

  - **CubeMX / Clock & Peripheral Setup:** Configure system clock, I2C1 (100 kHz or 400 kHz), 
    SPI1 (mode/prescaler matching your flash/FRAM), USART2 (115200 8N1 with RX interrupt enabled), 
    and FreeRTOS (CMSIS_V2 or FreeRTOS native with proper Cortex-M interrupt priorities).

  - **Core Bus Driver Layer (bus_logger.h / bus_logger.c):** Implement low-level I2C read with bounded retry, 
    SPI CS assertion + JEDEC ID / flash record read/write/erase helpers, UART line/key-value formatting, and command parser (STATUS, READ, ERASE).

  - **RTOS Task & Sync Layer (rtos_logger.h / rtos_logger.c):** Create the queue, SPI/UART mutexes, event group, 
    and vSensorTask, vUplinkTask, and vCliTask, plus wire the UART RX ISR notification hook.

  - **Startup & Scheduler Bring-Up (main.c):** Initialize HAL and peripherals, call rtos_logger_init(...), 
    start vTaskStartScheduler(), and verify task execution, stack watermarks, and bus recovery.

  - **Hardware Verification & Stress Testing:** Test normal periodic logging, STATUS / READ / ERASE commands over serial, 
    bus disconnect/NACK fault recovery, and queue overflow behavior under bursty loads.

# ARCHITECTURE

## System Overview

Omnidirectional 4-wheel rover, teleoperated from a game controller. The **controller** firmware runs on an **STM32G474RBT3** (Cortex-M4F, 170 MHz, FreeRTOS, CMSIS-RTOS v2). A separate **nRF52840** (Zephyr, not yet started) owns the wireless link and bridges operator commands to the STM32 over UART. The STM32 owns all real-time work: 4 motor PWM outputs, 4 quadrature encoders, the IMU, a 1 kHz PID control loop, battery monitoring, status LEDs, and a link-loss failsafe.

Processor roles: STM32 = real-time controller of the rover; nRF = comms coprocessor for the radio. They are peers exchanging messages over UART, not a master/slave pair.

## Hardware-to-Firmware Map

| Peripheral / Pins | Signal | Owner (module) | Notes |
|---|---|---|---|
| **TIM1** CH1–4 (PC0, PC1, PA10, PC3) | Motor PWM | motor driver (L1) | 20 kHz, ARR 8499, PSC 0. Advanced timer. |
| **TIM8** CH1–4 (PC6, PC7, PC8, PC9) | Motor PWM | motor driver (L1) | 20 kHz, ARR 8499, PSC 0. Advanced timer. |
| **TIM2** CH1/2 (PA0, PA1) | Encoder M1 | encoder (L1) | Encoder mode TI12 (x4). **32-bit** counter. |
| **TIM3** CH1/2 (PB4, PA4) | Encoder M2 | encoder (L1) | Encoder mode TI12 (x4). 16-bit. |
| **TIM4** CH1/2 (PA11, PA12) | Encoder M3 | encoder (L1) | Encoder mode TI12 (x4). 16-bit. |
| **TIM20** CH1/2 (PB2, PC2) | Encoder M4 | encoder (L1) | Encoder mode TI12 (x4). 16-bit. Advanced timer used as counter. |
| **TIM7** | 1 kHz PID tick | control loop (L2, ISR) | PSC 3, ARR 42499 → 170 MHz/4/42500 = 1000 Hz. |
| **TIM6** | FreeRTOS timebase | kernel | Replaces SysTick as the RTOS tick source. |
| **SPI1** (PA5 SCK, PA6 MISO, PA7 MOSI, PA8 CS) | IMU (LSM6DSO) | imu (L1) | Master, Mode 3 (CPOL=1/CPHA=2E), 5.3 Mbit/s. CS is manual GPIO (PA8). RX DMA1_Ch2, TX DMA1_Ch3 (both NORMAL mode). |
| **UART4** (PC10 TX, PC11 RX) | Link to nRF52840 | comms (L4) | 115200 8N1. RX via DMA1_Ch1 (circular) + IDLE interrupt. TX via DMA. |
| **ADC1_IN11** (PB12) | Battery voltage | battery monitor | 6S pack via 100k/10k divider (11:1) + 100nF. Sampling 640.5 cycles. |
| **PC13** EXTI (falling) | `BLE_Conn_nRF` link status | failsafe | Driven by nRF. Falling edge = link lost → stop rover. |
| **PB3** EXTI3 (rising) | `IMU_INT1` (data-ready) | imu | Paces IMU sampling. Rising edge pairs with LSM6DSO active-high INT default. |
| **PB1** EXTI1 (rising) | `IMU_INT2` (crash / high-g) | imu / failsafe | Programmable impact detect. 50 ms debounce. |
| **PC5 / PB10 / PB11 / PB13** EXTI (falling) | `nFAULT1..4` (inputs) | motor driver | DRV8256P fault flags, active low. |
| **PC4 / PB0 / PB14 / PB15** | `nSLEEP1..4` (outputs) | motor driver | DRV8256P enable/sleep. |
| **PA2 / PA3 / PA9 / PB5 / PB6** | LEDs Red/Green/Yellow/Orange/Blue | status | Push-pull outputs. |

### DRV8256P control mode (EE-defined hardware)
IN/IN (dual-PWM) mode: each motor uses **two** PWM channels. Forward = PWM on IN1, IN2 low; reverse = PWM on IN2, IN1 low. Per-motor IN1/IN2 to TIM1/TIM8 channel assignment is derived from the board routing, not from the `.ioc`.

### Clock tree (EE-defined crystal, firmware-defined PLL)
8 MHz HSE crystal (PF0/PF1) → PLL (M=/2, N=×85, R=/2) → **SYSCLK 170.00 MHz**. AHB/APB prescalers = /1, so all timers see 170 MHz (no APB x2 multiplier in play). VCO in 4 MHz, VCO out 340 MHz.

## Execution Model & Data Flow

```
   OPERATOR (xbox controller)
        │ Bluetooth
        ▼
┌───────────────────────────────────────────────────────────┐
|  nRF52840 (Zephyr)            [NOT YET IMPLEMENTED]       |
└───────────────────────────────────┬───────────────────────┘
    ▲                               | UART4 115200 8N1 (RX: DMA circular + IDLE; TX: DMA)
    | telemetry cmd frames (up)     ▼
┌───┴───────────────────────────────────────────────────────┐
│ STM32G474  (FreeRTOS)                                     │
│                                                           │
│  TIM7 ISR @ 1 kHz  (PID, kernel-blind — no RTOS calls)    │
│    read 4 encoder CNT → delta → velocity                  │
│    read latest IMU snapshot (std::atomic ptr)             │
│    read latest wheel targets (std::atomic ptr)            │
│    4× PID → write TIM1/TIM8 CCRs                          │
│                                                           │
│  EXTI PC13 (BLE link lost)  → failsafe: zero targets      │
│  EXTI PB1  (IMU crash/INT2) → set flag (50 ms debounce)   │
│  EXTI PB3  (IMU DRDY/INT1)  → signal IMU task             │
│  EXTI nFAULTx               → latch wheel faulty          │
│                                                           │
│  Tasks (FreeRTOS):                                        │
│    IMU task     : SPI1 full-duplex DMA read on DRDY       │
│                   → publish snapshot (atomic swap)        │
│    comms task   : parse UART ring buffer → wheel targets; │
│                   serialize state → UART4 TX (telemetry)  │
│    battery      : poll ADC1_IN11 slowly, average          │
│    status       : drive LEDs from system state            │
└───┬───────────────┬───────────────┬─────────────┬─────────┘
    │ TIM1/8 PWM    │ SPI1          │ ADC1_IN11   │ GPIO
    ▼               ▼ (full-duplex) ▼             ▼
 DRV8256P ×4      LSM6DSO IMU    battery       status LEDs
    │               (INT1/INT2)   divider
    ▼
  motors ── encoder A/B ──► TIM2/3/4/20 (feedback)
```

### Shared-data handoffs (lock-free)
- **IMU sample → PID:** IMU task double-buffers and publishes by an atomic pointer swap (`std::atomic<T*>`, release on publish / acquire on read). PID ISR reads the pointer once per tick → always a complete snapshot, never torn. No mutex (ISR cannot block).
- **Wheel targets → PID:** same atomic-publish pattern from the comms/mixing path. The nRF sends 3-axis operator intent (vx, vy, w); the comms/mixing task does the omni mixing into 4 wheel targets once per command and publishes them — not per-tick in the ISR (ADR-015).
- **Encoders → PID:** read directly in the ISR (`TIMx->CNT`), zero CPU cost, no sharing issue.

### Reception path
UART RX is DMA circular into a ring buffer (no per-byte CPU). The USART IDLE-line interrupt marks the end of a received burst; it is enabled in firmware (`__HAL_UART_ENABLE_IT(&huart4, UART_IT_IDLE)`), not via CubeMX. Message boundaries are recovered by a framing protocol over the raw byte stream (UART has no message concept). The nRF→STM32 command frame is a fixed 5 bytes — `[SYNC=0xAA][vx][vy][w][CRC8]`, CRC-8/SAE-J1850 over bytes [0..3] — defined and implemented in `shared/protocol.{h,c}` (ADR-010, ADR-015).

## Critical Timing & Concurrency Rules

- **Hard real-time:** the TIM7 PID tick runs every 1.000 ms with minimal jitter. Jitter corrupts the integral/derivative terms (they assume constant `dt`). PID lives in an ISR, not a task, for this reason.
- **PID ISR is kernel-blind (NVIC priority 1, below `configMAX_SYSCALL_INTERRUPT_PRIORITY` = 5):** it must call no FreeRTOS API. It only reads atomically-published pointers, reads encoder registers, runs float math, writes CCRs. No blocking call, logging, or `...FromISR()` may be added to this ISR. To signal a task from the control loop, publish via the atomic-pointer pattern or set a plain flag consumed by a lower-priority context.
- **Two interrupt bands:**
  - Band 0 (kernel-blind): PID / TIM7 at priority 1.
  - Band 1 (kernel-aware): UART RX/TX DMA, SPI RX/TX DMA, all EXTI at priority 10 (≥ syscall ceiling 5). All are "set a flag / signal a task, return" and use `...FromISR()` APIs.
- **FPU:** float used in the PID ISR and in tasks. Relies on Cortex-M4 lazy FPU stacking + FreeRTOS FPU context support. `FreeRTOSConfig.h` must enable FPU context save or float corruption can occur.
- **SPI is master-clocked:** the IMU cannot overrun the master; data only moves when the STM32 clocks it. A read is a single full-duplex transfer using both DMA channels (TX clocks out the address + dummy bytes, RX captures the data). No critical section is held across an SPI read.
- **Encoder reads use deltas, never absolute CNT.** `(int16_t)(now - last)` is correct across a 16-bit wrap via modular arithmetic; this makes counter width (TIM2 is 32-bit, others 16-bit) irrelevant to the control loop.

### NVIC priority state (realized)
- `configMAX_SYSCALL_INTERRUPT_PRIORITY` = 5.
- TIM7 (PID) = 1 — below the ceiling, kernel-blind, non-preemptible by task-signaling interrupts.
- UART4 RX/TX DMA, SPI1 RX/TX DMA, EXTI (PC13 BLE, PB1/PB3 IMU, PC5/PB10/PB11/PB13 nFAULT) = 10 — at/above the ceiling, kernel-aware, may call `...FromISR()`.
- TIM6 (RTOS timebase) and SysTick = 15.

The two-band design is fully reflected in NVIC. PWM CCR compare-preload (OCxPE) is enabled implicitly by `HAL_TIM_PWM_ConfigChannel` for all 8 channels; register-level timer setup would need to set OCxPE explicitly.

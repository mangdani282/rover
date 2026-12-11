# DECISIONS (ADR Log)

Append-only. Records non-obvious firmware trade-offs. Hardware facts (chip, crystal, motor, encoder, driver, board routing) were set by the electrical design; the decisions here concern how the firmware handles that fixed hardware. Past entries are not edited; a reversal is recorded as a superseding entry.

---

## ADR-001: UART link configuration
- **Context/Constraint:** The board routes a UART between the nRF52840 and the STM32 (EE-defined). STM32 = rover controller; nRF = comms coprocessor. The two are peers exchanging messages.
- **Decision:** UART4 at 115200 8N1. RX uses DMA circular into a ring buffer plus the USART IDLE-line interrupt; TX uses DMA.
- **Rejected Alternatives:** Per-byte RX interrupts (≈11.5k IRQ/s at 115200, wasteful and jittery against the 1 kHz control loop). Blocking TX (acceptable for soft-timed telemetry but DMA frees the CPU during sends).
- **Trade-offs / Gotchas:** UART is a raw byte stream with no framing — message framing is built in firmware (ADR-010). The IDLE interrupt is enabled in code, not via CubeMX. 115200 ≈ 11.5 KB/s; re-evaluate if IMU data is ever streamed at high rate.

## ADR-002: Zephyr on nRF, FreeRTOS on STM32
- **Context/Constraint:** nRF needs the Nordic BLE stack; STM32 needs tight motor-control timing on a board whose peripherals are fully owned by this firmware.
- **Decision:** nRF uses Zephyr (nRF Connect SDK is Zephyr-based — the BLE stack comes with it). STM32 uses FreeRTOS (CMSIS-RTOS v2), a lightweight scheduler over direct hardware control.
- **Rejected Alternatives:** Bare-metal BLE on nRF (impractical). Zephyr on STM32 (full OS + device tree overhead, unnecessary for a single owned board). Superloop-only on STM32 (FreeRTOS chosen for structure as comms/arm features grow).
- **Trade-offs / Gotchas:** FreeRTOS + FPU requires lazy-stacking context save — `FreeRTOSConfig.h` must enable it. The hard-real-time PID runs in an ISR, not a task, so the RTOS does not govern control timing.

## ADR-003: CubeMX for static config, hand-written firmware for behavior
- **Context/Constraint:** Register-level setup of clocks/pins is large and error-prone; behavior logic is where correctness and maintenance effort concentrate.
- **Decision:** CubeMX owns static wiring for the whole chip (clock tree, pin mux, clock enables, NVIC enables). Firmware owns runtime behavior (drivers, control loop, protocol) in user-code blocks or separate files. The `.ioc` is the single source of truth for pin configuration.
- **Rejected Alternatives:** All-manual register setup (tedious, little insight from clock/PLL config). All-CubeMX/HAL with no peripheral understanding (hides timers, SPI, and the control loop where the design intent lives).
- **Trade-offs / Gotchas:** Hand code stays inside `USER CODE BEGIN/END` or separate files; anything outside is overwritten on regenerate. GPIO init must not be hand-written for pins CubeMX also configures (double-owner → silent revert on regen).

## ADR-004: Clock configuration — PLL from HSE to 170.00 MHz exactly
- **Context/Constraint:** The board provides an 8 MHz HSE crystal (EE-defined); a crystal reference is required for UART/BLE/USB-grade timing. SYSCLK target is the device maximum, with clean divisors downstream.
- **Decision:** PLL sourced from HSE. M=/2 (VCO in 4 MHz), N=×85 (VCO out 340 MHz), R=/2 → SYSCLK 170.00 MHz. AHB/APB prescalers = /1.
- **Rejected Alternatives:** HSI RC source (±1% — worse for async UART and anything RF/USB). A 169.33 MHz recipe (non-round, messy PWM/baud divisors). APB prescaler >1 (triggers the timer x2 clock quirk — avoided with /1).
- **Trade-offs / Gotchas:** 170 MHz requires flash wait states and the voltage range boost (CubeMX sets these). Exact 170 keeps PWM (ARR 8499) and baud divisors clean. All timers see 170 MHz because APB prescalers are /1.

## ADR-005: Timer allocation — advanced timers for PWM, GP + TIM20 for encoders
- **Context/Constraint:** 4 motors need 8 PWM channels (IN/IN mode) and 4 encoders need 4 timers in encoder mode. A timer cannot do PWM and encoder mode simultaneously. The EE pin routing constrains which timer each encoder/PWM signal reaches (e.g. M4 encoder B on PC2 reaches only TIM20_CH2 among timers).
- **Decision:** TIM1 + TIM8 (advanced timers) generate the 8 PWM channels. TIM2/3/4 (general-purpose) + TIM20 (advanced) decode the 4 encoders in TI12 (x4) mode. TIM7 = 1 kHz PID tick. TIM6 = FreeRTOS timebase.
- **Rejected Alternatives:** Software quadrature decode (CPU-heavy, can miss edges at speed). Reassigning TIM20 away from encoder duty (not possible — routing forces M4's encoder onto it).
- **Trade-offs / Gotchas:** TIM20 (an advanced motor-control timer) is used as an encoder counter because the routing left no alternative; no PWM channel needs it. Encoder-mode support is confirmed per the per-timer reference-manual chapter (authoritative over any feature-summary table).

## ADR-006: PWM — 20 kHz, IN/IN control of DRV8256P
- **Context/Constraint:** The DRV8256P (EE-defined) uses IN/IN control; its logic inputs accept 3.3 V (V_IH 1.5 V, cleared by STM32 V_OH 2.9 V). PWM must sit above the audible range and within the driver's 0–100 kHz input range.
- **Decision:** 20 kHz PWM (ARR 8499, PSC 0 at 170 MHz → 8500 duty steps). IN/IN: forward = PWM on IN1 / IN2 low; reverse = PWM on IN2 / IN1 low.
- **Rejected Alternatives:** Lower clock → fewer duty steps (coarser PID output).
- **Trade-offs / Gotchas:** Low-side logic margin is thin (V_OL 0.4 V vs V_IL 0.6 V = 0.2 V). PWM duty sets average voltage, not speed directly — speed depends on load, hence the closed loop. CCR compare-preload (OCxPE) is enabled implicitly by `HAL_TIM_PWM_ConfigChannel`, so mid-period duty writes do not glitch; a register-level rewrite must set OCxPE explicitly.

## ADR-007: Encoders — hardware quadrature, x4, delta-based reads
- **Context/Constraint:** Hall quadrature encoders (EE-defined), 64 CPR at the motor shaft; gearbox multiplies to the wheel. 16-bit counters (except TIM2) wrap fast. The control loop needs velocity, not absolute position.
- **Decision:** Timer encoder mode TI12 (both channels, x4 = 64 CPR). Read `TIMx->CNT` each tick; compute `(int16_t)(now - last)` as the delta → velocity. Input filter ICxF = 3 (fs=fDTS, N=8) as a starting value.
- **Rejected Alternatives:** Single-channel mode (16 CPR, 4× coarser, and a 4× speed-math error if the CPR constant mismatches the mode). Absolute-position tracking with overflow bookkeeping (unnecessary; deltas sidestep the wrap). Forcing all timers to 16-bit for uniformity (discards TIM2's 32-bit range; uniformity belongs in the L1 driver API, not the silicon).
- **Trade-offs / Gotchas:** The CPR constant in the velocity math must match the configured mode (64, not 16). Multiply by gear ratio for wheel revolutions. Count-method velocity is coarse near zero speed. ICxF = 3 is provisional — tuned on hardware against the computed max edge rate. Encoder count direction is confirmed on the bench.

## ADR-008: PID runs in the TIM7 ISR, not a task
- **Context/Constraint:** PID is hard real-time — `dt` must be constant or the integral/derivative terms are wrong. Estimated ISR cost ~6–12 µs of the 1000 µs period (~1%), cheap with the FPU.
- **Decision:** All 4 PID loops execute directly in the TIM7 1 kHz ISR. The ISR reads encoders, reads atomically-published IMU + target snapshots, computes, and writes CCRs. It calls no RTOS API (kernel-blind, NVIC priority 1).
- **Rejected Alternatives:** High-priority FreeRTOS task (adds scheduler jitter for no benefit — PID is already top priority). PID below the RTOS syscall threshold (forced only if it used RTOS APIs — avoided by the lock-free design).
- **Trade-offs / Gotchas:** The ISR contains no logging, no blocking, no `...FromISR()`. FPU context save under FreeRTOS is required. ISR execution time is measured on hardware via the DWT cycle counter (`DWT->CYCCNT` at entry/exit, / 170 MHz) and recorded; a GPIO toggle on a logic analyzer is used only to inspect jitter distribution across ticks. Escape hatch: move PID to a high-priority task if the math grows heavy (e.g. IMU sensor fusion added to the tick).

## ADR-009: Lock-free ISR↔task sharing via atomic pointer swap
- **Context/Constraint:** The IMU sample (multi-byte struct) is written by a task and read by the PID ISR. An ISR cannot take a mutex (it cannot block). Risk: the ISR reads a half-written struct (torn read).
- **Decision:** Double-buffer. The task fills a back buffer completely, then publishes by storing a single `std::atomic<T*>` (release ordering on publish, acquire on read). The ISR loads the pointer once and dereferences a stable, complete snapshot. Same pattern for wheel targets.
- **Rejected Alternatives:** Mutex (illegal in an ISR; also blocks). Critical section around the write (disables the 1 kHz PID interrupt during a multi-byte copy — adds the exact jitter being avoided). Plain `volatile` pointer (gives visibility only, not atomicity or ordering; C++ does not guarantee the store is atomic, so `std::atomic<T*>` is used instead).
- **Trade-offs / Gotchas:** Correctness depends on publishing through `std::atomic` with the stated memory ordering, not on an assumed single-word store. The SPI read itself is DMA-driven full-duplex (master-clocked → cannot overrun). This handoff is not to be converted to a lock.

## ADR-010: Interrupt priority — two bands, by deadline and dependency
- **Context/Constraint:** Several interrupts share the NVIC. ARM priority is set by timing criticality and preemption need, not event seriousness. FreeRTOS forbids `...FromISR()` above `configMAX_SYSCALL_INTERRUPT_PRIORITY` (= 5).
- **Decision:** Band 0 (kernel-blind): PID/TIM7 at priority 1 — non-preemptible by task-signaling interrupts, calls no RTOS API. Band 1 (kernel-aware): UART RX/TX DMA, SPI RX/TX DMA, and all EXTI (BLE, IMU DRDY, IMU crash, nFAULT) at priority 10 — each sets a flag or signals a task and returns.
- **Rejected Alternatives:** A separate higher band for the BLE failsafe (a failing link could flood band 1 with comms interrupts, but every band-1 handler is trivial and defers real work to a task, so the flood cannot meaningfully delay it). A separate band for nFAULT or crash (seriousness is not urgency — the DRV self-protects in hardware; a crash is handled by the control loop on the next tick; neither has a microsecond deadline or a poisoned dependency).
- **Trade-offs / Gotchas:** Revisit if any band-1 ISR starts doing non-trivial work (e.g. parsing inside the UART handler instead of deferring to a task); the BLE failsafe would then move to its own band. The wire protocol framing that the UART handler recovers is not yet designed.

## ADR-011: nFAULT and crash (IMU INT2) handling policy
- **Context/Constraint:** The DRV8256P disables its own outputs in hardware on a fault, so firmware is not the fast protection path. Crash detection (IMU high-g) is false-positive-prone (bumps, curbs).
- **Decision:** On nFAULT for a motor, that wheel's power is cut and the other three brake. The faulted-wheel flag is latched and only clears on reflash or reset. Crash detection uses a 50 ms debounce, then flags the event and lets the control logic decide the response. The PID loop keeps running regardless; a faulted or crashed state is an input that changes commanded output, not a reason to freeze the loop.
- **Rejected Alternatives:** Instant hard-stop in the crash ISR (every bump would trigger it). Halting the PID loop on fault (freezing outputs at the last value could mean full throttle; the loop is needed to bring wheels to a controlled stop).
- **Trade-offs / Gotchas:** A latched fault persists until reflash or reset by design — recovery requires an explicit restart. The 50 ms debounce trades crash-response latency for immunity to transient spikes.

## ADR-012: Battery monitor — ADC1_IN11, long sampling, slow poll
- **Context/Constraint:** A 6S pack is scaled by a 100k/10k divider (11:1) + 100nF into PB12/ADC1_IN11 (EE-defined). High divider impedance requires a long ADC sample window.
- **Decision:** Sampling time 640.5 cycles (longest). Software-triggered, polled slowly, averaged in firmware. ADC calibration runs at startup.
- **Rejected Alternatives:** DMA/continuous conversion (overkill for one slow signal). Short sampling time (reads low at high source impedance).
- **Trade-offs / Gotchas:** ADC calibration (`HAL_ADCEx_Calibration_Start`) at startup is required; omission introduces an offset error. VREF is not exactly 3.3 V — the internal reference channel is used to calibrate it for an accurate reading. Divider headroom (V_adc < 3.3 V at maximum 6S charge) is verified during bring-up.

## ADR-013: Repo layout — role-named monorepo with a shared protocol header
- **Context/Constraint:** Two firmware programs that must agree on a wire protocol, plus hardware artifacts and docs.
- **Decision:** Monorepo. `controller/` (STM32), `comms/` (nRF, not yet started), `shared/` (protocol.h, the contract both include), `hardware/{schematics,datasheets}`, `docs/`. Folders are named by role, not by chip.
- **Rejected Alternatives:** Chip-named folders (`stm32g4/`, `nrf52/` — names an implementation detail, not a responsibility). Deep `firmware/.../src/app/` nesting (unjustified for two programs).
- **Trade-offs / Gotchas:** `shared/protocol.h` is the single source of truth for message layouts and IDs — changed once, both sides stay in sync. `comms/` and `shared/` are created when that work begins.

## ADR-014: FreeRTOSConfig.h — FPU context, heap, and the C/C++ ISR boundary
- **Context/Constraint:** CubeMX generated `FreeRTOSConfig.h` with defaults sized for one trivial task, and with FPU context save disabled. The controller runs float PID in the TIM7 ISR and float in tasks, uses ~4+ tasks, and is a C++ project whose generated HAL/ISR files compile as C.
- **Decision:** `configENABLE_FPU` = 1 (save/restore FPU registers across context switches; required because both an ISR and tasks use the FPU, relying on Cortex-M4 lazy stacking). `configTOTAL_HEAP_SIZE` raised from 3072 to leave room for all task stacks/TCBs + queues/semaphores on the 128 KB-RAM part. `configMAX_PRIORITIES` trimmed from 56 toward the handful of levels actually used. `configMAX_SYSCALL_INTERRUPT_PRIORITY` kept at 5, matching the ADR-010 two-band design (PID/TIM7 numerically < 5 kernel-blind; all DMA/EXTI ≥ 5 kernel-aware), verified against the CubeMX NVIC tab. `configASSERT` kept enabled during development.
- **Rejected Alternatives:** Leaving `configENABLE_FPU` = 0 (silent float corruption when an FPU-using context is preempted — the classic intermittent NaN bug). Keeping heap at 3072 (cannot create the planned tasks). Disabling `configASSERT` (loses the guard that catches calling a non-FromISR API from an ISR — a real risk in the PID ISR).
- **Trade-offs / Gotchas:** The atomic handoff (ADR-009) is read inside the TIM7 ISR, but the generated ISR handler compiles as C, where `std::atomic` does not exist. The ISR body is routed through an `extern "C"` C++ function (or the atomic is accessed only from a C++ translation unit) so the `std::atomic<T*>` read happens in C++. `configUSE_NEWLIB_REENTRANT` = 1 inflates per-task RAM (newlib `_reent` struct) — a factor in the heap sizing. Heap and `configMAX_PRIORITIES` are tuned down later using stack high-water marks (`uxTaskGetStackHighWaterMark`, already enabled).
---

## ADR-015: UART command frame — nRF sends 3-axis intent, fixed 5-byte frame, STM32 mixes
- **Context/Constraint:** The nRF relays operator commands to the STM32 over UART4 (ADR-001) at ~125 Hz. UART is a raw byte stream with no message boundaries, so framing is a firmware concern. Two things needed deciding: *what* the nRF sends, and *how* the bytes are framed to stay aligned and reject corruption.
- **Decision:** The nRF sends operator intent as 3 signed axes (vx, vy, w), one `int8` each (−128..127). The STM32 does the omni mixing into 4 wheel targets in the comms/mixing task (published to the PID ISR via ADR-009), not in the ISR. Fixed 5-byte frame: `[SYNC=0xAA][vx][vy][w][CRC8]`, CRC over bytes [0..3]. CRC-8/SAE-J1850 (poly 0x1D, init 0xFF, refin/out=false, xorout 0xFF). Layout lives in `shared/protocol.h` (ADR-013).
- **Rejected Alternatives:** *nRF mixes and sends 4 wheel targets* — the mix matrix encodes rover geometry, which belongs on the chip owning the motors/encoders, not the radio; mixing is stateless feedforward, so moving it off the STM32 buys nothing. *Mix per-tick in the PID ISR* — the command changes at 125 Hz but the ISR runs at 1 kHz; re-mixing every tick is wasted work on the real-time path (resolves the parked ARCHITECTURE question toward per-command mixing in a task). *No CRC* — a corrupt payload byte looks like a valid velocity and drives the motors with garbage. *Length/message-ID fields* — one fixed-size message type per direction today makes them dead weight. *2 bytes/axis* — 256 steps is smooth enough; the operator can't feel finer. *SAE-J1850-ZERO variant* — zero init makes leading zero bytes invisible to the CRC; the standard non-ZERO init 0xFF is free and stronger.
- **Trade-offs / Gotchas:** SYNC alone is not a sufficient boundary (a payload byte can equal 0xAA) — the CRC is the alignment oracle: to resync, scan forward for a 0xAA whose frame also checksums. 0xAA beats 0x00/0xFF, which are the common stuck-line failure patterns. CRC covers the constant SYNC byte only for a contiguous, off-by-one-free span identical on both sides; both chips must use the exact same CRC parameters or every frame reads as corrupt. Incline slide is already rejected by the velocity PID (it shows up as encoder error); gyro yaw-hold is a separate later loop that adds no wire fields. A second message type in either direction reopens the length/ID decision.

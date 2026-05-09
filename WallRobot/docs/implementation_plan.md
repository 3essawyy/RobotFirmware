# Wall-Following Robot — Implementation Plan

> **Goal**: Implement the complete firmware for a left-wall-following autonomous robot on ATmega328P using bare-metal register-level C, as specified in [wall_robot_project_spec.md](file:///e:/3%20Joe/2%20Gam3a/Term%208/CMPS445%20-%20Embedded%20Systems/Project/Plat_IO/RobotFirmware/docs/wall_robot_project_spec.md).

## Current State

The project is a **fresh PlatformIO scaffold** — only the default `main.cpp` template with `#include <Arduino.h>` exists. There are no MCAL drivers, HAL modules, FSM, or sensor logic. Everything needs to be built from scratch.

| Item | Status |
|---|---|
| `platformio.ini` | Default Arduino framework — must switch to bare-metal |
| `src/main.cpp` | Default template — will be replaced by `main.c` |
| MCAL drivers | ❌ None exist |
| HAL modules | ❌ None exist |
| FSM / App logic | ❌ None exist |
| `config.h` | ❌ Does not exist |

---

## User Review Required

> [!IMPORTANT]
> **Framework migration**: Switching `platformio.ini` from `framework = arduino` to bare-metal (`framework =` empty). This means **no** Arduino APIs will be available — all code must use `<avr/io.h>` register-level access. The existing `main.cpp` will be deleted and replaced by `main.c`.

> [!IMPORTANT]
> **Pin mapping confirmation**: The spec assigns specific pins (e.g., D5=Left PWM, D9=Right PWM, D8=ICP1 echo bus). Please confirm your physical wiring matches the [pin assignment table](file:///e:/3%20Joe/2%20Gam3a/Term%208/CMPS445%20-%20Embedded%20Systems/Project/Plat_IO/RobotFirmware/docs/wall_robot_project_spec.md) in Section 3 before we flash.

> [!WARNING]
> **Sensor echo bus wiring**: All 3 HC-SR04 ECHO pins are wired to a single ICP1 (D8) input. This requires careful time-sliced scheduling — only one sensor can be triggered per 25ms slot. If your echo lines aren't physically combined yet, this must be wired before sensor testing.

---

## Open Questions

> [!IMPORTANT]
> **Q1**: The spec mentions individual TRIG pins per sensor (D12=Left, D13=Front, A0=Right) but the pin table also calls them "SELECT" lines. Your current hardware has only a single front-facing HC-SR04 — have you already purchased/received the other 2 sensors?

> [!IMPORTANT]
> **Q2**: The spec says `framework = arduino` in the current ini but recommends `framework =` (empty) for bare-metal. Do you want me to keep a second `[env:uno]` Arduino environment for quick testing, or fully replace it with the bare-metal environment only?

> [!IMPORTANT]
> **Q3**: The `Comms_SendTurnReport()` is called once in `STATE_STOP`. Should we also add a **debug UART mode** that continuously prints sensor distances and FSM state (useful during development), toggled by a `#define DEBUG_UART` in `config.h`?

---

## Proposed Changes

The implementation follows 7 phases, building bottom-up from MCAL → HAL → App → Main.

### Phase 1 — Project Reconfiguration

#### [MODIFY] [platformio.ini](file:///e:/3%20Joe/2%20Gam3a/Term%208/CMPS445%20-%20Embedded%20Systems/Project/Plat_IO/RobotFirmware/platformio.ini)
- Replace `framework = arduino` with empty framework (bare-metal avr-libc)
- Add build flags: `-DF_CPU=16000000UL -Os -std=c11`
- Set `upload_protocol = arduino`, `monitor_speed = 9600`
- Add `src_filter` to pick up subdirectories (`mcal/`, `hal/`, `app/`)

#### [DELETE] [main.cpp](file:///e:/3%20Joe/2%20Gam3a/Term%208/CMPS445%20-%20Embedded%20Systems/Project/Plat_IO/RobotFirmware/src/main.cpp)
- Remove the Arduino template file (replaced by `main.c`)

---

### Phase 2 — Configuration Header

#### [NEW] `include/config.h`
- All compile-time constants from spec Section 5.1
- `F_CPU`, USART baud, motor pin definitions, sensor pin definitions, button pin
- PD controller tuning: `KP`, `KD`, `DESIRED_DIST_CM`
- Motor speeds: `BASE_SPEED`, `ALIGN_SPEED`, `TURN_SPEED`, `SLOW_SPEED`
- Balance trim: `LEFT_TRIM`, `RIGHT_TRIM`
- Sensor thresholds: `WALL_PRESENT_CM`, `WALL_LOST_CM`, `FRONT_SLOW_CM`, `FRONT_STOP_CM`
- FSM timings: `ALIGN_FORWARD_MS`, `TURN_LEFT_MS`, `TURN_RIGHT_MS`, `POST_TURN_TIMEOUT`, etc.
- Sensor scheduling: `SENSOR_CYCLE_US`

---

### Phase 3 — MCAL Drivers (Register-Level)

#### [NEW] `src/mcal/gpio_driver.h` + `src/mcal/gpio_driver.c`
- `GPIO_Init()`: Configure DDR for all motor direction pins (PD6, PD7, PB2, PB3), sensor TRIG pins (PB4, PB5, PC0), ECHO input (PB0), button input with pull-up (PC1)
- Simple, clean — just DDR and PORT setup

#### [NEW] `src/mcal/timer_driver.h` + `src/mcal/timer_driver.c`
- `Timer0_PWM_Init()`: Fast PWM 8-bit on OC0B (PD5), prescaler /64 → ~977 Hz
- `Timer0_Systick_Init()`: Enable TOIE0 overflow ISR, maintain `volatile uint32_t _millis_count`
- `Timer1_PWM_ICP_Init()`: Fast PWM 8-bit on OC1A (PB1), prescaler /8, + ICP1 capture enabled
- `Motor_SetLeftSpeed(uint8_t)`: Writes `OCR0B`
- `Motor_SetRightSpeed(uint8_t)`: Writes `OCR1A` (low byte only, 8-bit PWM mode)
- `millis()`: Atomic 32-bit read with SREG save/restore
- `ISR(TIMER0_OVF_vect)`: Increments `_millis_count`

#### [NEW] `src/mcal/usart_driver.h` + `src/mcal/usart_driver.c`
- `USART_Init()`: 9600 baud 8N1 via `UCSR0A/B/C`, `UBRR0H/L`
- `USART_Transmit(uint8_t)`: Blocking TX (poll `UDRE0`)
- `USART_Receive()`: Blocking RX (poll `RXC0`)
- `USART_TransmitString(const char*)`: Iterate and transmit

#### [NEW] `src/mcal/encoder.h` + `src/mcal/encoder.c`
- `Encoder_Init()`: Configure INT0/INT1 rising-edge in `EICRA`, enable in `EIMSK`, call `sei()`
- `volatile int32_t g_encoderA, g_encoderB`
- `Encoder_Reset()`, `Encoder_GetA()`, `Encoder_GetB()` — atomic reads
- `ISR(INT0_vect)`, `ISR(INT1_vect)` — increment counters

---

### Phase 4 — HAL Modules

#### [NEW] `src/hal/motor_hal.h` + `src/hal/motor_hal.c`
- `Motor_Init()`: Calls GPIO and timer init for motor-related pins
- `Motor_Forward()`: IN1=1, IN2=0, IN3=1, IN4=0
- `Motor_TurnLeft()`: Left=REVERSE, Right=FORWARD (pivot)
- `Motor_TurnRight()`: Left=FORWARD, Right=REVERSE (pivot)
- `Motor_Stop()`: All direction pins LOW, OCR0B=OCR1A=0
- `Motor_SetSpeed(uint8_t left, uint8_t right)`: Apply `LEFT_TRIM`/`RIGHT_TRIM`, clamp 0–255, write OCR registers

#### [NEW] `src/hal/sensor_hal.h` + `src/hal/sensor_hal.c`
- `SensorID_t` enum: `SENSOR_LEFT`, `SENSOR_FRONT`, `SENSOR_RIGHT`
- Internal round-robin state machine: `IDLE → TRIG_LEFT → WAIT_LEFT → TRIG_FRONT → WAIT_FRONT → TRIG_RIGHT → WAIT_RIGHT → IDLE`
- `Sensor_Init()`: Set TRIG pins output, ECHO input, enable ICP1 interrupt
- `Sensor_ScheduleTick()`: Non-blocking state machine driven by `millis()`
- `Sensor_GetDistance(SensorID_t)`: Returns last measured distance in cm
- `Sensor_IsWall(SensorID_t)` / `Sensor_IsLost(SensorID_t)`: Threshold comparisons
- `ISR(TIMER1_CAPT_vect)`: Rising/falling edge toggle, compute `echo_ticks / 116` → distance
- `trig_pulse_10us()`: Only permitted `_delay_us(10)` usage
- 25ms timeout per sensor slot → 400cm fallback if no echo

---

### Phase 5 — Application Layer

#### [NEW] `src/app/fsm.h` + `src/app/fsm.c`
- 8-state FSM: `IDLE → FORWARD → ALIGN_LEFT → TURN_LEFT → TURN_RIGHT → POST_TURN → WALL_LOST → STOP`
- 18 transitions as specified in the transition table
- `FSM_Init()`, `FSM_Update(dl, df, dr)`, `FSM_IsComplete()`, `FSM_GetState()`
- PD controller embedded in `STATE_FORWARD`:
  - `error = DESIRED_DIST_CM - dist_left`
  - `correction = KP * error + KD * d_error`
  - Front-wall speed reduction when `dist_front ≤ FRONT_SLOW_CM`
- Turn logging: `g_turn_count`, `g_turn_seq[32]` — append 'L'/'R' on turn entry
- Wall-lost debounce timer (500ms before entering `WALL_LOST`)
- Entry/exit actions for each state (set motor direction, start timers, reset PD state)

#### [NEW] `src/app/comms_app.h` + `src/app/comms_app.c`
- `Comms_SendTurnReport()`: Format "Turns: N\r\nSequence: L, R, ...\r\n" via USART
- Uses `itoa()` from `<stdlib.h>` (avr-libc)

---

### Phase 6 — Main Super-Loop

#### [NEW] `src/main.c`
- Initialization sequence: GPIO → Timer0 PWM → Timer0 Systick → Timer1 PWM+ICP → USART → Encoder → Motor → Sensor → FSM
- Super-loop: `Sensor_ScheduleTick()` → read distances → `FSM_Update()` → check completion
- On completion: `Motor_Stop()` → `Comms_SendTurnReport()` → idle loop
- Transmit "Robot Ready\r\n" after init

---

## File Summary (17 files)

| Layer | Files | Purpose |
|---|---|---|
| Config | `include/config.h` | All constants and tuning parameters |
| MCAL | `gpio_driver.h/.c` | Pin direction and pull-up init |
| MCAL | `timer_driver.h/.c` | Timer0 PWM + systick, Timer1 PWM + ICP |
| MCAL | `usart_driver.h/.c` | UART 9600 baud 8N1 |
| MCAL | `encoder.h/.c` | INT0/INT1 pulse counting |
| HAL | `motor_hal.h/.c` | Motor direction, speed, trim |
| HAL | `sensor_hal.h/.c` | 3-sensor ICP scheduling |
| App | `fsm.h/.c` | 8-state navigation FSM + PD controller |
| App | `comms_app.h/.c` | Turn report over Bluetooth |
| Entry | `src/main.c` | Init + super-loop |

---

## Verification Plan

### Automated (Build Verification)
- `pio run -e uno_baremetal` — must compile with zero errors and zero warnings
- Verify binary size fits ATmega328P flash (32KB) and RAM (2KB)

### Incremental Hardware Testing (Manual)
Each phase should be testable independently:

1. **Phase 3a — USART**: Flash, open serial monitor, verify "Robot Ready" message appears
2. **Phase 3b — Timer/Systick**: Add a debug print of `millis()` every second, verify counting
3. **Phase 3c — Motors**: Hold robot off ground, test `Motor_Forward()`, `Motor_TurnLeft()`, `Motor_TurnRight()` with fixed delays
4. **Phase 3d — Encoders**: Spin wheels by hand, print encoder counts via UART
5. **Phase 4a — Motor Trim**: Run straight-line calibration procedure (spec Section 10)
6. **Phase 4b — Sensors**: Print all 3 sensor distances via UART, verify 75ms refresh
7. **Phase 5 — FSM**: Place robot in corridor, press start button, observe wall-following behavior
8. **Phase 5 — Comms**: Verify Bluetooth turn report on PC terminal after track completion

### Code Quality Checks
- All ISR-shared variables declared `volatile`
- No Arduino API usage (`digitalWrite`, `analogRead`, `delay`, `millis` from Arduino, etc.)
- No `_delay_ms()` anywhere; only `_delay_us(10)` in trig pulse
- All constants from `config.h` — no magic numbers
- Atomic reads for multi-byte volatile variables (SREG save/restore)

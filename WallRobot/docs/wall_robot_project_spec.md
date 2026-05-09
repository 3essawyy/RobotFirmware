# Wall-Following Autonomous Robot — Complete Project Specification
> **CMPS445 — Embedded Systems | Spring 2026**  
> MCU: ATmega328P (Arduino UNO R3) | Toolchain: PlatformIO | Language: Bare-Metal C  
> **ALL Arduino APIs (digitalWrite, analogRead, analogWrite, delay, millis, pulseIn, etc.) ARE STRICTLY FORBIDDEN.** Every peripheral must be configured at the register level.

---

## Table of Contents
1. [Project Overview & Scoring Rules](#1-project-overview--scoring-rules)
2. [Current Hardware Status](#2-current-hardware-status)
3. [ATmega328P Resource Allocation & Pin Mapping](#3-atmega328p-resource-allocation--pin-mapping)
4. [Software Architecture](#4-software-architecture)
5. [MCAL Driver Specifications](#5-mcal-driver-specifications)
6. [HAL Layer Specifications](#6-hal-layer-specifications)
7. [FSM Specification](#7-fsm-specification)
8. [PD Controller Design (Upgrade from P)](#8-pd-controller-design-upgrade-from-p)
9. [Sensor Scheduling (3 Ultrasonics, 1 Capture Unit)](#9-sensor-scheduling-3-ultrasonics-1-capture-unit)
10. [Motor Imbalance Calibration](#10-motor-imbalance-calibration)
11. [Communication Layer](#11-communication-layer)
12. [PlatformIO Project Structure](#12-platformio-project-structure)
13. [Open Questions / Calibration TODO](#13-open-questions--calibration-todo)

---

## 1. Project Overview & Scoring Rules

The robot must autonomously follow the **left wall** of a predefined indoor track, handling 90° turns only, detecting and logging each turn (Left or Right), transmitting the full turn log to a PC via Bluetooth (HC-05 → UART), and completing the track as fast as possible.

### Penalties (lower score = better)
| Violation | Penalty |
|---|---|
| Wall collision | +2 sec |
| Track loss > 2 sec | +5 sec |
| Wrong turn detection | +3 sec |
| Missing turn count | +3 sec |
| Failure to send Bluetooth data | +5 sec |
| Manual intervention | **Disqualification** |
| Use of any Arduino API | **Forbidden by rules** |

### Track Specs
- Corridor width: **45 cm**
- Wall height: ≥ 10 cm
- Turns: **90° only**, no curves
- Robot footprint: **max 20 cm × 20 cm**

---

## 2. Current Hardware Status

### What Is Confirmed Working
- **H-bridge (L298N)** fully wired and functional with 2 DC motors
- **Front caster wheel** installed; robot chassis is mobile
- **Single HC-SR04 ultrasonic sensor** tested successfully (front-facing only, Arduino API version)
- **PlatformIO** repo initialized

### What Needs to Be Done
- Replace the single front ultrasonic sensor with **3 HC-SR04 sensors** (Left, Front, Right)
- Implement **sensor scheduling** (see Section 9)
- Upgrade from P-controller to **PD controller** (see Section 8)
- Implement **motor balance calibration** (see Section 10)
- Implement **encoder interrupts** on INT0/INT1 for closed-loop turns
- Migrate all code from Arduino APIs to **bare-metal register-level C**
- Implement **UART driver** for HC-05 Bluetooth communication
- Implement **full FSM** (see Section 7)

### Hardware Components
| Component | Part | Notes |
|---|---|---|
| MCU | ATmega328P (Arduino UNO R3) | All register names have suffix `0` (e.g., `UCSR0A`, `TCCR0A`) |
| Motor driver | L298N module | ENA/ENB = PWM; IN1–IN4 = direction |
| Motors | 2× DC gear motors with Hall encoder | 6-wire: 2 motor + 4 encoder (VCC, GND, CHA, CHB) |
| Sensors | 3× HC-SR04 ultrasonic | Left, Front, Right — **not** Sharp IR |
| Communication | HC-05 Bluetooth module | UART, 9600 baud 8N1; TX→MCU RX direct; MCU TX→ voltage divider →HC-05 RX |
| Power | 2S Li-ion (7.4 V nom.) + L7805CV 5V reg | L298N from 7.4 V; MCU logic from 5 V |

---

## 3. ATmega328P Resource Allocation & Pin Mapping

### Critical ATmega328P Notes
- USART registers use suffix `0`: `UCSR0A`, `UCSR0B`, `UCSR0C`, `UBRR0H`, `UBRR0L`, `UDR0`
- **No URSEL bit** (that quirk is ATmega32A only — irrelevant here)
- Timer1 (16-bit): OC1A = **PB1/D9**, OC1B = **PB2/D10**, ICP1 = **PB0/D8**
- Timer0 (8-bit): OC0A = **PD6/D6**, OC0B = **PD5/D5**
- Timer2 (8-bit): OC2A = **PB3/D11**, OC2B = **PD3/D3**
- INT0 = **PD2/D2**, INT1 = **PD3/D3**

### Complete Pin Assignment

| Arduino Pin | ATmega328P Port | Assigned Function | Direction | Peripheral |
|---|---|---|---|---|
| D2 | PD2 / INT0 | Encoder Motor A — Channel A | Input | INT0 ISR |
| D3 | PD3 / INT1 | Encoder Motor B — Channel A | Input | INT1 ISR |
| D4 | PD4 | HC-SR04 TRIG — Sensor bus (shared) | Output | GPIO |
| D5 | PD5 / OC0B | ENA — Left Motor PWM | Output | Timer0 OC0B |
| D6 | PD6 / OC0A | IN2 — Left Motor Direction 2 | Output | GPIO |
| D7 | PD7 | IN1 — Left Motor Direction 1 | Output | GPIO |
| D8 | PB0 / ICP1 | HC-SR04 ECHO — Sensor bus (muxed) | Input | Timer1 ICP |
| D9 | PB1 / OC1A | ENB — Right Motor PWM | Output | Timer1 OC1A |
| D10 | PB2 | IN3 — Right Motor Direction 1 | Output | GPIO |
| D11 | PB3 | IN4 — Right Motor Direction 2 | Output | GPIO |
| D12 | PB4 | Left sensor SELECT (enable/mux line) | Output | GPIO |
| D13 | PB5 | Front sensor SELECT | Output | GPIO |
| A0 | PC0 | Right sensor SELECT | Output | GPIO |
| A1 | PC1 | Start button (active LOW with pull-up) | Input | GPIO |
| D0 | PD0 / RXD | HC-05 TX → MCU RX (UART receive) | Input | USART0 |
| D1 | PD1 / TXD | MCU TX → voltage divider → HC-05 RX | Output | USART0 |

> **Sensor SELECT strategy (Section 9 detail):** All 3 HC-SR04 TRIG pins are wired individually to D12, D13, A0. All 3 ECHO pins are wired together to ICP1 (D8). Only one sensor is triggered at a time. The flying ECHO lines of the idle sensors must be pulled LOW (sensor not triggered = ECHO stays LOW). Alternatively, wire each TRIG independently and share the ECHO bus, gating with logic or by sequencing triggers with enough separation that only one echo can be live at a time.

> **Note on ICP1 + Timer1 PWM coexistence:** Timer1 can simultaneously output PWM on OC1A (ENB) **and** latch the timer value on ICP1 edge events. These are independent Timer1 features. The ICP capture does not disrupt the PWM waveform.

---

## 4. Software Architecture

```
Application Layer
  └── main.c          — Init, super-loop, ISRs
  └── fsm.c/.h        — 8-state navigation FSM
  └── comms_app.c/.h  — Format & send turn report via UART

HAL (Hardware Abstraction Layer)
  └── motor_hal.c/.h  — Motor_Forward/Stop/TurnLeft/TurnRight/SetSpeed
  └── sensor_hal.c/.h — Sensor_Schedule, Sensor_GetDistance, threshold defines

MCAL (Microcontroller Abstraction Layer / Drivers)
  └── gpio_driver.c/.h  — Direction pins init
  └── timer_driver.c/.h — Timer0 OC0B (left PWM), Timer1 OC1A (right PWM), Timer1 ICP (echo), Timer0 systick
  └── usart_driver.c/.h — USART0 9600 baud, Transmit/Receive/TransmitString
  └── encoder.c/.h      — INT0/INT1 ISRs, encoder count, reset

config.h              — All compile-time constants, thresholds, tuning parameters
```

### File Creation Checklist
- [ ] `include/config.h`
- [ ] `src/mcal/gpio_driver.h` + `gpio_driver.c`
- [ ] `src/mcal/timer_driver.h` + `timer_driver.c`
- [ ] `src/mcal/usart_driver.h` + `usart_driver.c`
- [ ] `src/mcal/encoder.h` + `encoder.c`
- [ ] `src/hal/motor_hal.h` + `motor_hal.c`
- [ ] `src/hal/sensor_hal.h` + `sensor_hal.c`
- [ ] `src/app/fsm.h` + `fsm.c`
- [ ] `src/app/comms_app.h` + `comms_app.c`
- [ ] `src/main.c`

---

## 5. MCAL Driver Specifications

### 5.1 `config.h` — All Constants
```c
#ifndef CONFIG_H_
#define CONFIG_H_

#define F_CPU  16000000UL

/* ---- USART ---- */
#define BAUD_RATE       9600UL
#define UBRR_VALUE      ((F_CPU / (16UL * BAUD_RATE)) - 1UL)  /* = 103 */

/* ---- Motor PWM Pins (bare-metal register names) ---- */
/* Left motor: Timer0 OC0B = PD5 */
/* Right motor: Timer1 OC1A = PB1 */

/* ---- Motor Direction GPIO ---- */
#define LEFT_IN1_DDR    DDRD
#define LEFT_IN1_PORT   PORTD
#define LEFT_IN1_PIN    PD7

#define LEFT_IN2_DDR    DDRD
#define LEFT_IN2_PORT   PORTD
#define LEFT_IN2_PIN    PD6

#define RIGHT_IN3_DDR   DDRB
#define RIGHT_IN3_PORT  PORTB
#define RIGHT_IN3_PIN   PB2

#define RIGHT_IN4_DDR   DDRB
#define RIGHT_IN4_PORT  PORTB
#define RIGHT_IN4_PIN   PB3

/* ---- Sensor SELECT Pins (individual TRIG per sensor) ---- */
#define TRIG_LEFT_DDR   DDRB
#define TRIG_LEFT_PORT  PORTB
#define TRIG_LEFT_PIN   PB4    /* D12 */

#define TRIG_FRONT_DDR  DDRB
#define TRIG_FRONT_PORT PORTB
#define TRIG_FRONT_PIN  PB5    /* D13 */

#define TRIG_RIGHT_DDR  DDRC
#define TRIG_RIGHT_PORT PORTC
#define TRIG_RIGHT_PIN  PC0    /* A0 */

/* ECHO bus — all 3 echo pins tied to ICP1 = PB0 (D8) */
#define ECHO_DDR        DDRB
#define ECHO_PIN_REG    PINB
#define ECHO_PIN        PB0

/* ---- Button ---- */
#define BTN_DDR         DDRC
#define BTN_PORT        PORTC
#define BTN_PIN_REG     PINC
#define BTN_PIN         PC1    /* A1, active LOW */

/* ============================================================
   PD CONTROLLER TUNING PARAMETERS
   Target: keep left sensor distance at DESIRED_DIST_CM
   ============================================================ */
#define DESIRED_DIST_CM     12      /* cm — target gap from left wall        */
#define KP                  8.0f    /* Proportional gain — tune empirically  */
#define KD                  4.0f    /* Derivative gain   — tune empirically  */

/* ============================================================
   MOTOR SPEED CONSTANTS
   ============================================================ */
#define BASE_SPEED          160     /* 0-255 PWM duty cycle — nominal forward */
#define ALIGN_SPEED         120     /* Speed during corner alignment advance  */
#define TURN_SPEED          130     /* Each motor during 90° pivot            */
#define SLOW_SPEED          80      /* Creep speed in POST_TURN / WALL_LOST   */

/*
   MOTOR BALANCE TRIM:
   If the robot curves right at equal PWM, LEFT_TRIM > 0 to slow left motor
   or RIGHT_TRIM > 0 to boost right motor. Only one should be non-zero.
   Start with both at 0, then increase BALANCE_TRIM_R by 5–10 increments
   until the robot drives straight on a flat surface without PD active.
*/
#define LEFT_TRIM           0       /* Subtract from left motor PWM  */
#define RIGHT_TRIM          15      /* Add to right motor PWM        */
/* Effective speeds: left=BASE_SPEED-LEFT_TRIM, right=BASE_SPEED+RIGHT_TRIM */
/* Cap both at 255. */

/* ============================================================
   ULTRASONIC SENSOR THRESHOLDS (cm)
   ============================================================ */
#define WALL_PRESENT_CM     35      /* Wall is "present" if distance <= this  */
#define WALL_LOST_CM        50      /* Wall is "lost"    if distance >  this  */
#define FRONT_SLOW_CM       30      /* Start slowing if front reads <= this   */
#define FRONT_STOP_CM       15      /* Must turn if front reads <= this       */

/* ============================================================
   FSM TIMING CONSTANTS (milliseconds)
   ============================================================ */
#define ALIGN_FORWARD_MS    300     /* Advance before left pivot              */
#define TURN_LEFT_MS        450     /* Duration of 90° left pivot             */
#define TURN_RIGHT_MS       450     /* Duration of 90° right pivot            */
#define POST_TURN_TIMEOUT   1000    /* Max wait in POST_TURN before WALL_LOST */
#define WALL_LOST_TIMEOUT   3000    /* Emergency stop timeout in WALL_LOST    */
#define WALL_LOST_DEBOUNCE  500     /* ms left must be absent before WALL_LOST*/
#define BTN_DEBOUNCE_MS     50      /* Start button debounce                  */

/* ============================================================
   SENSOR SCHEDULING
   ============================================================ */
#define SENSOR_CYCLE_US     25000   /* 25ms between sensor triggers (one at a time) */
/* With 3 sensors: full refresh rate = 75ms */

#endif /* CONFIG_H_ */
```

---

### 5.2 `timer_driver.h/.c`

**Timer0 — Left Motor PWM (OC0B = PD5)**
- Mode: Fast PWM, 8-bit (WGM00=1, WGM01=1 in TCCR0A; WGM02=0 in TCCR0B)
- Non-inverting on OC0B: COM0B1=1, COM0B0=0
- Prescaler: /64 → PWM freq = 16MHz / (64×256) ≈ 977 Hz
- Speed register: `OCR0B` (0–255)
- TCCR0A = `(1<<COM0B1) | (1<<WGM01) | (1<<WGM00)`
- TCCR0B = `(1<<CS01) | (1<<CS00)`   ← prescaler 64

**Timer1 — Right Motor PWM (OC1A = PB1) + Sensor ICP (ICP1 = PB0)**
- Mode: Fast PWM 8-bit (WGM10=1, WGM12=1; TOP=0xFF)
- Non-inverting on OC1A: COM1A1=1, COM1A0=0
- Prescaler: /8 → Timer1 tick = 0.5 µs → max measurable echo pulse = 32767 × 0.5µs = 16.3ms → max distance = 16.3ms × 34000cm/s / 2 ≈ 277 cm (more than enough)
- TCCR1A = `(1<<COM1A1) | (1<<WGM10)`
- TCCR1B = `(1<<WGM12) | (1<<CS11)`   ← prescaler 8
- ICP edge: rising edge first (ICES1=1), then falling (ICES1=0) — toggled in ISR to measure pulse width
- Speed register: `OCR1A` (0–255)

**Timer0 Overflow ISR — Millisecond Systick**
- TOIE0 = 1 in TIMSK0
- Each overflow ≈ 1.024 ms; maintain `volatile uint32_t _millis_count`
- Expose `uint32_t millis(void)` — atomic read with `cli()/sei()` or SREG save

**API to implement:**
```c
void     Timer0_PWM_Init(void);           // Left motor OC0B PWM
void     Timer1_PWM_ICP_Init(void);       // Right motor OC1A PWM + ICP1 capture
void     Timer0_Systick_Init(void);       // Millisecond counter via OVF ISR
void     Motor_SetLeftSpeed(uint8_t s);   // Writes OCR0B
void     Motor_SetRightSpeed(uint8_t s);  // Writes OCR1A
uint32_t millis(void);                    // Non-blocking ms counter
```

> **Timer0 dual use warning:** Timer0 is used for BOTH OC0B (left motor PWM) AND the systick overflow ISR simultaneously. This is valid because OC0B output compare and TOIE0 overflow interrupt are independent features of Timer0. No conflict exists.

---

### 5.3 `usart_driver.h/.c`

ATmega328P USART0 at 9600 baud, 8N1. No URSEL bit needed (ATmega328P only quirk).

```
UBRR0H = (UBRR_VALUE >> 8)    // = 0x00
UBRR0L = (UBRR_VALUE & 0xFF)  // = 103
UCSR0B = (1<<TXEN0) | (1<<RXEN0)
UCSR0C = (1<<UCSZ01) | (1<<UCSZ00)   // 8-bit, 1 stop, no parity
```

**API:**
```c
void    USART_Init(void);
void    USART_Transmit(uint8_t data);
uint8_t USART_Receive(void);
void    USART_TransmitString(const char *str);
```

HC-05 wiring note: MCU TX (PD1) → 1kΩ → HC-05 RX → 2kΩ → GND (voltage divider: 5V → 3.33V). HC-05 TX → PD0/MCU RX direct (3.3V is valid high for 5V AVR).

---

### 5.4 `encoder.h/.c`

Encoder Channel A of Motor A → INT0 (PD2). Encoder Channel A of Motor B → INT1 (PD3). Both rising-edge triggered.

```c
// In EICRA:  ISC01=1, ISC00=1 → INT0 rising edge
//            ISC11=1, ISC10=1 → INT1 rising edge
// In EIMSK:  INT0=1, INT1=1
// Call sei() after init

volatile int32_t g_encoderA;   // Motor A pulse count (left motor)
volatile int32_t g_encoderB;   // Motor B pulse count (right motor)
```

**API:**
```c
void    Encoder_Init(void);
void    Encoder_Reset(void);           // Zero both counters atomically
int32_t Encoder_GetA(void);            // Atomic read of g_encoderA
int32_t Encoder_GetB(void);            // Atomic read of g_encoderB
```

ISRs:
```c
ISR(INT0_vect) { g_encoderA++; }
ISR(INT1_vect) { g_encoderB++; }
```

---

## 6. HAL Layer Specifications

### 6.1 `motor_hal.h/.c`

Wraps Timer PWM registers + GPIO direction registers. Applies balance trim.

```c
// Direction encoding:
// Motor A (Left):  Forward = IN1=1,IN2=0 | Reverse = IN1=0,IN2=1 | Stop = IN1=0,IN2=0
// Motor B (Right): Forward = IN3=1,IN4=0 | Reverse = IN3=0,IN4=1 | Stop = IN3=0,IN4=0

void Motor_Init(void);         // Set DDR for all direction + ENA/ENB PWM pins
void Motor_Forward(void);      // Both motors forward
void Motor_TurnLeft(void);     // Left=REVERSE, Right=FORWARD (pivot in place)
void Motor_TurnRight(void);    // Left=FORWARD, Right=REVERSE (pivot in place)
void Motor_Stop(void);         // Both motors stopped, OCR0B=OCR1A=0
void Motor_SetSpeed(uint8_t left_pwm, uint8_t right_pwm);
// Applies balance trim internally:
//   effective_left  = clamp(left_pwm  - LEFT_TRIM,  0, 255)
//   effective_right = clamp(right_pwm + RIGHT_TRIM,  0, 255)
//   then writes OCR0B and OCR1A
```

---

### 6.2 `sensor_hal.h/.c`

Manages the 3 HC-SR04 sensors via the ICP1 capture mechanism and a scheduler.

**How HC-SR04 works (bare-metal):**
1. Pull TRIG pin HIGH for ≥10 µs, then LOW.
2. Sensor emits ultrasonic burst; ECHO pin goes HIGH.
3. ECHO stays HIGH for a duration proportional to distance: `t_us = ECHO_high_time_us`.
4. Distance in cm = `t_us × 0.034 / 2`.

**ICP1 Capture Approach:**
- Set ICES1=1 (rising edge): ICP ISR fires when ECHO goes HIGH → record `ICR1` as `t_rise`.
- Toggle ICES1=0 (falling edge): ICP ISR fires when ECHO goes LOW → record `ICR1` as `t_fall`.
- `echo_ticks = t_fall - t_rise` (handle 16-bit overflow).
- Timer1 prescaler = 8 → tick = 0.5 µs → `distance_cm = echo_ticks × 0.5 / 58.0f`
  (equivalently: `distance_cm = echo_ticks / 116`).

**Sensor Scheduling State Machine (inside sensor_hal):**
```
SENSOR_IDLE → SENSOR_TRIG_LEFT  → SENSOR_WAIT_LEFT  → (result stored) →
              SENSOR_TRIG_FRONT → SENSOR_WAIT_FRONT → (result stored) →
              SENSOR_TRIG_RIGHT → SENSOR_WAIT_RIGHT → (result stored) →
              back to SENSOR_IDLE (waits for next call)
```
- Call `Sensor_ScheduleTick()` on every super-loop iteration.
- `Sensor_ScheduleTick()` is non-blocking; it checks elapsed time and current state.
- Each sensor is given a time slot of `SENSOR_CYCLE_US` (25 ms).
- After all 3 complete, results are available via `Sensor_GetDistance(SENSOR_LEFT/FRONT/RIGHT)`.
- Full refresh period ≈ 75 ms.

**API:**
```c
typedef enum { SENSOR_LEFT = 0, SENSOR_FRONT = 1, SENSOR_RIGHT = 2 } SensorID_t;

void     Sensor_Init(void);
void     Sensor_ScheduleTick(void);           // Call every super-loop iteration
uint16_t Sensor_GetDistance(SensorID_t id);   // Returns cm; 0 = out of range / not ready
uint8_t  Sensor_IsWall(SensorID_t id);        // 1 if distance <= WALL_PRESENT_CM
uint8_t  Sensor_IsLost(SensorID_t id);        // 1 if distance >  WALL_LOST_CM
```

**ICP1 ISR must be implemented in sensor_hal.c:**
```c
ISR(TIMER1_CAPT_vect) {
    if (TCCR1B & (1<<ICES1)) {           // Rising edge captured
        g_echo_rise = ICR1;
        TCCR1B &= ~(1<<ICES1);           // Switch to falling edge
    } else {                              // Falling edge captured
        uint16_t echo_ticks = ICR1 - g_echo_rise;
        g_raw_distance[g_active_sensor] = echo_ticks / 116;
        g_capture_done = 1;
        TIFR1 |= (1<<ICF1);              // Clear any stale flag
    }
}
```

---

## 7. FSM Specification

### States (8 total)

| ID | Name | Motor Action | Purpose |
|---|---|---|---|
| 0 | IDLE | Stop | Wait for start button |
| 1 | FORWARD | Both forward, PD-controlled | Main wall-follow state |
| 2 | ALIGN_LEFT | Both forward at ALIGN_SPEED | Advance to clear corner before left pivot |
| 3 | TURN_LEFT | Left=REV, Right=FWD at TURN_SPEED | Execute 90° left pivot |
| 4 | TURN_RIGHT | Left=FWD, Right=REV at TURN_SPEED | Execute 90° right pivot |
| 5 | POST_TURN | Both forward at SLOW_SPEED | Stabilize after pivot, re-acquire wall |
| 6 | WALL_LOST | Left=SLOW, Right=BASE (curve left) | Recover lost left wall |
| 7 | STOP | Stop | Terminal: track complete or emergency |

### Transition Table (18 transitions)

| # | From | To | Left | Front | Right | Condition | Priority |
|---|---|---|---|---|---|---|---|
| T1 | IDLE | FORWARD | — | — | — | Button pressed (50ms debounce) | — |
| T2 | FORWARD | STOP | LOST | — | LOST | Both walls absent: open space | 1 |
| T3 | FORWARD | ALIGN_LEFT | LOST | — | WALL | Left turn available | 2 |
| T4 | FORWARD | TURN_RIGHT | WALL | WALL | LOST | Right turn only | 3 |
| T5 | FORWARD | WALL_LOST | LOST | — | WALL | Left absent >500ms | 4 |
| T6 | ALIGN_LEFT | STOP | — | — | LOST | Open space during align | 1 |
| T7 | ALIGN_LEFT | TURN_LEFT | — | — | — | Align timer ≥ ALIGN_FORWARD_MS | 2 |
| T8 | ALIGN_LEFT | TURN_LEFT | — | WALL | — | Front blocked during align | 3 |
| T9 | TURN_LEFT | POST_TURN | — | — | — | Turn timer ≥ TURN_LEFT_MS | — |
| T10 | TURN_RIGHT | POST_TURN | — | — | — | Turn timer ≥ TURN_RIGHT_MS | — |
| T11 | POST_TURN | STOP | LOST | — | LOST | Open space | 1 |
| T12 | POST_TURN | FORWARD | WALL | — | — | Left wall re-acquired | 2 |
| T13 | POST_TURN | ALIGN_LEFT | LOST | — | WALL | Consecutive left turn | 3 |
| T14 | POST_TURN | WALL_LOST | LOST | — | — | Timeout 1s elapsed | 4 |
| T15 | WALL_LOST | STOP | LOST | — | LOST | Open space | 1 |
| T16 | WALL_LOST | FORWARD | WALL | — | — | Wall recovered | 2 |
| T17 | WALL_LOST | TURN_RIGHT | — | WALL | — | Hit wall during recovery | 3 |
| T18 | WALL_LOST | STOP | — | — | — | 3s timeout elapsed | 4 |

### Turn Logging
- Global `uint8_t g_turn_count` incremented in TURN_LEFT and TURN_RIGHT entry actions.
- Global `char g_turn_seq[32]` — append `'L'` or `'R'` on each turn entry.
- On entering STOP: call `Comms_SendTurnReport()`.

### FSM API
```c
typedef enum {
    STATE_IDLE = 0, STATE_FORWARD, STATE_ALIGN_LEFT,
    STATE_TURN_LEFT, STATE_TURN_RIGHT, STATE_POST_TURN,
    STATE_WALL_LOST, STATE_STOP
} FSM_State_t;

void FSM_Init(void);
void FSM_Update(uint16_t dist_left, uint16_t dist_front, uint16_t dist_right);
uint8_t FSM_IsComplete(void);   // Returns 1 when in STATE_STOP
FSM_State_t FSM_GetState(void);
```

---

## 8. PD Controller Design (Upgrade from P)

### Why PD Over P
The current P-only controller causes oscillation (hunting) around the desired distance because it reacts only to the current error. Adding the Derivative term damps the response by reacting to the **rate of change** of error, reducing overshoot.

### PD Control Law (runs in STATE_FORWARD only)
```
error      = DESIRED_DIST_CM − dist_left_cm
d_error    = error − prev_error              // Derivative: change in error this cycle
correction = (KP × error) + (KD × d_error)

left_pwm   = clamp(BASE_SPEED + correction,  SLOW_SPEED, 255)
right_pwm  = clamp(BASE_SPEED − correction,  SLOW_SPEED, 255)

prev_error = error                           // Update for next iteration
```

### Front-Wall Speed Reduction (inside STATE_FORWARD)
```
if (dist_front <= FRONT_SLOW_CM && dist_front > FRONT_STOP_CM):
    speed_factor = (dist_front - FRONT_STOP_CM) / (float)(FRONT_SLOW_CM - FRONT_STOP_CM)
    // speed_factor ranges 0.0 to 1.0 linearly
    effective_base = SLOW_SPEED + (uint8_t)(speed_factor * (BASE_SPEED - SLOW_SPEED))
    // Use effective_base instead of BASE_SPEED in the PD law above
```

### Tuning Guide (for human calibration)
1. Set `KD = 0`. Increase `KP` from 0 until robot follows wall but oscillates.
2. Reduce `KP` by ~20% to the last stable value.
3. Increase `KD` from 0 until oscillation is damped without making the robot sluggish.
4. Typical starting values: `KP = 8.0`, `KD = 4.0` — adjust per track.
5. `DESIRED_DIST_CM = 12` (about ¼ of 45cm corridor, leaving room to maneuver).

### Implementation Note
`prev_error` must be a `static float` inside `FSM_Update()` or a module-level variable in `fsm.c`. Reset it to 0 in `FSM_Init()` and also whenever the FSM re-enters STATE_FORWARD from POST_TURN or WALL_LOST (to prevent a derivative spike from a stale value).

---

## 9. Sensor Scheduling (3 Ultrasonics, 1 Capture Unit)

### The Constraint
- Arduino UNO R3 (ATmega328P) has: INT0 (PD2), INT1 (PD3), and ICP1 (PB0) as hardware capture resources.
- INT0 and INT1 are consumed by motor encoders A and B.
- **ICP1 (Timer1 Input Capture) is the sole remaining capture unit for all 3 sensors.**

### Scheduling Strategy: Round-Robin Time-Sliced
Only **one sensor is triggered at a time**. The ECHO pins of all 3 sensors are connected to ICP1 (D8). Only one TRIG is pulsed in any given slot; the other two sensors sit idle (ECHO = LOW because no burst was sent).

```
Timeline (non-blocking, driven by millis() comparisons):

t=0ms:   Trigger LEFT   sensor TRIG (10µs pulse) → ICP1 captures rising then falling → store dist_left
t=25ms:  Trigger FRONT  sensor TRIG              → ICP1 captures → store dist_front
t=50ms:  Trigger RIGHT  sensor TRIG              → ICP1 captures → store dist_right
t=75ms:  Cycle repeats from LEFT
```

### Timeout Handling
If ECHO never goes HIGH within 25ms (no echo return = open space or sensor fault):
- `g_raw_distance[active] = 400` (out of range, > any wall threshold)
- Move to next sensor slot.

### Implementation Detail
`Sensor_ScheduleTick()` must be a non-blocking state machine. It uses `millis()` for timing ticks and the `g_capture_done` flag (set in ICP ISR) to know when a measurement completes. It must NEVER use `_delay_us()`, `_delay_ms()`, or any blocking wait.

The only blocking operation allowed is the 10µs TRIG pulse — implemented as a tight loop counting NOPs at 16MHz (10µs × 16MHz = 160 cycles):
```c
static inline void trig_pulse_10us(volatile uint8_t *port, uint8_t pin) {
    *port |=  (1 << pin);
    _delay_us(10);          // <-- THIS IS THE ONLY PERMITTED _delay_us USAGE
    *port &= ~(1 << pin);
}
```
All other timing is non-blocking (millis-based).

---

## 10. Motor Imbalance Calibration

### Problem
Setting both motors to the same PWM value (e.g., 200) causes the robot to turn rather than drive straight, because the two motors have different mechanical characteristics (friction, gear efficiency, winding resistance).

### Solution: Static Balance Trim
Define `LEFT_TRIM` and `RIGHT_TRIM` in `config.h` (Section 5.1). Applied inside `Motor_SetSpeed()`:
```c
void Motor_SetSpeed(uint8_t left_pwm, uint8_t right_pwm) {
    int16_t l = (int16_t)left_pwm  - LEFT_TRIM;
    int16_t r = (int16_t)right_pwm + RIGHT_TRIM;
    if (l < 0)   l = 0;   if (l > 255) l = 255;
    if (r < 0)   r = 0;   if (r > 255) r = 255;
    Motor_SetLeftSpeed((uint8_t)l);
    Motor_SetRightSpeed((uint8_t)r);
}
```

### Calibration Procedure (hardware step — must be done before FSM testing)
1. Disable PD controller temporarily (set `KP=0, KD=0`).
2. Set both motors to `BASE_SPEED` in open straight space.
3. Observe direction of drift.
4. If drifts **right**: increase `RIGHT_TRIM` in steps of 5.
5. If drifts **left**: increase `LEFT_TRIM` in steps of 5.
6. Repeat until robot travels straight for ≥ 1 meter.
7. Re-enable PD controller.

### Dynamic Balance During PD Control
Once static trim is applied, the PD controller handles residual dynamic imbalance (varying load, surface changes). The PD correction is applied **after** the base trim:
```
left_pwm_final  = Motor_Trim(BASE_SPEED + correction) - LEFT_TRIM
right_pwm_final = Motor_Trim(BASE_SPEED - correction) + RIGHT_TRIM
```
`Motor_SetSpeed()` already handles this layering.

---

## 11. Communication Layer

### `comms_app.h/.c`

Called once when the FSM enters STATE_STOP. Formats and transmits the turn report over UART to the HC-05.

Expected output format (matches project spec):
```
Turns: 5
Sequence: L, R, R, L, L
```

Implementation:
```c
void Comms_SendTurnReport(void) {
    char buf[8];
    USART_TransmitString("Turns: ");
    itoa(g_turn_count, buf, 10);
    USART_TransmitString(buf);
    USART_TransmitString("\r\nSequence: ");
    for (uint8_t i = 0; i < g_turn_count; i++) {
        USART_Transmit((uint8_t)g_turn_seq[i]);
        if (i < g_turn_count - 1) USART_TransmitString(", ");
    }
    USART_TransmitString("\r\n");
}
```

Note: `itoa()` is available in `<stdlib.h>` on AVR-libc. No Arduino `Serial` class is used anywhere.

---

## 12. PlatformIO Project Structure

### `platformio.ini`
```ini
[env:uno]
platform  = atmelavr
board     = uno
framework = arduino

; *** OVERRIDE: We use bare-metal avr-libc, not Arduino framework ***
; Use the following instead to target bare-metal:
```

> **Important:** PlatformIO with `framework = arduino` still permits bare-metal register access via `<avr/io.h>` etc. However, it will link in the Arduino startup and timer initialization code, which conflicts with our Timer0 reconfiguration. 

**Recommended approach — use `framework = none` with custom build flags:**
```ini
[env:uno_baremetal]
platform        = atmelavr
board           = uno
framework       =               ; empty = no framework
build_flags     = -DF_CPU=16000000UL -mmcu=atmega328p -Os
build_unflags   = -std=gnu11
build_flags     += -std=c11
upload_protocol = arduino
monitor_speed   = 9600
```

With `framework` empty, you must provide your own `main()` function (which we do) and there is no Arduino `setup()`/`loop()` wrapper. All `<avr/io.h>`, `<avr/interrupt.h>`, `<util/delay.h>`, `<stdlib.h>` headers are fully available from avr-libc.

### Directory Layout
```
wall_robot/
├── platformio.ini
├── include/
│   └── config.h
└── src/
    ├── main.c
    ├── mcal/
    │   ├── gpio_driver.h
    │   ├── gpio_driver.c
    │   ├── timer_driver.h
    │   ├── timer_driver.c
    │   ├── usart_driver.h
    │   ├── usart_driver.c
    │   ├── encoder.h
    │   └── encoder.c
    ├── hal/
    │   ├── motor_hal.h
    │   ├── motor_hal.c
    │   ├── sensor_hal.h
    │   └── sensor_hal.c
    └── app/
        ├── fsm.h
        ├── fsm.c
        ├── comms_app.h
        └── comms_app.c
```

### `main.c` Skeleton
```c
#include <avr/io.h>
#include <avr/interrupt.h>
#include "config.h"
#include "mcal/gpio_driver.h"
#include "mcal/timer_driver.h"
#include "mcal/usart_driver.h"
#include "mcal/encoder.h"
#include "hal/motor_hal.h"
#include "hal/sensor_hal.h"
#include "app/fsm.h"
#include "app/comms_app.h"

int main(void) {
    /* --- Init --- */
    GPIO_Init();
    Timer0_PWM_Init();          // Left motor PWM + systick OVF
    Timer0_Systick_Init();      // Systick OVF ISR (same timer, independent feature)
    Timer1_PWM_ICP_Init();      // Right motor PWM + sensor ICP1
    USART_Init();
    Encoder_Init();             // Calls sei() — global interrupts enabled here
    Motor_Init();
    Sensor_Init();
    FSM_Init();

    USART_TransmitString("Robot Ready\r\n");

    /* --- Super Loop --- */
    while (1) {
        /* 1. Non-blocking sensor scheduling tick */
        Sensor_ScheduleTick();

        /* 2. Read latest sensor results */
        uint16_t dl = Sensor_GetDistance(SENSOR_LEFT);
        uint16_t df = Sensor_GetDistance(SENSOR_FRONT);
        uint16_t dr = Sensor_GetDistance(SENSOR_RIGHT);

        /* 3. FSM update */
        FSM_Update(dl, df, dr);

        /* 4. Check completion */
        if (FSM_IsComplete()) {
            Motor_Stop();
            Comms_SendTurnReport();
            break;
        }
    }

    while (1) { /* Idle forever after completion */ }
    return 0;
}
```

---

## 13. Open Questions / Calibration TODO

These items require **physical hardware testing** and cannot be determined analytically. The code should use the `config.h` constants; update the constants after physical calibration.

| Item | Current Value | How to Calibrate |
|---|---|---|
| `RIGHT_TRIM` | 15 | Set KP=KD=0. Drive straight. Adjust until straight. |
| `TURN_LEFT_MS` | 450 ms | Execute a pivot; measure overshoot/undershoot. Adjust ±25ms increments. |
| `TURN_RIGHT_MS` | 450 ms | Same as above for right turn. |
| `DESIRED_DIST_CM` | 12 cm | Measure robot width (≤20cm) vs corridor (45cm). 12cm leaves ≥13cm on each side. Adjust if robot tracks too close or far. |
| `KP` | 8.0 | Set KD=0, increase KP until oscillation. Back off 20%. |
| `KD` | 4.0 | Add incrementally until oscillation damps. |
| `WALL_PRESENT_CM` | 35 cm | Measure corridor half-width with robot centered. Should be ~22cm. Set threshold at ~35cm so wall is "present" anywhere in the corridor. |
| `ALIGN_FORWARD_MS` | 300 ms | Empirical: robot must clear the corner before pivoting. Shorter if it overshoots into the turn wall. |
| `POST_TURN_TIMEOUT` | 1000 ms | If robot never finds the wall after a turn within 1s, something went wrong. Adjust based on observed behavior. |
| Echo timeout for sensors | 25 ms | HC-SR04 echo pulse for 400cm (max range) = ~23ms. 25ms is safe. |

---

*End of specification. All agents implementing code from this document must:*
1. *Include `config.h` for all constants — never hardcode magic numbers.*
2. *Never call any Arduino API function.*
3. *Never use `_delay_ms()` anywhere except the 10µs TRIG pulse (`_delay_us(10)`).*
4. *Declare all ISR-shared variables as `volatile`.*
5. *Save and restore SREG for any multi-byte atomic read of a volatile variable.*

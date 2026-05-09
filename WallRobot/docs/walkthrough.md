# Wall-Following Robot — Implementation Walkthrough

## Summary

Built the complete bare-metal ATmega328P firmware for a left-wall-following autonomous robot. **17 source files** across a 3-layer architecture, compiling with **zero errors and zero warnings**.

## Build Results

| Metric | Value | Capacity | Usage |
|---|---|---|---|
| **RAM** | 189 bytes | 2,048 bytes | **9.2%** |
| **Flash** | 4,142 bytes | 32,256 bytes | **12.8%** |

> [!TIP]
> Plenty of headroom — only ~10% of each resource used. Room for future features without concern.

---

## Project Structure

```
RobotFirmware/
├── platformio.ini              ← Bare-metal primary + Arduino secondary env
├── include/
│   └── config.h                ← ALL constants and tuning parameters
├── src/
│   ├── main.c                  ← Init sequence + super-loop
│   ├── mcal/                   ← Register-level drivers
│   │   ├── gpio_driver.h/.c    ← Pin DDR + pull-up init
│   │   ├── timer_driver.h/.c   ← Timer0 PWM+systick, Timer1 PWM+ICP
│   │   ├── usart_driver.h/.c   ← UART 9600 8N1
│   │   └── encoder.h/.c        ← INT0/INT1 pulse counting
│   ├── hal/                    ← Hardware abstraction
│   │   ├── motor_hal.h/.c      ← Direction + speed + balance trim
│   │   └── sensor_hal.h/.c     ← 3-sensor ICP1 round-robin scheduler
│   └── app/                    ← Application logic
│       ├── fsm.h/.c            ← 8-state FSM + PD controller
│       └── comms_app.h/.c      ← Bluetooth turn report
└── docs/
    └── wall_robot_project_spec.md
```

---

## What Was Built

### Phase 1 — Project Reconfiguration
- Replaced default Arduino template with bare-metal environment (`framework =` empty)
- Kept `[env:uno]` Arduino environment as secondary for quick smoke tests
- Deleted the default `main.cpp` template

### Phase 2 — `config.h`
- All 30+ compile-time constants from the spec
- PD tuning: `KP=8.0`, `KD=4.0`, `DESIRED_DIST_CM=12`
- Motor speeds, balance trim, sensor thresholds, FSM timings
- `DEBUG_UART=1` toggle + `DEBUG_INTERVAL_MS=200` for development
- `F_CPU` guarded with `#ifndef` to avoid PlatformIO redefinition

### Phase 3 — MCAL Drivers
| Module | Key Features |
|---|---|
| **gpio_driver** | DDR setup for 10 GPIO pins (motor direction, sensor TRIG, echo input, button pull-up) |
| **timer_driver** | Timer0 dual-use (OC0B PWM + systick OVF ISR), Timer1 dual-use (OC1A PWM + ICP1 capture), `millis()` with atomic SREG read |
| **usart_driver** | 9600 baud 8N1, blocking TX/RX, `TransmitString`, `TransmitU16` for debug |
| **encoder** | INT0/INT1 rising-edge ISRs, atomic 32-bit read/reset |

### Phase 4 — HAL Modules
| Module | Key Features |
|---|---|
| **motor_hal** | `Forward/TurnLeft/TurnRight/Stop` direction encoding, `SetSpeed` with `LEFT_TRIM`/`RIGHT_TRIM` balance calibration clamped to 0–255 |
| **sensor_hal** | 7-state round-robin scheduler (IDLE→TRIG→WAIT for each of 3 sensors), ICP1 ISR with rising/falling edge toggle, 25ms timeout per slot, `IsWall`/`IsLost` threshold helpers |

### Phase 5 — Application Layer
| Module | Key Features |
|---|---|
| **fsm** | 8 states, 18 transitions with priority ordering, PD controller in FORWARD state with front-wall speed reduction, wall-lost debounce (500ms), turn logging (`g_turn_seq[32]`) |
| **comms_app** | Formats "Turns: N\r\nSequence: L, R, ...\r\n" via UART using `itoa()` from avr-libc |

### Phase 6 — Main Super-Loop
- Init order: GPIO → Timer0 PWM → Systick → Timer1 PWM+ICP → USART → Encoder → Motor → Sensor → FSM
- Loop: `Sensor_ScheduleTick()` → read distances → `FSM_Update()` → debug print → completion check
- Debug mode prints `S:FWD L:12 F:45 R:23 T:3` every 200ms

---

## Compliance Checklist

| Rule | Status |
|---|---|
| No Arduino APIs (digitalWrite, analogRead, delay, etc.) | ✅ |
| No `_delay_ms()` anywhere | ✅ |
| Only `_delay_us(10)` in TRIG pulse | ✅ |
| All ISR-shared vars declared `volatile` | ✅ |
| Atomic reads with SREG save/restore | ✅ |
| All constants from `config.h` — no magic numbers | ✅ |

---

## Next Steps (Hardware Testing)

1. **Flash & UART test**: Connect via USB, open serial monitor at 9600 baud → should see "Robot Ready" + debug output
2. **Motor smoke test**: Comment out FSM, call `Motor_Forward()` + `Motor_SetSpeed(160, 160)` → verify both motors spin
3. **Motor trim calibration**: Set `KP=0, KD=0`, run straight, adjust `RIGHT_TRIM` in `config.h`
4. **Sensor test**: Wire 3 HC-SR04s, verify distance readings in debug output
5. **Full FSM test**: Place in corridor, press button, observe wall-following behavior
6. **Bluetooth test**: Pair HC-05 with PC terminal, verify turn report after track completion

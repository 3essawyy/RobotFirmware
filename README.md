# Wall-Following Autonomous Robot

**CMPS445 — Embedded Systems | Spring 2026**

This repository contains the firmware for an autonomous, left-wall-following robot. The project is built for the **ATmega328P (Arduino UNO R3)** using **bare-metal register-level C** within the PlatformIO ecosystem. 

**Zero Arduino APIs** (`digitalWrite`, `analogRead`, `delay`, `millis`, etc.) are used in this codebase. Every peripheral (GPIO, Timers, USART, External Interrupts) is configured and controlled directly via hardware registers.

## Features

- **Bare-Metal C Architecture**: Structured into three distinct layers: MCAL (Drivers), HAL (Abstractions), and Application (FSM & Logic).
- **Non-Blocking Sensor Scheduler**: Uses a round-robin time-sliced scheduler and Timer1 Input Capture (ICP1) to manage 3 HC-SR04 ultrasonic sensors without blocking the main loop.
- **Proportional-Derivative (PD) Control**: Smooth wall-following logic to maintain a desired distance from the left wall, reducing oscillation.
- **Hardware-Calibrated Motor Trim**: Static PWM trimming to ensure the robot drives straight despite mechanical differences in the DC motors.
- **8-State Navigation FSM**: Handles wall following, corner alignment, 90° pivots, and wall-lost recovery.
- **Bluetooth Telemetry**: Transmits the sequence of turns (e.g., `L, R, L`) over UART to an HC-05 module upon track completion.

---

## Hardware Components

| Component | Part | Notes |
|---|---|---|
| **MCU** | ATmega328P (Arduino UNO R3) | 16MHz, 5V Logic |
| **Motor Driver** | L298N Module | Driven by Timer0/Timer1 PWM |
| **Motors** | 2× DC Gear Motors | Includes Hall effect encoders (INT0/INT1) |
| **Sensors** | 3× HC-SR04 Ultrasonic | Left, Front, Right. Shared ECHO bus to ICP1. |
| **Comms** | HC-05 Bluetooth Module | UART 9600 baud (MCU TX → Voltage Divider → HC-05 RX) |
| **Power** | 2S Li-ion (7.4V) | Powers L298N; 5V regulator powers MCU |

---

## Pin Mapping

| Arduino Pin | ATmega328P Port | Assigned Function | Direction |
|---|---|---|---|
| **D2** | PD2 / INT0 | Encoder Motor A — Channel A | Input |
| **D3** | PD3 / INT1 | Encoder Motor B — Channel A | Input |
| **D5** | PD5 / OC0B | ENA — Left Motor PWM | Output |
| **D6** | PD6 | IN2 — Left Motor Direction 2 | Output |
| **D7** | PD7 | IN1 — Left Motor Direction 1 | Output |
| **D8** | PB0 / ICP1 | HC-SR04 ECHO — Sensor bus (shared) | Input |
| **D9** | PB1 / OC1A | ENB — Right Motor PWM | Output |
| **D10** | PB2 | IN3 — Right Motor Direction 1 | Output |
| **D11** | PB3 | IN4 — Right Motor Direction 2 | Output |
| **D12** | PB4 | Left sensor TRIG | Output |
| **D13** | PB5 | Front sensor TRIG | Output |
| **A0** | PC0 | Right sensor TRIG | Output |
| **A1** | PC1 | Start button (active LOW) | Input |
| **D0** | PD0 / RXD | HC-05 TX → MCU RX | Input |
| **D1** | PD1 / TXD | MCU TX → HC-05 RX | Output |

---

## Building and Flashing

This project uses **PlatformIO**. 

1. Install [PlatformIO IDE](https://platformio.org/) for VSCode or the PlatformIO CLI.
2. Clone this repository.
3. Build the bare-metal environment:
   ```bash
   pio run -e uno_baremetal
   ```
4. Connect your Arduino UNO via USB and upload:
   ```bash
   pio run -e uno_baremetal -t upload
   ```
5. Open the Serial Monitor to view debug output (9600 baud):
   ```bash
   pio device monitor -b 9600
   ```

---

## Configuration & Tuning

All tuneable parameters, thresholds, and calibration constants live in `include/config.h`. **Never hardcode magic numbers in the source files.**

Key sections in `config.h`:
- `DEBUG_UART`: Toggle the 200ms debug telemetry stream.
- `KP` / `KD`: PD Controller gains for wall following.
- `LEFT_TRIM` / `RIGHT_TRIM`: Motor balance calibration values.
- `ALIGN_FORWARD_MS` / `TURN_LEFT_MS`: FSM timing constants for cornering.

> **Note on Hardware Testing:** For a step-by-step guide on bringing up the hardware, calibrating the motor trim, and tuning the FSM, please refer to the `hw_testing_guide.md` provided during the build phase.

---

## Software Architecture

```
src/
├── main.c                  # Init sequence + super-loop
├── mcal/                   # Microcontroller Abstraction Layer
│   ├── gpio_driver.c       # Pin direction initialization
│   ├── timer_driver.c      # PWM, Systick (millis), and ICP1 capture
│   ├── usart_driver.c      # 9600 baud 8N1 UART communication
│   └── encoder.c           # INT0/INT1 hardware interrupts
├── hal/                    # Hardware Abstraction Layer
│   ├── motor_hal.c         # Direction control and trimmed PWM wrapper
│   └── sensor_hal.c        # Non-blocking 3-sensor ICP1 round-robin scheduler
└── app/                    # Application Layer
    ├── fsm.c               # 8-state navigation FSM and PD Controller
    └── comms_app.c         # Bluetooth turn sequence formatting
```

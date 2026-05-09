# WallRobot Arduino IDE Sketch

Open the `WallRobot` folder in the Arduino IDE and compile it as an `Arduino Uno`.

This folder is a flattened copy of the bare-metal firmware so the Arduino IDE can index the sources without the original `src/` and `include/` layout. The firmware logic is still register-level AVR code; the sketch only uses Arduino's `setup()` / `loop()` entrypoints so it can coexist with the Arduino core's built-in `main()`.

Because the Arduino core already owns Timer0 overflow and `millis()`, the sketch copy reuses the core timebase instead of installing its own Timer0 overflow ISR. That avoids the duplicate `__vector_16` / `millis` linker error in the Arduino IDE.

Files included here:

- `WallRobot.ino` is the Arduino sketch entrypoint.
- The `.c` and `.h` files are flattened copies of the MCAL, HAL, and app layers.
- `config.h` contains the same tuning constants as the PlatformIO project.

By default `DEBUG_UART` is disabled in `config.h` so the HC-05 output stays limited to the final turn report required by the project spec.

For USB sensor bring-up, this sketch copy can be switched into monitor-only mode. In that mode it prints sensor distances to the Arduino IDE Serial Monitor at `9600` baud and keeps the motors stopped. Disconnect the HC-05 `TXD/RXD` from `D0/D1` while using the USB Serial Monitor, because the Arduino USB serial interface and HC-05 share the same UART pins.

The current diagnostic configuration also enables a front-only mode, so only the front sensor is triggered and reported. That helps isolate shared-bus/scheduler issues from a single-sensor wiring problem.

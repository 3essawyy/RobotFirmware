# Hardware Testing Guide & Calibration Checklist

This guide provides a systematic, bottom-up approach to testing the physical hardware of the wall-following robot. Because embedded systems debug can be difficult, **do not skip steps or jump straight to the full track run**.

Before starting, ensure your robot is elevated (wheels off the ground) for the initial motor tests to prevent it from driving off the table.

---

## Phase 1: Brain & Communication (UART)
*Verify the MCU is running our code and can talk to the PC.*

- [ ] **Flash the Firmware:** Connect the Arduino UNO to your PC via USB and upload the code using PlatformIO (`Upload` button).
- [ ] **Open Serial Monitor:** Open the PlatformIO serial monitor (baud rate: 9600).
- [ ] **Verify Boot Message:** Press the RESET button on the Arduino. You should immediately see `Robot Ready` in the serial monitor.
- [ ] **Verify Debug Stream:** Since `DEBUG_UART` is set to `1` in `config.h`, you should see a continuous stream of status messages every 200ms looking like: `S:IDLE L:400 F:400 R:400 T:0`.
- [ ] **Connect HC-05 (Optional for now):** Disconnect USB. Connect the HC-05 Bluetooth module (TX to PD0/RX, RX to PD1/TX through a voltage divider). Pair it with your PC and open a Bluetooth terminal (e.g., TeraTerm, PuTTY). Verify you still receive the debug stream. *If not, check your voltage divider and TX/RX crossover wiring.*

---

## Phase 2: Sensors (HC-SR04)
*Verify all three ultrasonic sensors are firing correctly without interference.*

> [!WARNING]
> **Wiring the ECHO bus:** You must physically wire the ECHO pins of all three sensors together into a single wire that goes to Arduino Pin D8 (PB0 / ICP1). TRIG pins must remain separate (Left=D12, Front=D13, Right=A0).

- [ ] **Test Left Sensor:** Place an object about 10cm from the LEFT sensor. Watch the UART debug stream. `L:` should change from `400` (Out of Range) to `~10`. Move the object back and forth to ensure it updates smoothly and accurately.
- [ ] **Test Front Sensor:** Repeat the above process for the FRONT sensor. Verify the `F:` value changes accurately.
- [ ] **Test Right Sensor:** Repeat the above process for the RIGHT sensor. Verify the `R:` value changes accurately.
- [ ] **Interference Check:** Keep an object in front of the Left sensor, and another in front of the Front sensor. Verify that moving one object *does not* affect the reading of the other sensor in the debug stream.

---

## Phase 3: Motor Smoke Test
*Verify the H-Bridge (L298N) and motor wiring are correct.*

> [!IMPORTANT]
> **Preparation:** Keep the wheels **OFF the ground** (prop the chassis on a block).
> Temporarily edit `src/main.c`: comment out `FSM_Update(dl, df, dr);` and add `Motor_SetSpeed(160, 160); Motor_Forward();` just below it. Flash the code.

- [ ] **Left Motor Forward Check:** Is the left wheel spinning forward? If it spins backward, flip the IN1 and IN2 wires connecting the L298N to the Arduino.
- [ ] **Right Motor Forward Check:** Is the right wheel spinning forward? If it spins backward, flip the IN3 and IN4 wires.
- [ ] **Turn Logic Check:** Change `Motor_Forward();` to `Motor_TurnLeft();` and re-flash. The left wheel should spin backward, and the right wheel should spin forward. 
- [ ] **Restore Code:** Remove the hardcoded motor commands and uncomment `FSM_Update(dl, df, dr);`. Re-flash.

---

## Phase 4: Motor Trim Calibration
*Fix hardware drift so the robot drives straight blindly.*

> [!IMPORTANT]
> **Preparation:** Put the robot on the actual floor/surface of the maze.
> In `include/config.h`, temporarily set `KP = 0.0f` and `KD = 0.0f` to disable the PD controller. Set `LEFT_TRIM = 0` and `RIGHT_TRIM = 0`. Flash the code.

- [ ] **Drive Test:** Press the start button. The robot will enter `STATE_FORWARD` and drive. Watch it carefully for 1-2 meters.
- [ ] **Analyze Drift:** 
    - Does it curve to the **RIGHT**? The right motor is weaker. In `config.h`, increase `RIGHT_TRIM` by 10 (e.g., `#define RIGHT_TRIM 10`).
    - Does it curve to the **LEFT**? The left motor is weaker. In `config.h`, increase `LEFT_TRIM` by 10.
- [ ] **Iterate:** Re-flash and re-test. Repeat this process, tweaking the trims in increments of 2-5 until the robot drives as straight as an arrow for at least 1.5 meters.
- [ ] **Restore PD:** Once straight, reset `KP = 8.0f` and `KD = 4.0f` in `config.h`.

---

## Phase 5: Encoders (Optional but Good for Verification)
*Ensure the interrupts are catching the motor ticks.*

- [ ] **Test Ticks:** With the robot wheels off the ground, manually spin the left wheel. 
- [ ] **Read Memory:** We don't have a debug print for encoders by default. Temporarily modify the `DEBUG_UART` block in `main.c` to print `Encoder_GetA()` and `Encoder_GetB()`. 
- [ ] **Verify:** Spin the wheels and watch the numbers count up. If they remain 0, check the wiring to D2 (INT0) and D3 (INT1).

---

## Phase 6: PD Controller Tuning (Wall Following)
*Get the robot to hug the left wall smoothly.*

> [!TIP]
> Place the robot parallel to a straight, long wall (no corners yet) about 12cm away (`DESIRED_DIST_CM`).

- [ ] **Baseline Test:** Press start. Does it follow the wall? 
- [ ] **Oscillation (Hunting):** Does the robot aggressively wobble left and right like a snake?
    - *Fix:* Your `KP` is too high, or `KD` is too low. Try reducing `KP` to `6.0` or increasing `KD` to `5.0`.
- [ ] **Sluggishness:** Does the robot slowly drift away from or into the wall without correcting fast enough?
    - *Fix:* Your `KP` is too low. Increase `KP` to `10.0` or `12.0`.
- [ ] **Testing Distances:** Place the robot too close to the wall (5cm) and press start. It should smoothly steer away to 12cm. Place it too far (20cm) and press start. It should smoothly steer towards the wall to 12cm.

---

## Phase 7: FSM & Cornering
*Tune the delays for a perfect 90-degree turn.*

- [ ] **Approach a Corner:** Build an L-shaped left turn. Let the robot follow the wall into the corner.
- [ ] **Observe ALIGN_LEFT:** When the left wall ends, the robot enters `ALIGN_LEFT` for `ALIGN_FORWARD_MS` (default 300ms). Does the robot's rear wheel perfectly clear the corner before pivoting?
    - *Adjust:* If it turns too early and clips the wall, increase `ALIGN_FORWARD_MS`. If it drives too far past the corner, decrease it.
- [ ] **Observe TURN_LEFT:** The robot will pivot for `TURN_LEFT_MS` (default 450ms). Does it turn exactly 90 degrees?
    - *Adjust:* If it over-rotates (e.g., 100 degrees), decrease `TURN_LEFT_MS`. If it under-rotates (e.g., 70 degrees), increase it.
- [ ] **Test Right Turns:** Create a scenario where the front is blocked and the left is a continuous wall (a right turn). Observe the pivot and adjust `TURN_RIGHT_MS` if it doesn't hit 90 degrees perfectly.
- [ ] **Test Wall Lost:** Remove the wall entirely. The robot should drive straight for `WALL_LOST_DEBOUNCE` (500ms), then curve left looking for the wall. If it doesn't find it in 3 seconds, it should `STOP`.

---

## Phase 8: Final Run & Comms Reporting
*The final graduation test.*

- [ ] **Set `DEBUG_UART 0`:** In `config.h`, set `#define DEBUG_UART 0` and recompile. You do not want the 200ms debug prints slowing down the FSM loop during the final run.
- [ ] **Run the Maze:** Place the robot at the start of your maze. Pair your PC to the HC-05 via Bluetooth and open TeraTerm/PuTTY.
- [ ] **Start:** Press the start button. The robot should autonomously navigate the track.
- [ ] **Finish Line:** At the end of the track (open space on all sides), the robot should `STOP`.
- [ ] **Verify Report:** Look at your Bluetooth terminal. You should immediately see the final turn report:
    ```
    Turns: 5
    Sequence: L, R, L, L, R
    ```
- [ ] **Celebrate:** You're done!

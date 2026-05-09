/*******************************************************************************
 * sensor_hal.h — 3× HC-SR04 ultrasonic sensor management via ICP1
 *
 * HAL Layer | ATmega328P bare-metal
 *
 * Three sensors (Left, Front, Right) are triggered one at a time.
 * Left ECHO uses ICP1 (D8); Front/Right ECHO use pin-change interrupts
 * on A2/A3 with Timer1 as the shared timestamp source.
 * Full refresh period ≈ 75ms.
 ******************************************************************************/
#ifndef SENSOR_HAL_H_
#define SENSOR_HAL_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Sensor identifiers */
typedef enum {
    SENSOR_LEFT  = 0,
    SENSOR_FRONT = 1,
    SENSOR_RIGHT = 2
} SensorID_t;

/**
 * @brief Initialize sensor pins and internal state.
 *        TRIG pins set as output, ECHO (ICP1) as input.
 *        ICP1 interrupt already enabled by Timer1_PWM_ICP_Init().
 */
void Sensor_Init(void);

/**
 * @brief Non-blocking scheduler tick — call on every super-loop iteration.
 *        Manages the round-robin trigger/capture state machine.
 *        NEVER blocks; uses millis() for timing.
 */
void Sensor_ScheduleTick(void);

/**
 * @brief Get the last measured distance for a sensor.
 * @param id  SENSOR_LEFT, SENSOR_FRONT, or SENSOR_RIGHT.
 * @return Distance in cm (0 = not ready; SENSOR_OOR_CM = out of range).
 */
uint16_t Sensor_GetDistance(SensorID_t id);

/**
 * @brief Check if a wall is present (distance ≤ WALL_PRESENT_CM).
 * @param id  Sensor to check.
 * @return 1 if wall present, 0 otherwise.
 */
uint8_t Sensor_IsWall(SensorID_t id);

/**
 * @brief Check if the wall is lost (distance > WALL_LOST_CM).
 * @param id  Sensor to check.
 * @return 1 if wall lost, 0 otherwise.
 */
uint8_t Sensor_IsLost(SensorID_t id);

#ifdef __cplusplus
}
#endif

#endif /* SENSOR_HAL_H_ */

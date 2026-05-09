/*******************************************************************************
 * sensor_hal.c — 3× HC-SR04 ultrasonic sensor management via ICP1
 *
 * HAL Layer | ATmega328P bare-metal
 *
 * Scheduling strategy: Round-robin time-sliced.
 * Only one sensor is triggered per 25ms slot. All 3 ECHO pins are wired
 * to ICP1 (PB0). The ICP ISR captures rising then falling edge to measure
 * echo pulse width. Distance = echo_ticks / 116 (with prescaler /8 → 0.5µs).
 *
 * State machine:
 *   IDLE → TRIG_LEFT → WAIT_LEFT → TRIG_FRONT → WAIT_FRONT →
 *          TRIG_RIGHT → WAIT_RIGHT → IDLE
 ******************************************************************************/
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>
#include "sensor_hal.h"
#include "config.h"
#include "mcal/timer_driver.h"

/* ---- Internal state machine states ---- */
typedef enum {
    SS_IDLE,
    SS_TRIG_LEFT,   SS_WAIT_LEFT,
    SS_TRIG_FRONT,  SS_WAIT_FRONT,
    SS_TRIG_RIGHT,  SS_WAIT_RIGHT
} SensorScheduleState_t;

/* ---- ISR-shared variables (must be volatile) ---- */
static volatile uint16_t g_echo_rise   = 0;
static volatile uint16_t g_raw_distance[3] = {SENSOR_OOR_CM, SENSOR_OOR_CM, SENSOR_OOR_CM};
static volatile uint8_t  g_capture_done = 0;
static volatile uint8_t  g_active_sensor = 0;
static volatile uint32_t g_timer1_overflows = 0;
static volatile uint32_t g_echo_rise_ticks = 0;

/* ---- Module-level state ---- */
static SensorScheduleState_t s_state = SS_IDLE;
static uint32_t s_slot_start_ms = 0;

/* ---- 10µs trigger pulse (ONLY permitted _delay_us usage) ---- */
static inline void trig_pulse_10us(volatile uint8_t *port, uint8_t pin) {
    *port |=  (1 << pin);
    _delay_us(10);
    *port &= ~(1 << pin);
}

/* ---- Prepare ICP1 for a new capture ---- */
static void icp_prepare(void) {
    g_capture_done = 0;
    /* Set to capture rising edge first */
    TCCR1B |= (1 << ICES1);
    /* Clear any pending capture/overflow flags */
    TIFR1 |= (1 << ICF1) | (1 << TOV1);
}

static uint8_t slot_complete(uint32_t now, uint8_t sensor_id, SensorScheduleState_t next_state) {
    uint32_t elapsed = now - s_slot_start_ms;

    if (!g_capture_done && elapsed >= SENSOR_TIMEOUT_MS) {
        g_raw_distance[sensor_id] = SENSOR_OOR_CM;
        g_capture_done = 1;
    }

    if (g_capture_done && elapsed >= SENSOR_CYCLE_MS) {
        s_state = next_state;
        return 1;
    }

    return 0;
}

/* ========================================================================== */
/*  ICP1 ISR — capture echo pulse width                                       */
/* ========================================================================== */
ISR(TIMER1_OVF_vect) {
    g_timer1_overflows++;
}

ISR(TIMER1_CAPT_vect) {
    uint32_t overflows = g_timer1_overflows;
    uint16_t captured = ICR1;

    /* If an overflow is pending and the captured timer value is near zero,
     * include that wrap in the extended timestamp. */
    if ((TIFR1 & (1 << TOV1)) && (captured < 128U)) {
        overflows++;
    }

    if (TCCR1B & (1 << ICES1)) {
        /* Rising edge captured — record start time */
        g_echo_rise = captured;
        g_echo_rise_ticks = (overflows << 8) + captured;
        /* Switch to falling edge */
        TCCR1B &= ~(1 << ICES1);
    } else {
        /* Falling edge captured — compute pulse width across any PWM wraps */
        uint32_t echo_fall_ticks = (overflows << 8) + captured;
        uint32_t echo_ticks = echo_fall_ticks - g_echo_rise_ticks;

        (void)g_echo_rise; /* Retained for debug visibility / compatibility. */
        if (echo_ticks > (uint32_t)(SENSOR_OOR_CM * 116UL)) {
            g_raw_distance[g_active_sensor] = SENSOR_OOR_CM;
        } else {
            g_raw_distance[g_active_sensor] = (uint16_t)(echo_ticks / 116UL);
        }
        g_capture_done = 1;
        /* Clear any stale flag */
        TIFR1 |= (1 << ICF1);
    }
}

/* ========================================================================== */
/*  Public API                                                                */
/* ========================================================================== */

void Sensor_Init(void) {
    /* TRIG and ECHO pins already configured by GPIO_Init().
     * ICP1 interrupt already enabled by Timer1_PWM_ICP_Init().
     * Initialize state machine. */
    s_state = SS_IDLE;
    s_slot_start_ms = 0;
    g_capture_done = 0;
    g_timer1_overflows = 0;
    g_echo_rise_ticks = 0;

    for (uint8_t i = 0; i < 3; i++) {
        g_raw_distance[i] = SENSOR_OOR_CM;
    }
}

void Sensor_ScheduleTick(void) {
    uint32_t now = millis();

    switch (s_state) {
    /* ------------------------------------------------------------ */
    case SS_IDLE:
        /* Start a new measurement cycle */
        s_state = SS_TRIG_LEFT;
        /* Fall through to immediately trigger */
        /* fall through */

    /* ------------------------------------------------------------ */
    case SS_TRIG_LEFT:
        g_active_sensor = SENSOR_LEFT;
        icp_prepare();
        trig_pulse_10us(&TRIG_LEFT_PORT, TRIG_LEFT_PIN);
        s_slot_start_ms = now;
        s_state = SS_WAIT_LEFT;
        break;

    case SS_WAIT_LEFT:
        (void)slot_complete(now, SENSOR_LEFT, SS_TRIG_FRONT);
        break;

    /* ------------------------------------------------------------ */
    case SS_TRIG_FRONT:
        g_active_sensor = SENSOR_FRONT;
        icp_prepare();
        trig_pulse_10us(&TRIG_FRONT_PORT, TRIG_FRONT_PIN);
        s_slot_start_ms = now;
        s_state = SS_WAIT_FRONT;
        break;

    case SS_WAIT_FRONT:
        (void)slot_complete(now, SENSOR_FRONT, SS_TRIG_RIGHT);
        break;

    /* ------------------------------------------------------------ */
    case SS_TRIG_RIGHT:
        g_active_sensor = SENSOR_RIGHT;
        icp_prepare();
        trig_pulse_10us(&TRIG_RIGHT_PORT, TRIG_RIGHT_PIN);
        s_slot_start_ms = now;
        s_state = SS_WAIT_RIGHT;
        break;

    case SS_WAIT_RIGHT:
        (void)slot_complete(now, SENSOR_RIGHT, SS_IDLE);
        break;
    }
}

uint16_t Sensor_GetDistance(SensorID_t id) {
    uint16_t distance;
    uint8_t sreg;

    if (id > SENSOR_RIGHT) return 0;

    sreg = SREG;
    cli();
    distance = g_raw_distance[id];
    SREG = sreg;

    return distance;
}

uint8_t Sensor_IsWall(SensorID_t id) {
    uint16_t d = Sensor_GetDistance(id);
    return (d > 0 && d <= WALL_PRESENT_CM) ? 1 : 0;
}

uint8_t Sensor_IsLost(SensorID_t id) {
    uint16_t d = Sensor_GetDistance(id);
    return (d > WALL_LOST_CM) ? 1 : 0;
}

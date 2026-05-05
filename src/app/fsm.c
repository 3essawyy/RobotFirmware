/*******************************************************************************
 * fsm.c — 8-state navigation finite state machine + PD controller
 *
 * Application Layer | Wall-Following Robot
 *
 * Transition table (18 transitions) as per project specification Section 7.
 * PD controller runs only in STATE_FORWARD.
 ******************************************************************************/
#include <avr/io.h>
#include "fsm.h"
#include "config.h"
#include "hal/motor_hal.h"
#include "hal/sensor_hal.h"
#include "mcal/timer_driver.h"

/* ---- Turn log ---- */
uint8_t g_turn_count = 0;
char    g_turn_seq[MAX_TURNS];

/* ---- FSM state ---- */
static FSM_State_t s_state = STATE_IDLE;
static uint32_t    s_state_entry_ms = 0;       /* Timestamp of last state entry    */
static uint32_t    s_wall_lost_start_ms = 0;   /* When left wall was first lost    */
static uint8_t     s_left_was_present = 1;     /* For wall-lost debounce tracking  */

/* ---- PD controller state ---- */
static float s_prev_error = 0.0f;

/* ---- Helpers ---- */
static inline uint8_t left_wall(uint16_t dl)  { return (dl > 0 && dl <= WALL_PRESENT_CM); }
static inline uint8_t left_lost(uint16_t dl)  { return (dl > WALL_LOST_CM); }
static inline uint8_t front_wall(uint16_t df) { return (df > 0 && df <= FRONT_STOP_CM); }
static inline uint8_t right_wall(uint16_t dr) { return (dr > 0 && dr <= WALL_PRESENT_CM); }
static inline uint8_t right_lost(uint16_t dr) { return (dr > WALL_LOST_CM); }

static inline int16_t clamp_i16(int16_t v, int16_t lo, int16_t hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

/* ---- Button read (active LOW with pull-up) ---- */
static uint8_t button_pressed(void) {
    static uint32_t last_press_ms = 0;
    if (!(BTN_PIN_REG & (1 << BTN_PIN))) {
        uint32_t now = millis();
        if ((now - last_press_ms) >= BTN_DEBOUNCE_MS) {
            last_press_ms = now;
            return 1;
        }
    }
    return 0;
}

/* ---- State entry actions ---- */
static void enter_state(FSM_State_t new_state) {
    s_state = new_state;
    s_state_entry_ms = millis();

    switch (new_state) {
    case STATE_IDLE:
        Motor_Stop();
        break;

    case STATE_FORWARD:
        Motor_Forward();
        s_prev_error = 0.0f;          /* Reset derivative to prevent spike */
        s_left_was_present = 1;
        break;

    case STATE_ALIGN_LEFT:
        Motor_Forward();
        Motor_SetSpeed(ALIGN_SPEED, ALIGN_SPEED);
        break;

    case STATE_TURN_LEFT:
        Motor_TurnLeft();
        Motor_SetSpeed(TURN_SPEED, TURN_SPEED);
        if (g_turn_count < MAX_TURNS) {
            g_turn_seq[g_turn_count] = 'L';
            g_turn_count++;
        }
        break;

    case STATE_TURN_RIGHT:
        Motor_TurnRight();
        Motor_SetSpeed(TURN_SPEED, TURN_SPEED);
        if (g_turn_count < MAX_TURNS) {
            g_turn_seq[g_turn_count] = 'R';
            g_turn_count++;
        }
        break;

    case STATE_POST_TURN:
        Motor_Forward();
        Motor_SetSpeed(SLOW_SPEED, SLOW_SPEED);
        break;

    case STATE_WALL_LOST:
        /* Curve left: left motor slow, right motor at base speed */
        Motor_Forward();
        Motor_SetSpeed(SLOW_SPEED, BASE_SPEED);
        break;

    case STATE_STOP:
        Motor_Stop();
        break;
    }
}

/* ========================================================================== */
/*  PD Controller — runs only in STATE_FORWARD                                */
/* ========================================================================== */
static void pd_control(uint16_t dist_left, uint16_t dist_front) {
    float error = (float)DESIRED_DIST_CM - (float)dist_left;
    float d_error = error - s_prev_error;
    float correction = (KP * error) + (KD * d_error);

    /* Determine effective base speed (with front-wall speed reduction) */
    int16_t effective_base = BASE_SPEED;

    if (dist_front <= FRONT_SLOW_CM && dist_front > FRONT_STOP_CM) {
        float speed_factor = (float)(dist_front - FRONT_STOP_CM)
                           / (float)(FRONT_SLOW_CM - FRONT_STOP_CM);
        effective_base = SLOW_SPEED
                       + (int16_t)(speed_factor * (float)(BASE_SPEED - SLOW_SPEED));
    }

    int16_t left_pwm  = clamp_i16(effective_base + (int16_t)correction,
                                   SLOW_SPEED, 255);
    int16_t right_pwm = clamp_i16(effective_base - (int16_t)correction,
                                   SLOW_SPEED, 255);

    Motor_SetSpeed((uint8_t)left_pwm, (uint8_t)right_pwm);
    s_prev_error = error;
}

/* ========================================================================== */
/*  FSM_Update — main transition logic                                        */
/* ========================================================================== */
void FSM_Init(void) {
    g_turn_count = 0;
    s_prev_error = 0.0f;
    s_left_was_present = 1;
    s_wall_lost_start_ms = 0;
    enter_state(STATE_IDLE);
}

void FSM_Update(uint16_t dist_left, uint16_t dist_front, uint16_t dist_right) {
    uint32_t now = millis();
    uint32_t elapsed = now - s_state_entry_ms;

    /* Pre-compute sensor conditions */
    uint8_t lw = left_wall(dist_left);
    uint8_t ll = left_lost(dist_left);
    uint8_t fw = front_wall(dist_front);
    uint8_t rw = right_wall(dist_right);
    uint8_t rl = right_lost(dist_right);

    switch (s_state) {

    /* ================================================================ */
    case STATE_IDLE:
        /* T1: Button pressed → FORWARD */
        if (button_pressed()) {
            enter_state(STATE_FORWARD);
        }
        break;

    /* ================================================================ */
    case STATE_FORWARD:
        /* Run PD controller for wall-following */
        pd_control(dist_left, dist_front);

        /* Track wall-lost debounce */
        if (lw) {
            s_left_was_present = 1;
            s_wall_lost_start_ms = now;
        } else if (ll && s_left_was_present) {
            s_left_was_present = 0;
            s_wall_lost_start_ms = now;
        }

        /* T2: Both walls absent → STOP (priority 1) */
        if (ll && rl) {
            enter_state(STATE_STOP);
            break;
        }

        /* T3: Left turn available → ALIGN_LEFT (priority 2) */
        if (ll && rw) {
            enter_state(STATE_ALIGN_LEFT);
            break;
        }

        /* T4: Right turn only (front blocked, left present) → TURN_RIGHT (priority 3) */
        if (lw && fw && rl) {
            enter_state(STATE_TURN_RIGHT);
            break;
        }

        /* T5: Left absent > debounce → WALL_LOST (priority 4) */
        if (ll && !s_left_was_present
            && (now - s_wall_lost_start_ms) >= WALL_LOST_DEBOUNCE) {
            enter_state(STATE_WALL_LOST);
            break;
        }

        /* Front blocked but not matching T4 → TURN_RIGHT */
        if (fw) {
            enter_state(STATE_TURN_RIGHT);
            break;
        }
        break;

    /* ================================================================ */
    case STATE_ALIGN_LEFT:
        /* T6: Open space during align → STOP (priority 1) */
        if (rl) {
            enter_state(STATE_STOP);
            break;
        }

        /* T8: Front blocked during align → TURN_LEFT (priority 3) */
        if (fw) {
            enter_state(STATE_TURN_LEFT);
            break;
        }

        /* T7: Align timer elapsed → TURN_LEFT (priority 2) */
        if (elapsed >= ALIGN_FORWARD_MS) {
            enter_state(STATE_TURN_LEFT);
            break;
        }
        break;

    /* ================================================================ */
    case STATE_TURN_LEFT:
        /* T9: Turn timer elapsed → POST_TURN */
        if (elapsed >= TURN_LEFT_MS) {
            enter_state(STATE_POST_TURN);
        }
        break;

    /* ================================================================ */
    case STATE_TURN_RIGHT:
        /* T10: Turn timer elapsed → POST_TURN */
        if (elapsed >= TURN_RIGHT_MS) {
            enter_state(STATE_POST_TURN);
        }
        break;

    /* ================================================================ */
    case STATE_POST_TURN:
        /* T11: Open space → STOP (priority 1) */
        if (ll && rl) {
            enter_state(STATE_STOP);
            break;
        }

        /* T12: Left wall re-acquired → FORWARD (priority 2) */
        if (lw) {
            enter_state(STATE_FORWARD);
            break;
        }

        /* T13: Consecutive left turn (left lost, right present) → ALIGN_LEFT (priority 3) */
        if (ll && rw) {
            enter_state(STATE_ALIGN_LEFT);
            break;
        }

        /* T14: Timeout → WALL_LOST (priority 4) */
        if (elapsed >= POST_TURN_TIMEOUT) {
            enter_state(STATE_WALL_LOST);
            break;
        }
        break;

    /* ================================================================ */
    case STATE_WALL_LOST:
        /* T15: Open space → STOP (priority 1) */
        if (ll && rl) {
            enter_state(STATE_STOP);
            break;
        }

        /* T16: Wall recovered → FORWARD (priority 2) */
        if (lw) {
            enter_state(STATE_FORWARD);
            break;
        }

        /* T17: Hit wall during recovery → TURN_RIGHT (priority 3) */
        if (fw) {
            enter_state(STATE_TURN_RIGHT);
            break;
        }

        /* T18: 3s timeout → STOP (priority 4) */
        if (elapsed >= WALL_LOST_TIMEOUT) {
            enter_state(STATE_STOP);
            break;
        }
        break;

    /* ================================================================ */
    case STATE_STOP:
        /* Terminal state — do nothing */
        break;
    }
}

uint8_t FSM_IsComplete(void) {
    return (s_state == STATE_STOP) ? 1 : 0;
}

FSM_State_t FSM_GetState(void) {
    return s_state;
}

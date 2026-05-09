/*******************************************************************************
 * fsm.h — 8-state navigation finite state machine
 *
 * Application Layer | Wall-Following Robot
 *
 * States: IDLE → FORWARD → ALIGN_LEFT → TURN_LEFT → TURN_RIGHT →
 *         POST_TURN → WALL_LOST → STOP
 * 18 transitions as per project specification.
 * Includes PD controller for wall-following in STATE_FORWARD.
 ******************************************************************************/
#ifndef FSM_H_
#define FSM_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** FSM states */
typedef enum {
    STATE_IDLE = 0,
    STATE_FORWARD,
    STATE_ALIGN_LEFT,
    STATE_TURN_LEFT,
    STATE_TURN_RIGHT,
    STATE_POST_TURN,
    STATE_WALL_LOST,
    STATE_STOP
} FSM_State_t;

/**
 * @brief Initialize FSM to IDLE state. Resets turn log and PD state.
 */
void FSM_Init(void);

/**
 * @brief Run one FSM update cycle with current sensor readings.
 *        Evaluates transitions and executes motor actions.
 * @param dist_left   Left sensor distance in cm.
 * @param dist_front  Front sensor distance in cm.
 * @param dist_right  Right sensor distance in cm.
 */
void FSM_Update(uint16_t dist_left, uint16_t dist_front, uint16_t dist_right);

/**
 * @brief Check if the FSM has reached the terminal STOP state.
 * @return 1 if in STATE_STOP, 0 otherwise.
 */
uint8_t FSM_IsComplete(void);

/**
 * @brief Get current FSM state.
 * @return Current FSM_State_t value.
 */
FSM_State_t FSM_GetState(void);

/* ---- Turn log (accessible by comms_app for reporting) ---- */
extern uint8_t g_turn_count;
extern char    g_turn_seq[32];

#ifdef __cplusplus
}
#endif

#endif /* FSM_H_ */

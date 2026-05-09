/*******************************************************************************
 * comms_app.h — Bluetooth turn report communication
 *
 * Application Layer | Wall-Following Robot
 *
 * Formats and transmits the turn log via UART (HC-05 Bluetooth).
 * Called once when the FSM enters STATE_STOP.
 ******************************************************************************/
#ifndef COMMS_APP_H_
#define COMMS_APP_H_

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Transmit the turn report over UART.
 *        Format:
 *          Turns: N
 *          Sequence: L, R, R, L, L
 */
void Comms_SendTurnReport(void);

#ifdef __cplusplus
}
#endif

#endif /* COMMS_APP_H_ */

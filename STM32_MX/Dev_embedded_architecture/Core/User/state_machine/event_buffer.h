/**
 * @file event_buffer.h
 * @author embeddat.dev@gmail.com
 * @brief State machine for Drone (Quadcopter Flight Controller)
 * @version 0.1
 * @date 2026-10-08
 *
 * @copyright Copyright (c) 2026
 * @note Step 1. Event: Struct event_t (Signal + payload)
 *       Step 2. Event_buffer: Struct event_queue_t (Circular buffer)
 *       Step 3. Event_buffer_push: Push event into event buffer
 *       Step 4. Event_buffer_pop: Pop event from event buffer
 *       Step 5. State_machine: Struct drone_fsm_t (State machine)
 *       Step 6. State_machine_process: Process event
 *       Step 7. State_machine_transition: Transition state
 *       Step 8. State_machine_dispatch: Dispatch event
 */
#ifndef EVENT_BUFFER_H
#define EVENT_BUFFER_H

#include "stdbool.h"
#include "stddef.h"
#include "stdint.h"

#ifdef __cplusplus
extern "C" {
#endif

// =======================================================================
//                            EVENT QUEUE BUFFER
// =======================================================================

#define SM_QUEUE_SIZE 16U
#define SM_QUEUE_MASK (SM_QUEUE_SIZE - 1)

typedef enum {
  EV_FAIL = 0,
  EV_SUCCESS = 1,
  EV_QUEUE_FULL,
  EV_QUEUE_EMPTY,
} EV_status_t;

typedef enum {
  /* Reserved System Signals */
  // SIG_ENTRY = 0,
  // SIG_EXIT,
  /* */
  SIG_NONE = 0,
  SIG_INIT_DONE,
  SIG_ARM_CMD,
  SIG_DISARM_CMD,
  SIG_TAKEOFF_CMD,
  SIG_RC_LOST,
  SIG_LAND_CMD,
  SIG_LOW_BATTERY,
  SIG_EMERGENCY_KILL,
  SIG_TOUCHDOWN,
  SIG_MAX,
} EventSignal_t;

/**
 * @brief Event structure
 * @note Signal : Event signal
 *       Payload : Event payload
 */
typedef struct {
  EventSignal_t signal;
  uint32_t payload;
} Event_t;

/**
 * @brief Event queue structure
 * @note Head: Next position to push
 *       Tail: Next position to pop
 *       queue[SM_QUEUE_SIZE]: Array of events
 * @note Using circular buffer
 */
typedef struct {
  Event_t queue[SM_QUEUE_SIZE];
  volatile uint8_t head;
  volatile uint8_t tail;
} EventQueue_t;

/**
 * @brief Push event into event queue
 * @param eq : Event Queue
 * @param event : Event to push
 * @return SM_status_t : Status of the operation
 */
EV_status_t event_buffer_push(EventQueue_t *eq, Event_t *event);
EV_status_t event_buffer_pop(EventQueue_t *eq, Event_t *event);


// =======================================================================
//                            State Machine
// =======================================================================
typedef enum {
  STATE_BOOT = 0,
  STATE_DISARMED,
  STATE_FAILSAFE,
  STATE_LANDING,
  STATE_ARMED,
  STATE_FLYING,
  STATE_MAX,
} StateHandler_t;

typedef struct DroneFsm {
  StateHandler_t state;

  /* Extended State Variables */
  uint16_t battery_mv;         /* e.g., 11400 mV*/
  int16_t altitude_cm;         /* Current altitude in cm */
  bool sensors_calibrated;     /* IMU status */
  uint32_t last_rc_package_ms; /* Watchdog timestamp */
} DroneFsm_t;

typedef uint32_t (*guard_t)(DroneFsm_t *fsm, Event_t *event);
typedef uint32_t (*state_action_t)(DroneFsm_t *fsm, Event_t *event, const void *event_name);

typedef struct {
	StateHandler_t current_state;
	EventSignal_t event_sig;
	guard_t guard_func;
	state_action_t state_action;
	StateHandler_t next_state;
}Transition_t;

void state_machine_process(void);

#ifdef __cplusplus
}
#endif

#endif /* EVENT_BUFFER_H */
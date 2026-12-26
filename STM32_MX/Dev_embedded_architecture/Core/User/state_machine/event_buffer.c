#include "event_buffer.h"
#include "stm32f4xx.h"

static EventQueue_t g_event_queue = {.head = 0, .tail = 0};

static DroneFsm_t g_drone_fsm = {
    .state = STATE_BOOT,
    .battery_mv = 0,
    .altitude_cm = 0,
    .sensors_calibrated = false,
    .last_rc_package_ms = 0,
};

EV_status_t event_buffer_push(EventQueue_t *eq, Event_t *event) {
  __disable_irq();
  uint8_t next_head = (eq->head + 1) & SM_QUEUE_MASK;
  if (next_head == eq->tail) {
    return EV_QUEUE_FULL;
  }
  eq->queue[eq->head] = *event;
  eq->head = next_head;
  __enable_irq();
  return EV_SUCCESS;
}

EV_status_t event_buffer_pop(EventQueue_t *eq, Event_t *event) {
  if (eq->tail == eq->head) {
    return EV_QUEUE_EMPTY;
  }
  *event = eq->queue[eq->tail];
  eq->tail = (eq->tail + 1) & SM_QUEUE_MASK;
  return EV_SUCCESS;
}

/* =======================================================================
 *                    GUARD & ACTION FORWARD DECLARATIONS
 * ======================================================================= */

#define SM_ACTION(name)                                                        \
  static uint32_t name(DroneFsm_t *fsm, Event_t *event, const void *event_name)

/* Guard forward declarations */
static uint32_t guard_sensors_ok(DroneFsm_t *fsm, Event_t *event);
static uint32_t guard_battery_ok(DroneFsm_t *fsm, Event_t *event);
static uint32_t guard_is_critical_batt(DroneFsm_t *fsm, Event_t *event);

/* Action forward declarations */
SM_ACTION(action_beep_buzzer);
SM_ACTION(action_spool_up_motors);
SM_ACTION(action_log_error);
SM_ACTION(action_initiate_autoland);
SM_ACTION(action_trigger_rth);
SM_ACTION(action_trigger_failsafe);
SM_ACTION(action_kill_motors);
SM_ACTION(action_stop_motors);

/* =======================================================================
 *                          STATE TRANSITION TABLE
 * ======================================================================= */
/*
  (Current State, Event Signal, Guard Function, Action Function, Next State)

  Guard Function: Return 1 if transition is allowed, 0 otherwise
  Action Function: Return 0 if transition is successful, -1 otherwise
*/

#define SM_EVENT_TABLE_ENTRY                                                   \
  SM_EVENT_TABLE_ROW(STATE_DISARMED, SIG_ARM_CMD, guard_sensors_ok,            \
                     action_beep_buzzer, STATE_ARMED)                          \
  SM_EVENT_TABLE_ROW(STATE_ARMED, SIG_DISARM_CMD, NULL, NULL, STATE_DISARMED)  \
  SM_EVENT_TABLE_ROW(STATE_ARMED, SIG_TAKEOFF_CMD, guard_battery_ok,           \
                     action_spool_up_motors, STATE_FLYING)                     \
  SM_EVENT_TABLE_ROW(STATE_ARMED, SIG_RC_LOST, NULL, action_log_error,         \
                     STATE_DISARMED)                                           \
  SM_EVENT_TABLE_ROW(STATE_FLYING, SIG_LAND_CMD, NULL,                         \
                     action_initiate_autoland, STATE_LANDING)                  \
  SM_EVENT_TABLE_ROW(STATE_FLYING, SIG_LOW_BATTERY, guard_is_critical_batt,    \
                     action_trigger_rth, STATE_LANDING)                        \
  SM_EVENT_TABLE_ROW(STATE_FLYING, SIG_RC_LOST, NULL, action_trigger_failsafe, \
                     STATE_FAILSAFE)                                           \
  SM_EVENT_TABLE_ROW(STATE_FLYING, SIG_EMERGENCY_KILL, NULL,                   \
                     action_kill_motors, STATE_DISARMED)                       \
  SM_EVENT_TABLE_ROW(STATE_LANDING, SIG_TOUCHDOWN, NULL, action_stop_motors,   \
                     STATE_DISARMED)                                           \
  SM_EVENT_TABLE_ROW(STATE_FAILSAFE, SIG_TOUCHDOWN, NULL, action_stop_motors,  \
                     STATE_DISARMED)                                           \
  SM_EVENT_TABLE_ROW(STATE_FAILSAFE, SIG_EMERGENCY_KILL, NULL,                 \
                     action_kill_motors, STATE_DISARMED)

static const Transition_t g_transitions[] = {
#define SM_EVENT_TABLE_ROW(current_state, event, guard, action, next_state)    \
  {(current_state), (event), (guard), (action), (next_state)},
    SM_EVENT_TABLE_ENTRY
#undef SM_EVENT_TABLE_ROW
};

#define TRANSITION_COUNT (sizeof(g_transitions) / sizeof(g_transitions[0]))

/* =======================================================================
 *                           GUARD IMPLEMENTATIONS
 * ======================================================================= */

static uint32_t guard_sensors_ok(DroneFsm_t *fsm, Event_t *event) {
  (void)fsm;
  (void)event;
  return 1U;
}

static uint32_t guard_battery_ok(DroneFsm_t *fsm, Event_t *event) {
  (void)fsm;
  (void)event;
  return 1U;
}

static uint32_t guard_is_critical_batt(DroneFsm_t *fsm, Event_t *event) {
  (void)fsm;
  (void)event;
  return 1U;
}

/* =======================================================================
 *                           ACTION IMPLEMENTATIONS
 * ======================================================================= */

SM_ACTION(action_beep_buzzer) {
  (void)fsm;
  (void)event;
  (void)event_name;
  return 0U;
}

SM_ACTION(action_spool_up_motors) {
  (void)fsm;
  (void)event;
  (void)event_name;
  return 0U;
}

SM_ACTION(action_log_error) {
  (void)fsm;
  (void)event;
  (void)event_name;
  return 0U;
}

SM_ACTION(action_initiate_autoland) {
  (void)fsm;
  (void)event;
  (void)event_name;
  return 0U;
}

SM_ACTION(action_trigger_rth) {
  (void)fsm;
  (void)event;
  (void)event_name;
  return 0U;
}

SM_ACTION(action_trigger_failsafe) {
  (void)fsm;
  (void)event;
  (void)event_name;
  return 0U;
}

SM_ACTION(action_kill_motors) {
  (void)fsm;
  (void)event;
  (void)event_name;
  return 0U;
}

SM_ACTION(action_stop_motors) {
  (void)fsm;
  (void)event;
  (void)event_name;
  return 0U;
}

/* =======================================================================
 *                           STATE MACHINE ENGINE
 * ======================================================================= */
static void state_machine_Dispatch(Event_t *event) {
  for (size_t i = 0; i < TRANSITION_COUNT; ++i) {
    if (g_transitions[i].current_state == g_drone_fsm.state &&
        g_transitions[i].event_sig == event->signal) {
      if (g_transitions[i].guard_func == NULL ||
          g_transitions[i].guard_func(&g_drone_fsm, event)) {
        if (g_transitions[i].state_action != NULL) {
          g_transitions[i].state_action(&g_drone_fsm, event, NULL);
        }
        g_drone_fsm.state = g_transitions[i].next_state;
        break;
      }
    }
  }
}

void state_machine_process(void) {
  Event_t event;
  while (event_buffer_pop(&g_event_queue, &event) == EV_SUCCESS) {
    state_machine_Dispatch(&event);
  }
  // Wait for interrupt to occur, reducing power consumption and CPU load.
  __WFI();
}

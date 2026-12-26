# Post-Mortem & Bug Analysis: FSM Event Table Macro Expansion

## 1. Problem Matrix (Symptoms ⟷ Root Causes ⟷ Systemic Links)

| Compiler Error / Diagnostic                                         | Culprit Mechanism                  | Connected Architectural Conflict                                                                                                                                 |
| :------------------------------------------------------------------ | :--------------------------------- | :--------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `pasting "..." and "(" does not give a valid preprocessing token` | `##` token-pasting on `NULL`   | In`<stddef.h>`, `NULL` expands to `((void *)0)`. Pasting `_event_` with `(` is illegal in C preprocessor.                                              |
| `expected declaration specifiers or '...' before '(' token`       | Preprocessor fallback syntax error | Expanding`SM_HANDLER(..., NULL)` generates `static uint32_t STATE_event_((void *)0)(...)`.                                                                   |
| `'guard_battery_ok' undeclared here`                              | Symbol resolution order in C       | `g_transitions[]` initializes function pointers (`guard_t`), but guards were neither forward-declared nor defined before the table.                          |
| `[-Wincompatible-pointer-types]`                                  | Function signature drift           | `state_action_t` in `event_buffer.h` requires `(DroneFsm_t *, Event_t *, const void *)`, while `SM_HANDLER` only supplied `(Event_t *, const void *)`. |

---

## 2. Connected Root Cause Graph

```mermaid
graph TD
    subgraph Macro_Coupling["Macro Token-Pasting Coupling"]
        A["Table Entry: action = NULL"] -->|current_state##_event_##action| B["Token Paste: ...##((void *)0)"]
        B --> C["Preprocessor Syntax Break: invalid token '('"]
        D["Shared Actions across States<br>(e.g., action_kill_motors)"] -->|Token Paste| E["Duplicate Symbols per State<br>(STATE_FLYING_..., STATE_FAILSAFE_...)"]
    end

    subgraph Header_Type_Mismatch["Interface vs Implementation Drift"]
        F["event_buffer.h:<br>state_action_t expects 3 args (fsm, event, name)"] -->|Mismatch| G["SM_HANDLER macro:<br>Only declared 2 args (event, name)"]
        G --> H["Wincompatible-pointer-types at transition init"]
    end

    subgraph Symbol_Visibility["C Compilation Unit Order"]
        I["g_transitions[] array init"] -->|Requires function addresses| K["guard_t / state_action_t pointers"]
        K -.->|Undeclared at point of use| L["Undeclared identifier errors<br>(guard_battery_ok, etc.)"]
    end
```

---

## 3. Structural Fix (Before vs After)

### Core Failure: Token Pasting (`##`) vs Direct Function Pointers

* **Flawed Model (Tight Coupling via `##`)**:
  Attempted to auto-generate function names via token concatenation:

  ```c
  // BROKEN: Cannot handle NULL, duplicates shared actions, breaks on ((void*)0)
  #define SM_EVENT_TABLE_ROW(state, ev, guard, act, next) \
      { state, ev, guard, state##_event_##act, next }
  ```
* **Correct Model (Direct Function Pointers & Decoupled Declarations)**:
  Use identifiers directly; `NULL` naturally evaluates to a null pointer:

  ```c
  // FIXED: Clean function pointer assignment; NULL is valid
  static const Transition_t g_transitions[] = {
  #define SM_EVENT_TABLE_ROW(state, ev, guard, act, next) \
      { (state), (ev), (guard), (act), (next) },
      SM_EVENT_TABLE_ENTRY
  #undef SM_EVENT_TABLE_ROW
  };
  ```

### Signature & Symbol Alignment:

1. **Match Public Typedef**: Define action macro with complete parameters:
   ```c
   #define SM_ACTION(name) \
       static uint32_t name(DroneFsm_t *fsm, Event_t *event, const void *event_name)
   ```
2. **Forward Declare Before Use**: Explicitly declare all guards (`guard_sensors_ok`, `guard_battery_ok`, etc.) and actions (`action_beep_buzzer`, etc.) prior to `g_transitions[]`.
3. **Reusability**: Shared handlers (`action_kill_motors`, `action_stop_motors`) are declared and implemented once across multiple transition states.

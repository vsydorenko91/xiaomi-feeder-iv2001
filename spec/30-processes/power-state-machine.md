# Power state machine

serves:
  - ../20-stories/controls.md
  - ../20-stories/monitoring.md

## States

| State | Entry condition | Behavior |
|-------|-----------------|----------|
| **Normal** | Mains present (P1.1 = low) | Full operation, Wi-Fi on, display on, all subsystems active |
| **Battery** | Mains lost (P1.1 = high) | Reduced operation, Wi-Fi configurable, schedules continue |
| **Sleep** | User long-press P0.3 (~3 s) | Minimal draw, motor off, display off, Wi-Fi off |

## State transitions

```
          mains present (P1.1 low)
    ┌─────────────────────────────────┐
    │                                 │
    ▼                                 │
 ┌────────┐   mains lost (P1.1 IRQ)  │   ┌─────────┐
 │ Normal │ ────────────────────────► │   │  Sleep   │
 └────────┘                           │   └─────────┘
    │  ▲                              │      ▲  │
    │  │ mains present                │      │  │ button IRQ
    │  │                         ┌────────┐  │  │ (P0.3)
    │  └──────────────────────── │Battery │──┘  │
    │     long-press P0.3        └────────┘     │
    └───────────────────────────────────────────┘
```

### Mains detection

- P1.1 (AW9523B input + IRQ): low = mains present, high = battery. `[probe]`
- Debounced level and transitions: [§ Mains sense input](#mains-sense-input).
  Wi-Fi policy and MQTT `source` on transition are not yet implemented.
- On mains loss (confirmed): publish `power_source: battery` via MQTT (if connected).

## Mains sense input

`power_source_input` owns debounced P1.1 level. Uses `power_source_port` (not
`button_port`). Shares the existing AW9523B GPIO4 IRQ coalescing path
(`EVT_BUTTON_IRQ`); no new EINT.

| Parameter | Value | Tag |
|-----------|-------|-----|
| IRQ debounce gate | `[tune]` 50 ms after IRQ before sampling | same starting value as button debounce |
| Stable samples | Two consecutive identical port reads | — |
| Polarity | Low = mains present | `[probe]` |

**Boot:** `power_source_input_init` performs one immediate port read (no IRQ
gate). Seeds internal `last` and `confirmed` state; emits no transition.

**Runtime:** On `EVT_BUTTON_IRQ`, arm the 50 ms gate and poll. Also poll on
`EVT_DISPLAY_TICK` as backup when IRQ events coalesce.

**Confirmed transition → UART log** (tag `power`, see [app-logging.md](app-logging.md)):

| Event | Message body |
|-------|--------------|
| Mains connected | `mains connected` |
| Mains lost | `mains lost` |

Transitions are also available via `power_source_input_pop_transition` for the
power FSM and MQTT `source` field. Confirmed state and UART log always update on
a debounced transition; `pop_transition` may drop events when the transition
queue is full.

### Normal → Battery

1. P1.1 IRQ fires (mains removed).
2. Optionally disable Wi-Fi per `power/battery_wifi` setting:
   - `on`: keep Wi-Fi connected. `[design]`
   - `off`: disconnect Wi-Fi immediately.
   - `scheduled_only`: connect Wi-Fi only around scheduled dispense times.
3. Continue executing schedules from battery power.

### Battery → Normal

1. P1.1 IRQ fires (mains restored).
2. Re-enable Wi-Fi if it was disabled.
3. Resume full operation.

### Any → Sleep

1. User long-presses rear power button (P0.3) for `[tune]` 3 s.
2. Abort any in-progress dispense gracefully (motor off, P0.1 low).
3. Power off display (P0.5 low).
4. Disconnect Wi-Fi.
5. Power off CS1270 (P0.2 low).
6. Disable motor-index IR LED (P0.6 low).
7. Enter minimal-draw state; only P0.3 IRQ and watchdog remain active.

### Sleep → Normal / Battery

1. Button IRQ on P0.3 (short press = wake).
2. Run boot sequence (see below).
3. Check P1.1 to determine whether Normal or Battery state.

## Boot sequence (power-on / reset / wake)

| Step | Layer | Action |
|------|-------|--------|
| 1 | — | Bootloader runs |
| 2 | — | Application init: HAL, clock tree, EPT GPIO |
| 3 | Presentation + display stack | Boot self-test (`display_boot_run`) **before** `connsys_init()` — AW9523B on I2C1 and WFCI SPI share GPIO12–16 `[probe]` |
| 4 | — | Wi-Fi firmware download (`connsys_init`) |
| 5 | — | Load config from NVDM |
| 6 | — | Attempt Wi-Fi connection (non-blocking) |
| 7 | `app` | Start scheduler; `app` task owns idle weight sampling and weight-mode display refresh at `[tune]` 500 ms (2 Hz) — see [app-event-loop.md](app-event-loop.md) |
| 8 | — | Ready state |

Boot self-test steps 3 mechanics: [display-driver.md](display-driver.md) § Boot self-test.
UART2 (CS1270) and ADC init stay deferred to later features.

## Watchdog

- Hardware watchdog (`hal_wdt`, reset mode) with a `[tune]` 30 s timeout,
  the HAL maximum. Armed as the first statement of `main()`, before
  `system_init()`, so an image that faults or hangs during bring-up still
  resets; the reset reason is read before arming and logged once logging is
  up. The bootloader (`bl_hardware_init`) arms the same 30 s watchdog before
  jumping, so the window between the jump and `main()` is covered as well —
  once that bootloader build is flashed; the bootloader is not
  OTA-updatable. `[design]`
- The `app` task feeds it once per event-loop iteration; the idle heartbeat
  is `[tune]` 50 ms, so a healthy loop feeds it hundreds of times per period.
  Blocking bus loans (≤ 5 s) and the OTA window (the `app` task keeps
  ticking) stay far inside the budget.
- A hung loop, a hard fault (the SDK exception handler dumps and spins on
  MT7682), or any image that never reaches the event loop resets the device
  within 30 s. While an OTA slot is unverified, each such reset is a boot
  attempt; the bootloader toggles banks after three
  ([ota-flow.md](ota-flow.md) § Slot health).
- At boot the reset reason is logged: `reset reason: watchdog`,
  `reset reason: software`, or `reset reason: power` (tag `app`,
  [app-logging.md](app-logging.md)). No MQTT event is published for it.
- Bench hook: UART / telnet `sys hang` disables interrupts and spins so the
  reset path can be observed ([uart-console.md](uart-console.md) § `sys`
  commands).

## Battery policy

`power_policy` (pure) + `app_power` (glue, 1 s housekeeping tick).
Scheduled and manual dispensing are never gated by the policy.

| Item | Mains | Battery |
|------|-------|---------|
| Display | always lit | lit for 30 s after activity (10 s when critical); lit while dispensing / OTA. Segments off via TM1637 (rail stays on — front-panel buttons share it). First button press after blanking only wakes the display. |
| Wi-Fi `scheduled` (default) | on | up 2 min before a slot, during dispense, 3 min after activity, and a 3 min check-in every hour |
| Wi-Fi `on` | on | on |
| Wi-Fi `off` | on | only 3 min after a button press |
| Level `low` (≤ 10 %) | — | reported; behaviour as above |
| Level `critical` (≤ 5 %) | — | Wi-Fi only 1 min after a button press, regardless of mode |

Settings persist in config group `power`: `batt_chemistry`
(`alkaline` / `nimh` / `lithium` percentage curves) and `battery_wifi`.

### Wi-Fi supervisor

Whenever Wi-Fi is wanted but not linked and the STA worker is idle, reconnect
with backoff 30 s → 300 s (doubling, reset on success). Covers routers that
boot slower than the feeder after an outage, and link loss.

### MQTT

| Topic | Retained | Payload |
|-------|----------|---------|
| `.../power` | yes | `{"level":"normal","battery_type":"alkaline","battery_wifi":"scheduled","display":true}` |
| `.../cmd/power` | — | `{"battery_type":"nimh"}` and/or `{"battery_wifi":"on"}` |

HA discovery: `binary_sensor` battery low (`level != normal`), `select`
battery type, `select` Wi-Fi on battery.

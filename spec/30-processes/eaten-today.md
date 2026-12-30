# Eaten-today tracking

serves:
  - ../20-stories/monitoring.md
  - ../20-stories/display.md

Cumulative grams the pet ate since local midnight. Derived in the monitoring
layer from **settled presented bowl mass** ([auto-tare.md](auto-tare.md)); the
weigh driver stays stateless ([weighing.md](weighing.md)).

## Model

| Variable | Scope | Role |
|----------|-------|------|
| `total_dg` | RAM + NVDM | Cumulative eaten mass today, tenth-grams |
| `day_key` | RAM + NVDM | Local date `YYYYMMDD` the total belongs to (0 = clock unknown) |
| `ref_dg` | RAM | Last settled presented mass (the bowl level the pet is eating down from) |
| `ref_valid` | RAM | False until a first usable settled sample |

## Idle sample rule

Called on every idle weight sample (500 ms, no dispense/OTA active) with the
presented mass and a `usable` flag. `usable` is true only when the scale is
calibrated, a sample is valid, `bowl_error` is clear, and auto-tare is anchored
(`stable_valid`, not `pending_calibration`).

1. **Midnight rollover:** with a known `day_key` different from the stored one,
   `total_dg = 0` and the new key is stored. With the clock unknown (0) the
   total keeps accumulating; the stored key is adopted once the clock is known
   if it was 0, otherwise a mismatch resets.
2. Not `usable` → `ref_valid = false`; nothing counted.
3. **Settle:** keep the last `[tune]` 6 presented samples (3 s). The level is
   settled when `max − min ≤ [tune]` 10 dg (the CS1270 reads whole grams and
   flickers by one count); the settled **level** is the window mean.
4. First settled level after a rebase → `ref_dg = level`, `ref_valid = true`
   (a bouncing bowl never becomes the reference).
5. Settled and `level > ref_dg + 10 dg` → `ref_dg = level` (food added or
   drift up; never counted).
6. Settled and `ref_dg − level ≥ [tune]` 30 dg (3 g) → `total_dg +=
   ref_dg − level`, `ref_dg = level`, persist.
7. Smaller drops are not counted until they accumulate past 3 g against
   `ref_dg`; one-count flicker alone never counts.

Dispense completion and bowl removal call `eaten_today_invalidate()` so the
next usable settled sample becomes the new `ref_dg` (food added by the feeder
and bowl removal are never counted as eaten).

## Persistence

NVDM `eaten/ver` stores the format version (`EATEN_TODAY_SCHEMA_VERSION`). A
missing or different version zeroes the stored total once at boot, so a firmware
that changes the accounting does not inherit old totals. `cmd/eaten_reset`
(HA button, web *Reset*) zeroes the total on demand.



NVDM group `eaten`: `day` (uint32 `YYYYMMDD`), `dg` (uint32). Written only when
the total changes or rolls over. On boot the stored total is restored when its
day equals the current local day or the clock is not yet known; otherwise it
starts at 0. Factory reset erases the group.

## MQTT / display

Retained `.../eaten_today` — see [mqtt-protocol.md](mqtt-protocol.md) §
Eaten today. Display mode `eaten_today` shows the rounded whole grams
([display-presentation.md](display-presentation.md)).

## Meal sessions

A settled decrease accepted by eaten-today starts a meal. Further drops
within 120 seconds of the previous drop belong to the same meal. Persist
the count at the start. Reset it on local day change and manual reset.
The active session is volatile. Duration measures the interval between
the first and last detected drops, excluding the closing timeout.
Publish the count on retained meals_today and the closing event on
non-retained meal (event_type meal, grams, duration_s). A reboot restores
the count without replaying an event.


## Pressing on the bowl and the availability cap (4.0-rc6/rc7)

- A settled rise without a dispense becomes the new reference only after it
  holds `[tune]` 120 settled samples (60 s). A paw or head resting on the bowl
  lifts the reading briefly; the drop back is not counted as eaten.
- Today's total can not exceed the food available: the bowl level when tracking
  started (or at midnight), plus grams dispensed today (feed history), plus
  confirmed hand top-ups, plus `[tune]` 3 g slack.
- **Tilt/lift undo (4.0-rc8).** A counted drop is taken back when the reading
  settles back to the level before it within `[tune]` 180 settled samples
  (90 s): the feeder or bowl was tilted or lifted. Eating never brings the
  weight back.

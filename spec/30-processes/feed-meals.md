# Meal detection

serves:
  - ../20-stories/monitoring.md

`feed_meals` turns ~1 Hz bowl samples (`feed_daily_tick`) into meal events.
Samples taken while a dispense runs, or while the bowl is missing / unknown,
abort any session and force the baseline to be re-learned.

| Parameter | Value | Meaning |
|-----------|-------|---------|
| Stable | 3 samples within ±2 g | baseline learning / meal end |
| Start | weight ≤ baseline − 3 g | meal session starts |
| End | stable and no >1 g change for 60 s | meal session ends |
| Minimum | 2 g | smaller drops are discarded |
| Top-up | stable ≥ 10 samples and > baseline + 2 g | baseline raised (manual refill) |
| Refill mid-session | > start + 8 g | session aborted |

Per-day totals (`meals`, `meals_g`) reset when the local day key changes and
are reported inside `.../feed/daily`.

## MQTT

| Topic | Retained | Payload |
|-------|----------|---------|
| `.../meal` | no | `{"event_type":"meal","grams":6,"duration_s":95}` |

HA discovery: `event.<...>_meal` (event type `meal`) and `sensor.<...>_meals_today`.

# Daily norm (leftover-aware schedule)

## Goal

Keep the cat's daily intake close to the schedule's total without food piling
up in the bowl over days. Food left over from yesterday counts towards today's
norm, so scheduled feeds are trimmed or skipped until the bowl actually needs
food.

## Definitions

| Term | Meaning |
|------|---------|
| **Norm** | Sum of grams of today's enabled schedule slots |
| **Leftover** | Bowl weight at the first stable reading of the local day, minus anything dispensed before that reading |
| **Dispensed today** | Measured grams of finished dispense jobs (any source, `success` or `underfill`) |
| **Eaten today** | `max(eaten, leftover + dispensed − bowl)` over stable readings — monotonic, so a cat pressing on the bowl never lowers it |

A reading is **stable** after `FEED_DAILY_STABLE_SAMPLES` (3) consecutive
known samples within ±`FEED_DAILY_STABLE_BAND_G` (2 g). Samples taken while a
dispense job is active are ignored.

## Scheduled slot amount

When the **Daily norm** switch is on, a scheduled slot dispenses

```
need = cum_planned_through_slot − (leftover + dispensed_today)
grams = clamp(need, 0, slot_g)
```

and is skipped (`skipped_full`) when `grams < FEED_DAILY_MIN_DISPENSE_G` (5 g).
Manual feeds are never trimmed, but count as dispensed.

Example: six 8 g slots (48 g norm), 15 g left from yesterday → 05:30 and 09:00
are skipped, the rest dispense normally; the day ends near 48 g offered.

Counters live in RAM and roll over at local midnight; after a reboot the
current bowl weight becomes the leftover.

## MQTT

| Topic | Payload |
|-------|---------|
| `.../feed/daily` (retained) | `{"enabled":true,"norm_g":48,"leftover_g":15,"dispensed_g":16,"eaten_g":20,"remaining_g":17}` |
| `.../cmd/feed/daily` | `{"enabled":true}` |

Home Assistant discovery: switch **Daily norm**; sensors **Eaten today**,
**Dispensed today**, **Leftover from yesterday**, **Daily norm planned**,
**Remaining today**.

## Calibration over MQTT

`.../cmd/calibrate` `{"action":"zero"}` (scale empty, bowl removed) then
`{"action":"span"}` (empty provided bowl installed). Exposed as two Home
Assistant config buttons. Rejected while a dispense job is active.

## OTA confirm requires MQTT

A freshly swapped, provisioned image is confirmed only after 60 s uptime **and**
a successful MQTT connect. If it does not reach the broker within 5 minutes it
reboots (strike); after 3 strikes the bootloader rolls back. The rolled-back
image confirms on uptime alone, so a dead broker cannot cause a reboot loop.

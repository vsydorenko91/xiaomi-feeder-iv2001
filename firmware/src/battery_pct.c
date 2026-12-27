/*
 * Battery percentage from pack voltage — spec/30-processes/battery-monitoring.md
 */

#include "battery_pct.h"

#include <stddef.h>
#include <string.h>

typedef struct {
    uint16_t mv;
    uint8_t pct;
} battery_pct_knot_t;

static const battery_pct_knot_t s_aa_alk_4s_knots[] = {
    { 6000u, 100u },
    { 5600u,  75u },
    { 5200u,  50u },
    { 4800u,  25u },
    { 4400u,  10u },
    { 4000u,   0u },
};

/* NiMH: flat plateau ~1.2 V/cell, steep knee below 1.1 V/cell. */
static const battery_pct_knot_t s_aa_nimh_4s_knots[] = {
    { 5600u, 100u },
    { 5240u,  80u },
    { 5000u,  50u },
    { 4840u,  25u },
    { 4680u,  10u },
    { 4400u,   0u },
};

/* Lithium-FeS2 (Energizer L91): ~1.8 V fresh, long ~1.5 V plateau. */
static const battery_pct_knot_t s_aa_li_4s_knots[] = {
    { 7000u, 100u },
    { 6400u,  70u },
    { 6000u,  35u },
    { 5600u,  12u },
    { 5200u,   4u },
    { 4400u,   0u },
};

#define KNOTS(a) (uint8_t)(sizeof(a) / sizeof((a)[0]))

#define AA_ALK_4S_KNOT_COUNT  (uint8_t)(sizeof(s_aa_alk_4s_knots) / sizeof(s_aa_alk_4s_knots[0]))

static battery_chemistry_t battery_pct_normalize_chemistry(battery_chemistry_t chem)
{
    if (chem >= BATTERY_CHEM_COUNT) {
        return BATTERY_CHEM_AA_ALK_4S;
    }

    return chem;
}

static uint8_t battery_pct_interpolate(const battery_pct_knot_t *knots,
                                       uint8_t knot_count,
                                       uint16_t pack_mv)
{
    uint8_t i;

    if (knot_count == 0u) {
        return 0u;
    }

    if (pack_mv >= knots[0].mv) {
        return knots[0].pct;
    }

    if (pack_mv <= knots[knot_count - 1u].mv) {
        return knots[knot_count - 1u].pct;
    }

    for (i = 0u; i < (knot_count - 1u); i++) {
        uint16_t mv_hi = knots[i].mv;
        uint16_t mv_lo = knots[i + 1u].mv;
        uint8_t pct_hi = knots[i].pct;
        uint8_t pct_lo = knots[i + 1u].pct;
        uint32_t span_mv;
        uint32_t offset_mv;
        uint32_t delta_pct;

        if (pack_mv > mv_hi || pack_mv < mv_lo) {
            continue;
        }

        span_mv = (uint32_t)mv_hi - (uint32_t)mv_lo;
        offset_mv = (uint32_t)pack_mv - (uint32_t)mv_lo;
        delta_pct = (uint32_t)pct_hi - (uint32_t)pct_lo;

        return (uint8_t)(pct_lo + (offset_mv * delta_pct + span_mv / 2u) / span_mv);
    }

    return 0u;
}

battery_chemistry_t battery_pct_default_chemistry(void)
{
    return BATTERY_CHEM_AA_ALK_4S;
}

uint8_t battery_pct_from_mv(uint16_t pack_mv, battery_chemistry_t chem)
{
    chem = battery_pct_normalize_chemistry(chem);

    switch (chem) {
    case BATTERY_CHEM_AA_ALK_4S:
        return battery_pct_interpolate(s_aa_alk_4s_knots,
                                       AA_ALK_4S_KNOT_COUNT,
                                       pack_mv);
    case BATTERY_CHEM_AA_NIMH_4S:
        return battery_pct_interpolate(s_aa_nimh_4s_knots,
                                       KNOTS(s_aa_nimh_4s_knots), pack_mv);
    case BATTERY_CHEM_AA_LI_4S:
        return battery_pct_interpolate(s_aa_li_4s_knots,
                                       KNOTS(s_aa_li_4s_knots), pack_mv);
    default:
        return battery_pct_interpolate(s_aa_alk_4s_knots,
                                       AA_ALK_4S_KNOT_COUNT,
                                       pack_mv);
    }
}

static const char *const s_chem_names[BATTERY_CHEM_COUNT] = {
    "alkaline", "nimh", "lithium",
};

const char *battery_chem_name(battery_chemistry_t chem)
{
    return s_chem_names[battery_pct_normalize_chemistry(chem)];
}

bool battery_chem_parse(const char *s, battery_chemistry_t *out)
{
    unsigned i;

    if (s == NULL || out == NULL) {
        return false;
    }
    for (i = 0u; i < (unsigned)BATTERY_CHEM_COUNT; i++) {
        if (strcmp(s, s_chem_names[i]) == 0) {
            *out = (battery_chemistry_t)i;
            return true;
        }
    }
    return false;
}

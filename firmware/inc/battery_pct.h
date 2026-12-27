/*
 * Battery percentage from pack voltage — spec/30-processes/battery-monitoring.md
 */

#ifndef BATTERY_PCT_H
#define BATTERY_PCT_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    BATTERY_CHEM_AA_ALK_4S = 0,   /* 4x AA alkaline, 6.0 V fresh */
    BATTERY_CHEM_AA_NIMH_4S,      /* 4x AA NiMH rechargeable, 5.6 V full */
    BATTERY_CHEM_AA_LI_4S,        /* 4x AA lithium primary (L91), 7.2 V fresh */
    BATTERY_CHEM_COUNT
} battery_chemistry_t;

battery_chemistry_t battery_pct_default_chemistry(void);
uint8_t battery_pct_from_mv(uint16_t pack_mv, battery_chemistry_t chem);
const char *battery_chem_name(battery_chemistry_t chem);
bool battery_chem_parse(const char *s, battery_chemistry_t *out);

#endif /* BATTERY_PCT_H */

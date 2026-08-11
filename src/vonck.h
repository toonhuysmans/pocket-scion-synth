#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VONCK_INSTRUMENT_COUNT 32u
#define VONCK_MACRO_COUNT 4u

typedef struct {
    const char *name;
    const char *low;
    const char *high;
} vonck_macro_meta_t;

typedef struct {
    const char *name;
    vonck_macro_meta_t macro[VONCK_MACRO_COUNT];
    uint8_t palette[3];
    uint8_t renderer;
    uint8_t source_patch;
} vonck_instrument_meta_t;

const vonck_instrument_meta_t *vonck_instrument(uint8_t instrument);
uint8_t vonck_macro_curve(uint8_t instrument, uint8_t macro, uint8_t value);

#ifdef __cplusplus
}
#endif

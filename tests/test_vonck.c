#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "vonck.h"

int main(void) {
    for (unsigned instrument = 0u; instrument < VONCK_INSTRUMENT_COUNT;
         ++instrument) {
        const vonck_instrument_meta_t *meta =
            vonck_instrument((uint8_t)instrument);
        assert(meta != NULL && meta->name != NULL && strlen(meta->name) > 2u);
        assert(meta->renderer == instrument);
        for (unsigned macro = 0u; macro < VONCK_MACRO_COUNT; ++macro) {
            assert(meta->macro[macro].name != NULL);
            assert(meta->macro[macro].low != NULL);
            assert(meta->macro[macro].high != NULL);
            uint8_t previous = 0u;
            for (unsigned value = 0u; value < 128u; ++value) {
                uint8_t curved = vonck_macro_curve(
                    (uint8_t)instrument, (uint8_t)macro, (uint8_t)value);
                assert(curved >= previous);
                previous = curved;
            }
            assert(vonck_macro_curve((uint8_t)instrument,
                (uint8_t)macro, 0u) == 0u);
            assert(vonck_macro_curve((uint8_t)instrument,
                (uint8_t)macro, 127u) == 127u);
        }
    }
    puts("vonck catalogue: all tests passed");
    return 0;
}

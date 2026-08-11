#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VONCK_WAVETABLE_FRAME_COUNT 16u
#define VONCK_WAVETABLE_SAMPLE_COUNT 256u
#define VONCK_WAVETABLE_SLOT_COUNT 32u

void wavetable_select(uint8_t slot);
uint8_t wavetable_slot(void);
const int16_t *wavetable_frames(void);
bool wavetable_upload_begin(uint8_t user_slot);
bool wavetable_upload_chunk(uint8_t frame, uint16_t offset,
                            const uint8_t *samples, uint8_t count);
bool wavetable_upload_end(void);

#ifdef __cplusplus
}
#endif

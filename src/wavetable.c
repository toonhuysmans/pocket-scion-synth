#include "wavetable.h"

#include <stdbool.h>
#include <math.h>

// Only the active 16-frame table lives in SRAM. Factory slots are generated
// deterministically; slots 16..31 reserve the same canonical representation
// for user uploads without multiplying live RAM use.
static int16_t active_frames[VONCK_WAVETABLE_FRAME_COUNT][
    VONCK_WAVETABLE_SAMPLE_COUNT + 1u];
static uint8_t active_slot;
static bool uploading;

void wavetable_select(uint8_t slot) {
    active_slot=(uint8_t)(slot%VONCK_WAVETABLE_SLOT_COUNT);
    unsigned character=(unsigned)(active_slot&15u);
    for(unsigned frame=0;frame<VONCK_WAVETABLE_FRAME_COUNT;++frame){
        float morph=(float)frame/15.0f;
        for(unsigned sample=0;sample<VONCK_WAVETABLE_SAMPLE_COUNT;++sample){
            float phase=6.28318530718f*(float)sample/256.0f;
            float value=0.0f;
            unsigned harmonics=2u+(character%7u);
            for(unsigned harmonic=1u;harmonic<=harmonics;++harmonic){
                float tilt=1.0f/(float)(harmonic+(character%3u));
                float moving=1.0f-morph+
                    morph*((harmonic+character)%3u==0u?1.8f:0.35f);
                value+=sinf(phase*(float)harmonic+
                    morph*(float)((character*harmonic)%5u))*tilt*moving;
            }
            value=tanhf(value*(0.7f+morph*(float)(character%5u)*0.18f));
            active_frames[frame][sample]=(int16_t)(value*14500.0f);
        }
        active_frames[frame][256]=active_frames[frame][0];
    }
}

uint8_t wavetable_slot(void){return active_slot;}
const int16_t *wavetable_frames(void){return &active_frames[0][0];}

bool wavetable_upload_begin(uint8_t user_slot){
    if(user_slot>=16u)return false;
    active_slot=(uint8_t)(16u+user_slot);
    for(unsigned frame=0;frame<16u;++frame)
        for(unsigned sample=0;sample<=256u;++sample)
            active_frames[frame][sample]=0;
    uploading=true;
    return true;
}

bool wavetable_upload_chunk(uint8_t frame,uint16_t offset,
                            const uint8_t *samples,uint8_t count){
    if(!uploading||frame>=16u||offset>=256u||samples==0||
       (uint16_t)(offset+count)>256u)return false;
    for(uint8_t index=0;index<count;++index)
        active_frames[frame][offset+index]=(int16_t)(
            ((int)samples[index]-64)*256);
    return true;
}

bool wavetable_upload_end(void){
    if(!uploading)return false;
    for(unsigned frame=0;frame<16u;++frame)
        active_frames[frame][256]=active_frames[frame][0];
    uploading=false;
    return true;
}

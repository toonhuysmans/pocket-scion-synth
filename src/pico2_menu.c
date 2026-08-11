#include "pico2_menu.h"

#if PICO_RP2350

#include <stdio.h>
#include <string.h>

#include "display.h"
#include "pico/time.h"
#include "sam_voice.h"

typedef struct {
    uint8_t macro;
    uint8_t overlay_style;
    uint8_t word_offset;
    bool voice_was_active;
    bool speech_showing;
    uint64_t overlay_until_us;
    uint64_t next_display_us;
    uint64_t next_word_us;
    char overlay[32];
    char current_word[20];
    char speech_text[SAM_VOICE_PHRASE_LENGTH];
} performance_state_t;

static performance_state_t performance;

static void show_overlay(uint8_t style, const char *text, uint64_t duration_us) {
    snprintf(performance.overlay, sizeof(performance.overlay), "%s", text);
    performance.overlay_style = style;
    performance.overlay_until_us = time_us_64() + duration_us;
    performance.next_display_us = 0u;
}

static void show_instrument(const synth_t *synth) {
    show_overlay(DISPLAY_OVERLAY_INSTRUMENT, synth_instrument_name(synth),
                 1800000u);
}

static void show_macro(const synth_t *synth) {
    show_overlay(DISPLAY_OVERLAY_PARAMETER,
                 synth_macro_name(synth, performance.macro), 1200000u);
}

static bool next_word(uint8_t offset, char *word, size_t capacity,
                      uint8_t *next_offset) {
    unsigned i = offset;
    while (performance.speech_text[i] != '\0' &&
           !((performance.speech_text[i] >= 'A' &&
              performance.speech_text[i] <= 'Z') ||
             (performance.speech_text[i] >= 'a' &&
              performance.speech_text[i] <= 'z') ||
             (performance.speech_text[i] >= '0' &&
              performance.speech_text[i] <= '9'))) {
        ++i;
    }
    if (performance.speech_text[i] == '\0') return false;
    unsigned length = 0u;
    while (performance.speech_text[i] != '\0' &&
           ((performance.speech_text[i] >= 'A' &&
             performance.speech_text[i] <= 'Z') ||
            (performance.speech_text[i] >= 'a' &&
             performance.speech_text[i] <= 'z') ||
            (performance.speech_text[i] >= '0' &&
             performance.speech_text[i] <= '9') ||
            performance.speech_text[i] == '-')) {
        if (length + 1u < capacity) word[length++] = performance.speech_text[i];
        ++i;
    }
    word[length] = '\0';
    *next_offset = (uint8_t)i;
    return length != 0u;
}

void pico2_menu_init(void) {
    performance = (performance_state_t){0};
    performance.next_display_us = time_us_64();
}

void pico2_menu_show(synth_t *synth) {
    show_instrument(synth);
}

bool pico2_menu_handle(synth_t *synth, control_event_t event) {
    switch (event) {
    case CONTROL_PARAMETER_ENTER:
        synth_set_instrument_step(synth, 1);
        show_instrument(synth);
        return true;
    case CONTROL_PARAMETER_BACK:
        synth_set_instrument_step(synth, -1);
        show_instrument(synth);
        return true;
    case CONTROL_PARAMETER_NEXT:
        performance.macro = (uint8_t)((performance.macro + 1u) % 4u);
        show_macro(synth);
        return true;
    case CONTROL_PARAMETER_PREVIOUS:
        performance.macro = (uint8_t)((performance.macro + 3u) % 4u);
        show_macro(synth);
        return true;
    case CONTROL_PARAMETER_INCREASE:
        synth_set_macro_step(synth, performance.macro, 1);
        show_macro(synth);
        return true;
    case CONTROL_PARAMETER_DECREASE:
        synth_set_macro_step(synth, performance.macro, -1);
        show_macro(synth);
        return true;
    case CONTROL_NONE:
        return false;
    default:
        return false;
    }
}

void pico2_menu_service(synth_t *synth) {
    uint64_t now = time_us_64();
    bool voice_active = sam_voice_active();
    if (voice_active && !performance.voice_was_active &&
        synth->speech_last_phrase < SAM_VOICE_PHRASE_COUNT &&
        synth_editor_get_phrase(synth, synth_program_id(synth),
                                synth->speech_last_phrase,
                                performance.speech_text,
                                sizeof(performance.speech_text))) {
        performance.speech_showing = true;
        performance.word_offset = 0u;
        performance.current_word[0] = '\0';
        performance.next_word_us = now;
    }
    performance.voice_was_active = voice_active;

    if (performance.speech_showing && now >= performance.next_word_us) {
        uint8_t next_offset = 0u;
        if (next_word(performance.word_offset, performance.current_word,
                      sizeof(performance.current_word), &next_offset)) {
            performance.word_offset = next_offset;
            uint16_t speed = 72u;
            (void)synth_editor_get(synth, SYNTH_EDITOR_SCOPE_PATCH,
                                   synth_program_id(synth),
                                   SYNTH_EDITOR_SPEECH_LANE, 2u, &speed);
            unsigned duration =
                120u + (unsigned)strlen(performance.current_word) * 55u;
            duration = duration * (speed == 0u ? 1u : speed) / 72u;
            if (duration < 180u) duration = 180u;
            if (duration > 1400u) duration = 1400u;
            performance.next_word_us = now + (uint64_t)duration * 1000u;
        } else if (voice_active) {
            performance.current_word[0] = '\0';
            performance.next_word_us = now + 100000u;
        } else {
            performance.speech_showing = false;
            performance.current_word[0] = '\0';
        }
    }

    if (now < performance.next_display_us) return;
    uint8_t style = DISPLAY_OVERLAY_NONE;
    const char *overlay = NULL;
    int16_t value = 0;
    if (now < performance.overlay_until_us) {
        style = performance.overlay_style;
        overlay = performance.overlay;
        if (style == DISPLAY_OVERLAY_PARAMETER) {
            value = synth_macro(synth, performance.macro);
        }
    } else if (performance.speech_showing &&
               performance.current_word[0] != '\0') {
        style = DISPLAY_OVERLAY_WORD;
        overlay = performance.current_word;
    }

    uint8_t phase = (uint8_t)((synth->transport_frame >> 11u) & 63u);
    uint8_t motion = (uint8_t)(synth->sequence_step + synth->visual_lfo +
                               (uint8_t)synth->note_on_counter);
    uint8_t density = (uint8_t)(synth->euclid_pulses[0] +
                                synth->euclid_pulses[1] +
                                synth->euclid_pulses[2]);
    uint8_t sensor = (uint8_t)(synth->sensor_expression * 127.0f);
    display_screensaver_step(phase, motion, density, sensor,
                             synth_program_id(synth),
                             synth->macro_effective, style, overlay, value);
    performance.next_display_us = now + 50000u;
}

#endif

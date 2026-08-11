#include "sensor.h"

#include <string.h>

#include "board_pins.h"
#include "hardware/gpio.h"
#include "hardware/sync.h"
#include "pico/time.h"

#define EDGE_QUEUE_SIZE 32u
#define MAX_WINDOW_SIZE 24u

static volatile uint32_t edge_queue[EDGE_QUEUE_SIZE];
static volatile uint8_t edge_head;
static volatile uint8_t edge_tail;
static volatile uint32_t dropped_edges;
static uint32_t rejected_edges;

static uint32_t intervals[MAX_WINDOW_SIZE];
static uint8_t interval_count;
static uint8_t configured_window_size = 10u;
static uint16_t configured_minimum_interval_us = 2500u;
static uint32_t configured_activity_timeout_us = 1500000u;
static uint32_t last_timestamp;
static bool have_last_timestamp;
static bool window_ready;
#if PICO_RP2350
static uint32_t simulated_next_window_us;
static uint32_t simulated_rng;
static uint16_t simulated_pressure_hold;
static uint16_t simulated_texture_hold;
static uint16_t simulated_phase_a;
static uint16_t simulated_phase_b;
static uint16_t simulated_phase_c;
static int32_t simulated_pressure_q8;
static int32_t simulated_pressure_target_q8;
static int32_t simulated_texture_q8;
static int32_t simulated_texture_target_q8;
static int32_t simulated_gesture_q8;

static uint32_t simulated_random(void) {
    uint32_t value = simulated_rng;
    value ^= value << 13u;
    value ^= value >> 17u;
    value ^= value << 5u;
    simulated_rng = value;
    return value;
}

static int32_t simulated_triangle(uint16_t phase, uint16_t period) {
    uint32_t position = phase;
    uint32_t half = period / 2u;
    uint32_t rising = position < half ? position : period - position;
    return (int32_t)(rising * 254u / half) - 127;
}

static int32_t simulated_clamp(int32_t value, int32_t low, int32_t high) {
    if (value < low) return low;
    if (value > high) return high;
    return value;
}
#endif

#if !PICO_RP2350
static void sensor_gpio_irq(uint gpio, uint32_t events) {
    (void)gpio;
    (void)events;
    uint8_t head = edge_head;
    uint8_t next = (uint8_t)((head + 1u) & (EDGE_QUEUE_SIZE - 1u));
    if (next == edge_tail) {
        dropped_edges++;
        return;
    }
    edge_queue[head] = time_us_32();
    __compiler_memory_barrier();
    edge_head = next;
}
#endif

void sensor_init(void) {
    memset(intervals, 0, sizeof(intervals));
#if PICO_RP2350
    // A Pico 2 development unit has no Pocket SCION GPIO0 sensor attached.
    // Keep the input logically active and synthesize a gently moving window
    // below so the generative engine, voice, MIDI, and editor can be used
    // without a disconnected-input timeout.
    simulated_next_window_us = time_us_32();
    simulated_rng = 0x6d2b79f5u;
    simulated_pressure_hold = 1u;
    simulated_texture_hold = 1u;
    simulated_phase_a = 0u;
    simulated_phase_b = 137u;
    simulated_phase_c = 419u;
    simulated_pressure_q8 = 50 << 8;
    simulated_pressure_target_q8 = 50 << 8;
    simulated_texture_q8 = 38 << 8;
    simulated_texture_target_q8 = 38 << 8;
    simulated_gesture_q8 = 0;
#else
    gpio_init(PIN_SENSOR);
    gpio_set_dir(PIN_SENSOR, GPIO_IN);
    gpio_disable_pulls(PIN_SENSOR);
    gpio_set_irq_enabled_with_callback(
        PIN_SENSOR,
        GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL,
        true,
        sensor_gpio_irq
    );
#endif
}

void sensor_configure(uint8_t window_size, uint16_t minimum_interval_us,
                      uint16_t activity_timeout_ms) {
    if (window_size < 4u) window_size = 4u;
    if (window_size > MAX_WINDOW_SIZE) window_size = MAX_WINDOW_SIZE;
    if (minimum_interval_us < 500u) minimum_interval_us = 500u;
    if (minimum_interval_us > 10000u) minimum_interval_us = 10000u;
    if (activity_timeout_ms < 100u) activity_timeout_ms = 100u;
    if (activity_timeout_ms > 10000u) activity_timeout_ms = 10000u;

    uint32_t irq_state = save_and_disable_interrupts();
    if (configured_window_size != window_size) {
        interval_count = 0u;
        window_ready = false;
    }
    configured_window_size = window_size;
    configured_minimum_interval_us = minimum_interval_us;
    configured_activity_timeout_us = (uint32_t)activity_timeout_ms * 1000u;
    restore_interrupts(irq_state);
}

void sensor_service(void) {
#if PICO_RP2350
    // Sensor windows are generated in sensor_take_window().
    return;
#else
    unsigned processed = 0;
    while (edge_tail != edge_head && processed < 8u) {
        processed++;
        uint8_t tail = edge_tail;
        uint32_t timestamp = edge_queue[tail];
        edge_tail = (uint8_t)((tail + 1u) & (EDGE_QUEUE_SIZE - 1u));

        if (!have_last_timestamp) {
            last_timestamp = timestamp;
            have_last_timestamp = true;
            continue;
        }

        uint32_t elapsed = timestamp - last_timestamp;
        if (elapsed <= configured_minimum_interval_us) {
            rejected_edges++;
            continue;
        }
        last_timestamp = timestamp;

        if (!window_ready) {
            intervals[interval_count++] = elapsed;
            if (interval_count == configured_window_size) {
                interval_count = 0;
                window_ready = true;
            }
        }
    }
#endif
}

bool sensor_take_window(sensor_stats_t *out, float sensitivity) {
#if PICO_RP2350
    if (out == NULL) return false;
    const uint32_t now = time_us_32();
    if ((int32_t)(now - simulated_next_window_us) < 0) return false;
    simulated_next_window_us = now + 20000u;

    // The standalone unit has no physical plant input. Model one as bounded,
    // independently wandering pressure and texture, three incommensurate slow
    // cycles, and occasional gestures. The xorshift state prevents a short
    // audible loop while the target smoothing keeps motion organic.
    if (--simulated_pressure_hold == 0u) {
        simulated_pressure_target_q8 =
            (int32_t)(10u + simulated_random() % 108u) << 8;
        simulated_pressure_hold =
            (uint16_t)(55u + simulated_random() % 240u);
    }
    if (--simulated_texture_hold == 0u) {
        simulated_texture_target_q8 =
            (int32_t)(10u + simulated_random() % 96u) << 8;
        simulated_texture_hold =
            (uint16_t)(35u + simulated_random() % 190u);
    }
    simulated_pressure_q8 +=
        (simulated_pressure_target_q8 - simulated_pressure_q8) / 37;
    simulated_texture_q8 +=
        (simulated_texture_target_q8 - simulated_texture_q8) / 29;

    simulated_phase_a = (uint16_t)((simulated_phase_a + 1u) % 257u);
    simulated_phase_b = (uint16_t)((simulated_phase_b + 1u) % 509u);
    simulated_phase_c = (uint16_t)((simulated_phase_c + 1u) % 887u);
    int32_t slow_motion =
        simulated_triangle(simulated_phase_a, 257u) * 9 +
        simulated_triangle(simulated_phase_b, 509u) * 6 +
        simulated_triangle(simulated_phase_c, 887u) * 4;

    // Roughly once every 8–30 seconds, introduce a pressure impulse. Its
    // exponential tail creates a natural transient and recovery rather than
    // another fixed-period LFO.
    if (simulated_gesture_q8 == 0 &&
        (simulated_random() & 1023u) < 2u) {
        int32_t amount = (int32_t)(24u + simulated_random() % 52u) << 8;
        simulated_gesture_q8 =
            (simulated_random() & 1u) != 0u ? amount : -amount / 2;
    }
    int32_t gesture = simulated_gesture_q8;
    simulated_gesture_q8 = simulated_gesture_q8 * 31 / 32;
    if (simulated_gesture_q8 > -16 && simulated_gesture_q8 < 16)
        simulated_gesture_q8 = 0;

    int32_t pressure = (simulated_pressure_q8 + gesture) >> 8;
    pressure += slow_motion / 127;
    pressure = simulated_clamp(pressure, 0, 127);
    int32_t texture = simulated_clamp(simulated_texture_q8 >> 8, 4, 127);

    uint32_t simulated[MAX_WINDOW_SIZE];
    const int32_t mean = 62500 - pressure * 205;
    for (unsigned index = 0u; index < configured_window_size; ++index) {
        int32_t random =
            (int32_t)(simulated_random() & 255u) - 128;
        int32_t alternating = (index & 1u) != 0u ? texture * 5 :
                                                        -texture * 5;
        int32_t interval = mean + alternating + random * texture / 5;
        interval = simulated_clamp(interval, 16000, 68000);
        simulated[index] = (uint32_t)interval;
    }
    sensor_analyze_intervals(simulated, configured_window_size,
                             sensitivity, out);
    return true;
#else
    if (!window_ready) {
        return false;
    }

    uint32_t local[MAX_WINDOW_SIZE];
    uint32_t irq_state = save_and_disable_interrupts();
    uint8_t count = configured_window_size;
    memcpy(local, intervals, (size_t)count * sizeof(local[0]));
    window_ready = false;
    restore_interrupts(irq_state);

    sensor_analyze_intervals(local, count, sensitivity, out);
    return true;
#endif
}

uint32_t sensor_dropped_edges(void) {
    return dropped_edges;
}

uint32_t sensor_rejected_edges(void) {
    return rejected_edges;
}

uint16_t sensor_activity_age_ms(void) {
    if (!have_last_timestamp) return 16383u;
    uint32_t age_ms = (uint32_t)(time_us_32() - last_timestamp) / 1000u;
    return (uint16_t)(age_ms > 16383u ? 16383u : age_ms);
}

bool sensor_has_recent_activity(void) {
#if PICO_RP2350
    return true;
#else
    return have_last_timestamp &&
        (uint32_t)(time_us_32() - last_timestamp) <=
            configured_activity_timeout_us;
#endif
}

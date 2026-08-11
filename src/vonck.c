#include "vonck.h"

#define M(name_, low_, high_) {name_, low_, high_}
#define I(name_, r_, g_, blue_, source_, ma_, mb_, mc_, md_) \
    {name_, {ma_, mb_, mc_, md_}, {r_, g_, blue_}, __COUNTER__, source_}

static const vonck_instrument_meta_t instruments[VONCK_INSTRUMENT_COUNT] = {
    I("Rough Sea", 24, 83, 116, 48, M("Sea State","Calm","Heavy"), M("Wind","Still","Gale"), M("Depth","Surface","Abyss"), M("Foam","Clear","Whiteout")),
    I("Forest After Rain", 42, 105, 72, 34, M("Canopy","Open","Overgrown"), M("Drip","Sparse","Downpour"), M("Moss","Dry","Lush"), M("Mist","Clear","Veiled")),
    I("Black Ice", 132, 178, 205, 22, M("Friction","Grip","Glide"), M("Crack","Solid","Shattered"), M("Cold","Cool","Absolute"), M("Reflection","Dull","Mirrored")),
    I("Subterranean River", 17, 58, 83, 52, M("Current","Still","Rushing"), M("Depth","Shallow","Bottomless"), M("Cavern","Narrow","Vast"), M("Silt","Clear","Turbid")),
    I("Lunar Tides", 79, 92, 151, 81, M("Pull","Weak","Irresistible"), M("Phase","Dark","Full"), M("Horizon","Near","Endless"), M("Undertow","Gentle","Deep")),
    I("Desert Radio", 171, 112, 50, 117, M("Distance","Near","Remote"), M("Static","Clean","Storm"), M("Heat","Cool","Mirage"), M("Signal","Lost","Locked")),
    I("Polar Dawn", 125, 203, 218, 92, M("Light","Dim","Blazing"), M("Ice","Soft","Hard"), M("Width","Point","Expanse"), M("Shimmer","Still","Dancing")),
    I("Volcanic Snow", 201, 72, 43, 59, M("Heat","Frozen","Molten"), M("Ash","Clear","Choked"), M("Melt","Powder","Slush"), M("Whiteout","Visible","Blind")),
    I("Optimistic Dreams", 242, 181, 77, 66, M("Hope","Tender","Radiant"), M("Lucidity","Hazy","Lucid"), M("Lift","Grounded","Soaring"), M("Glow","Dim","Golden")),
    I("Memory Fog", 143, 132, 160, 85, M("Recall","Faint","Vivid"), M("Blur","Sharp","Dissolved"), M("Distance","Close","Ancient"), M("Warmth","Cold","Tender")),
    I("Deep Sleep", 34, 33, 75, 80, M("Depth","Drowsy","Abyssal"), M("Breath","Tense","Slow"), M("Drift","Anchored","Weightless"), M("Dream","Blank","Vivid")),
    I("Friendly Ghosts", 183, 205, 195, 100, M("Presence","Absent","Near"), M("Mischief","Shy","Playful"), M("Transparency","Solid","Ethereal"), M("Chorus","One","Many")),
    I("Quiet Emergency", 166, 49, 51, 29, M("Tension","Calm","Acute"), M("Restraint","Loose","Contained"), M("Alarm","Hidden","Urgent"), M("Resolve","Fragile","Steady")),
    I("Velvet Gravity", 89, 42, 92, 69, M("Weight","Feather","Crushing"), M("Softness","Coarse","Velvet"), M("Orbit","Stable","Falling"), M("Darkness","Dusky","Black")),
    I("Carnival at Dusk", 218, 76, 118, 115, M("Joy","Wistful","Manic"), M("Shadow","Noon","Night"), M("Motion","Stroll","Whirl"), M("Detune","Sweet","Warped")),
    I("Infinite Stairwell", 85, 96, 109, 95, M("Rise","Level","Ascending"), M("Repetition","Sparse","Endless"), M("Vertigo","Stable","Spinning"), M("Distance","Near","Infinite")),
    I("Paper Birds", 219, 205, 168, 99, M("Flock","Solo","Swarm"), M("Fold","Smooth","Angular"), M("Air","Still","Gusting"), M("Fragility","Firm","Torn")),
    I("Glass Garden", 104, 201, 184, 101, M("Growth","Seed","Bloom"), M("Refraction","Clear","Prismatic"), M("Brittleness","Soft","Shattered"), M("Dew","Dry","Sparkling")),
    I("Clockwork Insects", 176, 144, 52, 111, M("Swarm","Lone","Infested"), M("Precision","Loose","Exact"), M("Shell","Soft","Metallic"), M("Twitch","Calm","Frantic")),
    I("Electric Orchard", 167, 217, 64, 104, M("Ripeness","Green","Overripe"), M("Spark","Dormant","Charged"), M("Branch","Bare","Tangled"), M("Buzz","Quiet","Alive")),
    I("Plastic Jungle", 40, 207, 129, 121, M("Density","Sparse","Choked"), M("Gloss","Matte","Chrome"), M("Wildness","Tame","Feral"), M("Humidity","Dry","Steaming")),
    I("Sleeping Machines", 76, 91, 107, 67, M("Wakefulness","Dormant","Awake"), M("Weight","Light","Industrial"), M("Rust","New","Corroded"), M("Pulse","Slow","Driven")),
    I("Broken Carousel", 205, 123, 60, 55, M("Spin","Stopped","Runaway"), M("Age","New","Ruined"), M("Cheer","Sweet","Uncanny"), M("Wobble","True","Broken")),
    I("Neon Traffic", 223, 46, 151, 125, M("Speed","Parked","Blurring"), M("Congestion","Empty","Gridlock"), M("Voltage","Dim","Hot"), M("Rain","Dry","Soaked")),
    I("Solar Bloom", 239, 138, 32, 106, M("Heat","Cool","Scorching"), M("Petals","Closed","Exploded"), M("Orbit","Stable","Chaotic"), M("Flare","Quiet","Blinding")),
    I("Magnetic Storm", 70, 119, 231, 127, M("Charge","Neutral","Saturated"), M("Turbulence","Calm","Violent"), M("Polarity","Fixed","Flipping"), M("Arc","Spark","Lightning")),
    I("Empty Cathedral", 123, 111, 92, 88, M("Space","Intimate","Immense"), M("Stone","Soft","Monumental"), M("Choir","Silent","Celestial"), M("Dust","Clear","Ancient")),
    I("Rusted Satellites", 145, 82, 47, 109, M("Orbit","Low","Drifting"), M("Decay","Intact","Failing"), M("Beacon","Silent","Calling"), M("Debris","Clean","Cloud")),
    I("Fever Geometry", 229, 50, 94, 126, M("Fever","Cool","Delirious"), M("Symmetry","Organic","Perfect"), M("Fold","Flat","Impossible"), M("Strobe","Steady","Fractured")),
    I("City Underwater", 27, 127, 173, 90, M("Flood","Damp","Submerged"), M("Pressure","Shallow","Crushing"), M("Lights","Dark","Neon"), M("Echo","Dry","Sonar")),
    I("Star Nursery", 154, 89, 218, 93, M("Dust","Sparse","Nebulous"), M("Gravity","Loose","Collapsing"), M("Birth","Dormant","Igniting"), M("Radiance","Dim","Brilliant")),
    I("Edge of Signal", 221, 224, 213, 123, M("Lock","Stable","Slipping"), M("Noise","Quiet","Total"), M("Fragment","Whole","Shards"), M("Beyond","Known","Alien")),
};

const vonck_instrument_meta_t *vonck_instrument(uint8_t instrument) {
    return &instruments[instrument % VONCK_INSTRUMENT_COUNT];
}

uint8_t vonck_macro_curve(uint8_t instrument, uint8_t macro, uint8_t value) {
    // Values above the designed 0..127 character range are deliberate
    // overdrive. Preserve that excess instead of folding it through a curve
    // whose endpoints are defined only for the normal range.
    if (value > 127u) return value;
    /* Rotate through linear, ease-in, ease-out and smooth S curves so every
       instrument has deliberately different movement without runtime floats. */
    switch ((instrument + macro * 3u) & 3u) {
        case 1u: return (uint8_t)(((uint16_t)value * value + 63u) / 127u);
        case 2u: {
            uint8_t inverse = (uint8_t)(127u - value);
            return (uint8_t)(127u - ((uint16_t)inverse * inverse + 63u) / 127u);
        }
        case 3u: {
            uint32_t x = value;
            return (uint8_t)((x * x * (381u - 2u * x) + 8064u) / 16129u);
        }
        default: return value;
    }
}

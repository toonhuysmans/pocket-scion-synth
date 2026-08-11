export interface MacroIdentity { name: string; low: string; high: string }
export interface InstrumentIdentity {
  name: string;
  palette: [number, number, number];
  macros: [MacroIdentity, MacroIdentity, MacroIdentity, MacroIdentity];
}
const m=(name:string,low:string,high:string):MacroIdentity=>({name,low,high});
const i=(name:string,palette:[number,number,number],
  macros:[MacroIdentity,MacroIdentity,MacroIdentity,MacroIdentity]):InstrumentIdentity=>
  ({name,palette,macros});

export const instruments:InstrumentIdentity[]=[
i("Rough Sea",[24,83,116],[m("Sea State","Calm","Heavy"),m("Wind","Still","Gale"),m("Depth","Surface","Abyss"),m("Foam","Clear","Whiteout")]),
i("Forest After Rain",[42,105,72],[m("Canopy","Open","Overgrown"),m("Drip","Sparse","Downpour"),m("Moss","Dry","Lush"),m("Mist","Clear","Veiled")]),
i("Black Ice",[132,178,205],[m("Friction","Grip","Glide"),m("Crack","Solid","Shattered"),m("Cold","Cool","Absolute"),m("Reflection","Dull","Mirrored")]),
i("Subterranean River",[17,58,83],[m("Current","Still","Rushing"),m("Depth","Shallow","Bottomless"),m("Cavern","Narrow","Vast"),m("Silt","Clear","Turbid")]),
i("Lunar Tides",[79,92,151],[m("Pull","Weak","Irresistible"),m("Phase","Dark","Full"),m("Horizon","Near","Endless"),m("Undertow","Gentle","Deep")]),
i("Desert Radio",[171,112,50],[m("Distance","Near","Remote"),m("Static","Clean","Storm"),m("Heat","Cool","Mirage"),m("Signal","Lost","Locked")]),
i("Polar Dawn",[125,203,218],[m("Light","Dim","Blazing"),m("Ice","Soft","Hard"),m("Width","Point","Expanse"),m("Shimmer","Still","Dancing")]),
i("Volcanic Snow",[201,72,43],[m("Heat","Frozen","Molten"),m("Ash","Clear","Choked"),m("Melt","Powder","Slush"),m("Whiteout","Visible","Blind")]),
i("Optimistic Dreams",[242,181,77],[m("Hope","Tender","Radiant"),m("Lucidity","Hazy","Lucid"),m("Lift","Grounded","Soaring"),m("Glow","Dim","Golden")]),
i("Memory Fog",[143,132,160],[m("Recall","Faint","Vivid"),m("Blur","Sharp","Dissolved"),m("Distance","Close","Ancient"),m("Warmth","Cold","Tender")]),
i("Deep Sleep",[34,33,75],[m("Depth","Drowsy","Abyssal"),m("Breath","Tense","Slow"),m("Drift","Anchored","Weightless"),m("Dream","Blank","Vivid")]),
i("Friendly Ghosts",[183,205,195],[m("Presence","Absent","Near"),m("Mischief","Shy","Playful"),m("Transparency","Solid","Ethereal"),m("Chorus","One","Many")]),
i("Quiet Emergency",[166,49,51],[m("Tension","Calm","Acute"),m("Restraint","Loose","Contained"),m("Alarm","Hidden","Urgent"),m("Resolve","Fragile","Steady")]),
i("Velvet Gravity",[89,42,92],[m("Weight","Feather","Crushing"),m("Softness","Coarse","Velvet"),m("Orbit","Stable","Falling"),m("Darkness","Dusky","Black")]),
i("Carnival at Dusk",[218,76,118],[m("Joy","Wistful","Manic"),m("Shadow","Noon","Night"),m("Motion","Stroll","Whirl"),m("Detune","Sweet","Warped")]),
i("Infinite Stairwell",[85,96,109],[m("Rise","Level","Ascending"),m("Repetition","Sparse","Endless"),m("Vertigo","Stable","Spinning"),m("Distance","Near","Infinite")]),
i("Paper Birds",[219,205,168],[m("Flock","Solo","Swarm"),m("Fold","Smooth","Angular"),m("Air","Still","Gusting"),m("Fragility","Firm","Torn")]),
i("Glass Garden",[104,201,184],[m("Growth","Seed","Bloom"),m("Refraction","Clear","Prismatic"),m("Brittleness","Soft","Shattered"),m("Dew","Dry","Sparkling")]),
i("Clockwork Insects",[176,144,52],[m("Swarm","Lone","Infested"),m("Precision","Loose","Exact"),m("Shell","Soft","Metallic"),m("Twitch","Calm","Frantic")]),
i("Electric Orchard",[167,217,64],[m("Ripeness","Green","Overripe"),m("Spark","Dormant","Charged"),m("Branch","Bare","Tangled"),m("Buzz","Quiet","Alive")]),
i("Plastic Jungle",[40,207,129],[m("Density","Sparse","Choked"),m("Gloss","Matte","Chrome"),m("Wildness","Tame","Feral"),m("Humidity","Dry","Steaming")]),
i("Sleeping Machines",[76,91,107],[m("Wakefulness","Dormant","Awake"),m("Weight","Light","Industrial"),m("Rust","New","Corroded"),m("Pulse","Slow","Driven")]),
i("Broken Carousel",[205,123,60],[m("Spin","Stopped","Runaway"),m("Age","New","Ruined"),m("Cheer","Sweet","Uncanny"),m("Wobble","True","Broken")]),
i("Neon Traffic",[223,46,151],[m("Speed","Parked","Blurring"),m("Congestion","Empty","Gridlock"),m("Voltage","Dim","Hot"),m("Rain","Dry","Soaked")]),
i("Solar Bloom",[239,138,32],[m("Heat","Cool","Scorching"),m("Petals","Closed","Exploded"),m("Orbit","Stable","Chaotic"),m("Flare","Quiet","Blinding")]),
i("Magnetic Storm",[70,119,231],[m("Charge","Neutral","Saturated"),m("Turbulence","Calm","Violent"),m("Polarity","Fixed","Flipping"),m("Arc","Spark","Lightning")]),
i("Empty Cathedral",[123,111,92],[m("Space","Intimate","Immense"),m("Stone","Soft","Monumental"),m("Choir","Silent","Celestial"),m("Dust","Clear","Ancient")]),
i("Rusted Satellites",[145,82,47],[m("Orbit","Low","Drifting"),m("Decay","Intact","Failing"),m("Beacon","Silent","Calling"),m("Debris","Clean","Cloud")]),
i("Fever Geometry",[229,50,94],[m("Fever","Cool","Delirious"),m("Symmetry","Organic","Perfect"),m("Fold","Flat","Impossible"),m("Strobe","Steady","Fractured")]),
i("City Underwater",[27,127,173],[m("Flood","Damp","Submerged"),m("Pressure","Shallow","Crushing"),m("Lights","Dark","Neon"),m("Echo","Dry","Sonar")]),
i("Star Nursery",[154,89,218],[m("Dust","Sparse","Nebulous"),m("Gravity","Loose","Collapsing"),m("Birth","Dormant","Igniting"),m("Radiance","Dim","Brilliant")]),
i("Edge of Signal",[221,224,213],[m("Lock","Stable","Slipping"),m("Noise","Quiet","Total"),m("Fragment","Whole","Shards"),m("Beyond","Known","Alien")]),
];

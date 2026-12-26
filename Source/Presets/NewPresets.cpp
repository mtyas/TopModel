#include "FactoryPresets.h"

namespace ModelKeys
{
    namespace
    {
        // The choices, by their values
        enum { Strike, Pluck, Bow, Noise };
        enum { String, Tine, Bar, Membrane, Plate, Reed, Pan };
        enum { NoBody, Guitar, Soundboard, Violin, Tonebar, Drum, ReedBar, Harp, Tube, Barrel };
        enum { Magnetic, Piezo, Mic, Static, Clav };
        enum { Clean, Triode, Tape, Transformer, Diodes, Germanium, Console };
        enum { Chorus, Tremolo, Flanger, Ensemble, Phaser, WowFlutter, Echo };
        enum { Sine, Triangle, Ramp, Pulse, Wander, Steps };
        enum { PlateVerb, Room, Hall, Spring };
        enum { Nothing, Rubber, Bolt, Screw, Paper };
        enum { NotSynced, N32, N16T, N16, N16D, N8T, N8, N8D, N4T, N4, N4D, N2T, N2, N2D, N1 };

        struct Change { const char* id; float value; Change(const char* i, double v) : id(i), value(static_cast<float>(v)) {} };
        using Changes = std::vector<Change>;

        struct Bank
        {
            std::vector<Preset>& list;

            // Everything a preset doesn't mention
            void add(const char* name, const char* category, const char* about, const Changes& changes)
            {
                Preset p { name, category, {
                    { "exciterType", 0.0f }, { "hardness", 0.5f }, { "contactPos", 0.15f }, { "stiffness", 0.5f }, { "bowSpeed", 0.5f }, { "bowForce", 0.5f },
                    { "strikeClick", 0.25f }, { "rosinGrit", 0.2f }, { "particleDensity", 0.5f }, { "particleScatter", 20.0f },
                    { "resonatorType", 0.0f }, { "decayTime", 4.0f }, { "brightness", 0.6f }, { "inharmonicity", 0.05f }, { "damperRelease", 0.3f },
                    { "pitchDropAmount", 0.0f }, { "pitchDropDecay", 60.0f }, { "beatingBloom", 0.25f }, { "materialBalance", 0.5f },
                    { "bodyType", 0.0f }, { "bodySize", 1.0f }, { "bodyResonance", 0.5f }, { "bodyMix", 0.5f },
                    { "pickupType", 2.0f }, { "pickupPos", 0.8f }, { "pickupDrive", 0.1f }, { "pickupTone", 0.65f },
                    { "preampMode", 0.0f }, { "preampDrive", 0.1f }, { "preampTone", 0.6f }, { "preampLevel", 1.0f },
                    { "chorusTremoloMode", 0.0f }, { "chorusRate", 0.6f }, { "chorusDepth", 0.3f }, { "chorusMix", 0.0f },
                    { "delaySync", 0.0f }, { "modShape", 0.0f }, { "modChance", 0.0f }, { "flutterDepth", 0.3f }, { "flutterRate", 9.0f },
                    { "reverbType", 1.0f }, { "reverbSize", 0.45f }, { "reverbDamp", 0.45f }, { "reverbMix", 0.12f },
                    { "polyphony", 12.0f }, { "masterGain", 0.85f } } };
                for (const auto& c : changes)
                    p.parameters[c.id] = c.value;
                p.about = about;
                list.push_back(std::move(p));
            }
        };

        void addBass(Bank& b)
        {
            b.add("Upright in the Corner", "Bass", "A plucked double bass, wood and all", {
                { "exciterType", Pluck }, { "hardness", 0.42 }, { "contactPos", 0.22 }, { "stiffness", 0.3 }, { "decayTime", 2.6 }, { "brightness", 0.38 }, { "damperRelease", 0.18 },
                { "bodyType", Violin }, { "bodySize", 1.9 }, { "bodyResonance", 0.6 }, { "bodyMix", 0.7 }, { "preampMode", Transformer }, { "preampDrive", 0.25 }, { "polyphony", 4 }, { "masterGain", 0.46 } });
            b.add("Iron Core Bass", "Bass", "A magnetic pickup into a transformer that thickens the low end", {
                { "exciterType", Pluck }, { "hardness", 0.66 }, { "contactPos", 0.12 }, { "decayTime", 4.5 }, { "brightness", 0.55 }, { "pickupType", Magnetic }, { "pickupPos", 0.78 }, { "pickupDrive", 0.25 },
                { "preampMode", Transformer }, { "preampDrive", 0.62 }, { "preampTone", 0.5 }, { "reverbMix", 0.0 }, { "polyphony", 4 }, { "masterGain", 0.38 } });
            b.add("Slap and Pop", "Bass", "Full hardness: the thumb is heard before the note", {
                { "exciterType", Pluck }, { "hardness", 0.96 }, { "contactPos", 0.07 }, { "stiffness", 0.75 }, { "decayTime", 3.2 }, { "brightness", 0.8 }, { "damperRelease", 0.12 },
                { "pickupType", Magnetic }, { "pickupPos", 0.86 }, { "preampMode", Console }, { "preampDrive", 0.3 }, { "preampTone", 0.68 }, { "reverbMix", 0.04 }, { "polyphony", 4 }, { "masterGain", 0.54 } });
            b.add("Fuzz Cable", "Bass", "Two germanium transistors about to give up", {
                { "exciterType", Pluck }, { "hardness", 0.7 }, { "contactPos", 0.1 }, { "decayTime", 5.0 }, { "brightness", 0.6 }, { "pickupType", Magnetic }, { "pickupDrive", 0.4 },
                { "preampMode", Germanium }, { "preampDrive", 0.8 }, { "preampTone", 0.45 }, { "reverbMix", 0.03 }, { "polyphony", 2 }, { "masterGain", 0.61 } });
            b.add("Steel Tine Sub", "Bass", "A soft hammer on a long tine, deep and round", {
                { "hardness", 0.22 }, { "contactPos", 0.3 }, { "resonatorType", Tine }, { "decayTime", 3.5 }, { "brightness", 0.3 }, { "damperRelease", 0.2 }, { "bodyType", Tonebar }, { "bodySize", 1.5 }, { "bodyMix", 0.5 },
                { "pickupType", Magnetic }, { "pickupDrive", 0.35 }, { "preampMode", Triode }, { "preampDrive", 0.35 }, { "preampTone", 0.4 }, { "reverbMix", 0.0 }, { "polyphony", 4 }, { "masterGain", 0.35 } });
            b.add("Bowed Wreck", "Bass", "A bow on a loose bass string, with the tape running slow", {
                { "exciterType", Bow }, { "bowSpeed", 0.45 }, { "bowForce", 0.95 }, { "rosinGrit", 0.55 }, { "contactPos", 0.1 }, { "decayTime", 5.0 }, { "brightness", 0.5 }, { "bodyType", Violin }, { "bodySize", 1.85 }, { "bodyMix", 0.65 },
                { "preampMode", Tape }, { "preampDrive", 0.4 }, { "chorusTremoloMode", WowFlutter }, { "chorusRate", 0.3 }, { "chorusDepth", 0.35 }, { "flutterDepth", 0.15 }, { "flutterRate", 13 }, { "modChance", 0.6 }, { "chorusMix", 1.0 },
                { "reverbType", Hall }, { "reverbMix", 0.16 }, { "polyphony", 2 }, { "masterGain", 0.48 } });
            b.add("Rubber Mute", "Bass", "Short and dry: a rubber wedge near the bridge", {
                { "exciterType", Pluck }, { "hardness", 0.6 }, { "contactPos", 0.16 }, { "decayTime", 1.8 }, { "brightness", 0.55 }, { "prepObject", Rubber }, { "prepAmount", 0.5 }, { "prepPos", 0.07 },
                { "pickupType", Magnetic }, { "preampMode", Console }, { "preampDrive", 0.35 }, { "reverbMix", 0.05 }, { "polyphony", 4 }, { "masterGain", 0.66 } });
        }

        void addKeys(Bank& b)
        {
            b.add("Suitcase at Midnight", "Keys", "A tine piano with slow stereo tremolo", {
                { "hardness", 0.45 }, { "contactPos", 0.12 }, { "resonatorType", Tine }, { "decayTime", 6.0 }, { "brightness", 0.55 }, { "bodyType", Tonebar }, { "bodyMix", 0.45 },
                { "pickupType", Magnetic }, { "pickupPos", 0.9 }, { "pickupDrive", 0.32 }, { "preampMode", Triode }, { "preampDrive", 0.22 },
                { "chorusTremoloMode", Tremolo }, { "chorusRate", 4.2 }, { "chorusDepth", 0.55 }, { "chorusMix", 0.8 }, { "reverbType", Spring }, { "reverbSize", 0.45 }, { "reverbMix", 0.12 }, { "masterGain", 0.49 } });
            b.add("Small Hours Reed", "Keys", "A reed piano through a spring tank and a tired amplifier", {
                { "hardness", 0.58 }, { "resonatorType", Reed }, { "decayTime", 4.0 }, { "brightness", 0.6 }, { "bodyType", ReedBar }, { "bodyMix", 0.4 }, { "pickupType", Static }, { "pickupDrive", 0.45 },
                { "preampMode", Germanium }, { "preampDrive", 0.32 }, { "preampTone", 0.55 }, { "chorusTremoloMode", Tremolo }, { "chorusRate", 5.6 }, { "chorusDepth", 0.35 }, { "chorusMix", 0.6 }, { "modShape", Triangle },
                { "reverbType", Spring }, { "reverbSize", 0.55 }, { "reverbMix", 0.2 }, { "masterGain", 0.64 } });
            b.add("Felt Upright", "Keys", "Soft felt between the hammers and the strings", {
                { "hardness", 0.12 }, { "contactPos", 0.12 }, { "strikeClick", 0.45 }, { "decayTime", 5.5 }, { "brightness", 0.35 }, { "inharmonicity", 0.12 }, { "beatingBloom", 0.45 }, { "bodyType", Soundboard }, { "bodyResonance", 0.6 }, { "bodyMix", 0.65 },
                { "preampMode", Tape }, { "preampDrive", 0.2 }, { "chorusTremoloMode", WowFlutter }, { "chorusRate", 0.4 }, { "chorusDepth", 0.12 }, { "flutterDepth", 0.06 }, { "flutterRate", 8 }, { "modChance", 0.5 }, { "chorusMix", 1.0 }, { "reverbMix", 0.18 }, { "masterGain", 0.98 } });
            b.add("Bolts in the Grand", "Keys", "A bolt lies loose between the strings and rattles as it likes", {
                { "hardness", 0.68 }, { "contactPos", 0.13 }, { "decayTime", 5.5 }, { "brightness", 0.65 }, { "inharmonicity", 0.15 }, { "beatingBloom", 0.4 }, { "bodyType", Soundboard }, { "bodyMix", 0.55 },
                { "prepObject", Bolt }, { "prepAmount", 0.75 }, { "prepPos", 0.21 }, { "reverbType", Hall }, { "reverbSize", 0.5 }, { "reverbMix", 0.15 }, { "preampLevel", 1.26 }, { "masterGain", 1.10 } });
            b.add("Screws and Dust", "Keys", "Screws that sizzle against the wire while it rings", {
                { "hardness", 0.55 }, { "contactPos", 0.12 }, { "decayTime", 6.0 }, { "brightness", 0.6 }, { "inharmonicity", 0.12 }, { "beatingBloom", 0.35 }, { "bodyType", Soundboard }, { "bodyMix", 0.55 },
                { "prepObject", Screw }, { "prepAmount", 0.65 }, { "prepPos", 0.3 }, { "preampMode", Console }, { "preampDrive", 0.2 }, { "reverbMix", 0.2 }, { "masterGain", 1.06 } });
            b.add("Clavinet Down the Phaser", "Keys", "Phaser at full depth, with a wandering sweep", {
                { "exciterType", Pluck }, { "hardness", 0.82 }, { "contactPos", 0.08 }, { "decayTime", 2.8 }, { "brightness", 0.75 }, { "damperRelease", 0.1 }, { "pickupType", Clav }, { "pickupDrive", 0.35 },
                { "preampMode", Console }, { "preampDrive", 0.45 }, { "chorusTremoloMode", Phaser }, { "chorusRate", 0.7 }, { "chorusDepth", 1.0 }, { "chorusMix", 0.85 }, { "modShape", Wander }, { "modChance", 0.4 }, { "reverbMix", 0.08 }, { "masterGain", 0.39 } });
            b.add("Celesta in Snow", "Keys", "Small steel bars in a wide hall", {
                { "hardness", 0.5 }, { "resonatorType", Bar }, { "contactPos", 0.4 }, { "decayTime", 4.5 }, { "brightness", 0.55 }, { "materialBalance", 0.8 }, { "bodyType", Tube }, { "bodySize", 0.7 }, { "bodyMix", 0.35 },
                { "chorusTremoloMode", Chorus }, { "chorusRate", 0.5 }, { "chorusDepth", 0.3 }, { "chorusMix", 0.3 }, { "modShape", Wander }, { "reverbType", Hall }, { "reverbSize", 0.78 }, { "reverbMix", 0.32 }, { "preampLevel", 2.00 }, { "masterGain", 1.18 } });
            b.add("Toy from the Attic", "Keys", "Hard hammers on little rods, on a wobbling cassette", {
                { "hardness", 0.88 }, { "resonatorType", Tine }, { "contactPos", 0.25 }, { "decayTime", 1.8 }, { "brightness", 0.72 }, { "inharmonicity", 0.35 }, { "materialBalance", 0.65 }, { "bodyType", Harp }, { "bodySize", 0.6 }, { "bodyMix", 0.5 },
                { "preampMode", Tape }, { "preampDrive", 0.5 }, { "preampTone", 0.45 }, { "chorusTremoloMode", WowFlutter }, { "chorusRate", 1.2 }, { "chorusDepth", 0.45 }, { "flutterDepth", 0.4 }, { "flutterRate", 11 }, { "modChance", 0.7 }, { "chorusMix", 1.0 }, { "reverbMix", 0.1 }, { "masterGain", 0.67 } });
            b.add("Tine Meets Reed", "Keys", "Halfway between two electric pianos", {
                { "hardness", 0.55 }, { "resonatorType", Tine }, { "morphTo", Reed }, { "morph", 0.5 }, { "decayTime", 5.0 }, { "bodyType", Tonebar }, { "bodyMix", 0.4 }, { "pickupType", Static }, { "pickupDrive", 0.3 },
                { "preampMode", Transformer }, { "preampDrive", 0.35 }, { "chorusTremoloMode", Chorus }, { "chorusRate", 0.7 }, { "chorusDepth", 0.4 }, { "chorusMix", 0.4 }, { "reverbType", PlateVerb }, { "reverbMix", 0.14 }, { "masterGain", 0.62 } });
        }

        void addPlucks(Bank& b)
        {
            b.add("Bright Six String", "Plucks", "A steel-string guitar, strummed: play chords", {
                { "exciterType", Pluck }, { "hardness", 0.78 }, { "contactPos", 0.18 }, { "stiffness", 0.6 }, { "strumTime", 38 }, { "decayTime", 4.5 }, { "brightness", 0.72 }, { "bodyType", Guitar }, { "bodyResonance", 0.55 }, { "bodyMix", 0.7 }, { "reverbMix", 0.14 }, { "masterGain", 0.76 } });
            b.add("Nylon by the Window", "Plucks", "Fingertips on nylon", {
                { "exciterType", Pluck }, { "hardness", 0.3 }, { "contactPos", 0.28 }, { "stiffness", 0.25 }, { "decayTime", 3.0 }, { "brightness", 0.42 }, { "bodyType", Guitar }, { "bodySize", 1.1 }, { "bodyMix", 0.75 }, { "reverbMix", 0.16 }, { "masterGain", 1.10 } });
            b.add("Surf Break", "Plucks", "An electric guitar dripping with real springs", {
                { "exciterType", Pluck }, { "hardness", 0.8 }, { "contactPos", 0.09 }, { "stiffness", 0.65 }, { "decayTime", 3.5 }, { "brightness", 0.72 }, { "damperRelease", 0.15 }, { "pickupType", Magnetic }, { "pickupPos", 0.9 },
                { "preampMode", Triode }, { "preampDrive", 0.35 }, { "preampTone", 0.7 }, { "chorusTremoloMode", Tremolo }, { "chorusRate", 6.5 }, { "chorusDepth", 0.4 }, { "chorusMix", 0.7 }, { "reverbType", Spring }, { "reverbSize", 0.62 }, { "reverbDamp", 0.2 }, { "reverbMix", 0.42 }, { "masterGain", 1.00 } });
            b.add("Dotted Echoes", "Plucks", "The echo follows the tempo of the song", {
                { "exciterType", Pluck }, { "hardness", 0.72 }, { "contactPos", 0.12 }, { "decayTime", 2.2 }, { "brightness", 0.65 }, { "damperRelease", 0.12 }, { "pickupType", Magnetic }, { "preampMode", Console }, { "preampDrive", 0.25 },
                { "chorusTremoloMode", Echo }, { "delaySync", N8D }, { "chorusDepth", 0.55 }, { "chorusMix", 0.45 }, { "modChance", 0.25 }, { "reverbType", PlateVerb }, { "reverbMix", 0.12 }, { "masterGain", 0.68 } });
            b.add("Harp on a Hill", "Plucks", "A large harp, open to the wind", {
                { "exciterType", Pluck }, { "hardness", 0.45 }, { "contactPos", 0.38 }, { "decayTime", 6.0 }, { "brightness", 0.55 }, { "damperRelease", 0.8 }, { "bodyType", Harp }, { "bodySize", 1.2 }, { "bodyMix", 0.65 },
                { "reverbType", Hall }, { "reverbSize", 0.75 }, { "reverbMix", 0.28 }, { "masterGain", 0.65 } });
            b.add("Kalimba and Tape", "Plucks", "Thumbs on thin tines, repeated by a worn tape loop", {
                { "exciterType", Pluck }, { "hardness", 0.55 }, { "resonatorType", Tine }, { "contactPos", 0.6 }, { "decayTime", 2.0 }, { "brightness", 0.5 }, { "bodyType", Tube }, { "bodyMix", 0.55 }, { "preampMode", Tape }, { "preampDrive", 0.3 },
                { "chorusTremoloMode", Echo }, { "delaySync", N4T }, { "chorusDepth", 0.5 }, { "chorusMix", 0.4 }, { "modChance", 0.6 }, { "reverbMix", 0.12 }, { "masterGain", 0.44 } });
            b.add("Paper Banjo", "Plucks", "Paper woven through the strings buzzes with every note", {
                { "exciterType", Pluck }, { "hardness", 0.85 }, { "contactPos", 0.1 }, { "decayTime", 1.6 }, { "brightness", 0.7 }, { "prepObject", Paper }, { "prepAmount", 0.7 }, { "prepPos", 0.25 }, { "bodyType", Drum }, { "bodySize", 0.7 }, { "bodyMix", 0.6 }, { "reverbMix", 0.1 }, { "preampLevel", 1.16 }, { "masterGain", 1.10 } });
            b.add("Diode Harpsichord", "Plucks", "Quills, brass strings and a ring of diodes", {
                { "exciterType", Pluck }, { "hardness", 0.92 }, { "contactPos", 0.08 }, { "stiffness", 0.85 }, { "decayTime", 3.2 }, { "brightness", 0.82 }, { "damperRelease", 0.1 }, { "bodyType", Soundboard }, { "bodyMix", 0.4 },
                { "preampMode", Diodes }, { "preampDrive", 0.45 }, { "preampTone", 0.5 }, { "reverbType", Hall }, { "reverbSize", 0.45 }, { "reverbMix", 0.16 }, { "masterGain", 0.44 } });
            b.add("Rattling Sitar", "Plucks", "A screw stands in for the curved bridge", {
                { "exciterType", Pluck }, { "hardness", 0.75 }, { "contactPos", 0.07 }, { "decayTime", 6.0 }, { "brightness", 0.8 }, { "prepObject", Screw }, { "prepAmount", 0.8 }, { "prepPos", 0.04 }, { "bodyType", Guitar }, { "bodySize", 1.3 }, { "bodyMix", 0.5 },
                { "preampMode", Transformer }, { "preampDrive", 0.3 }, { "reverbMix", 0.18 }, { "masterGain", 0.65 } });
        }

        void addStrings(Bank& b)
        {
            b.add("Solo Cello", "Bowed", "Mod wheel or velocity for more bow", {
                { "exciterType", Bow }, { "bowSpeed", 0.55 }, { "bowForce", 0.6 }, { "rosinGrit", 0.3 }, { "contactPos", 0.12 }, { "decayTime", 2.5 }, { "brightness", 0.55 }, { "damperRelease", 0.2 }, { "bodyType", Violin }, { "bodySize", 1.6 }, { "bodyMix", 0.75 },
                { "reverbType", Hall }, { "reverbSize", 0.6 }, { "reverbMix", 0.2 }, { "polyphony", 2 }, { "masterGain", 0.66 } });
            b.add("Fiddle with Grit", "Bowed", "A lot of rosin and a hard hand", {
                { "exciterType", Bow }, { "bowSpeed", 0.85 }, { "bowForce", 0.85 }, { "rosinGrit", 0.75 }, { "contactPos", 0.08 }, { "decayTime", 1.8 }, { "brightness", 0.7 }, { "bodyType", Violin }, { "bodySize", 0.95 }, { "bodyMix", 0.75 }, { "preampMode", Triode }, { "preampDrive", 0.2 }, { "reverbMix", 0.15 }, { "polyphony", 2 }, { "masterGain", 0.48 } });
            b.add("String Machine", "Bowed", "Forty years old, with an ensemble that never repeats itself", {
                { "exciterType", Bow }, { "bowSpeed", 0.5 }, { "bowForce", 0.4 }, { "rosinGrit", 0.05 }, { "contactPos", 0.2 }, { "decayTime", 3.0 }, { "brightness", 0.5 }, { "damperRelease", 0.6 }, { "bodyType", Violin }, { "bodyMix", 0.45 },
                { "chorusTremoloMode", Ensemble }, { "chorusRate", 0.7 }, { "chorusDepth", 0.7 }, { "chorusMix", 0.75 }, { "modChance", 0.35 }, { "reverbType", Hall }, { "reverbMix", 0.22 }, { "masterGain", 1.03 } });
            b.add("Bowed Vibraphone", "Bowed", "A bass bow drawn along the end of the bars", {
                { "exciterType", Bow }, { "bowSpeed", 0.4 }, { "bowForce", 0.45 }, { "rosinGrit", 0.1 }, { "resonatorType", Bar }, { "contactPos", 0.05 }, { "decayTime", 7.0 }, { "brightness", 0.45 }, { "damperRelease", 0.75 }, { "materialBalance", 0.8 }, { "bodyType", Tube }, { "bodyMix", 0.5 },
                { "chorusTremoloMode", Tremolo }, { "chorusRate", 3.6 }, { "chorusDepth", 0.4 }, { "chorusMix", 0.6 }, { "modChance", 0.3 }, { "reverbType", Hall }, { "reverbSize", 0.8 }, { "reverbMix", 0.32 }, { "preampLevel", 1.81 }, { "masterGain", 1.10 } });
            b.add("Saw of Glass", "Bowed", "A bowed plate that turns into a steel pan", {
                { "exciterType", Bow }, { "bowSpeed", 0.5 }, { "bowForce", 0.4 }, { "rosinGrit", 0.12 }, { "resonatorType", Bar }, { "morphTo", Pan }, { "morph", 0.4 }, { "contactPos", 0.1 }, { "decayTime", 6.0 }, { "brightness", 0.5 }, { "damperRelease", 0.7 },
                { "chorusTremoloMode", Chorus }, { "chorusRate", 0.4 }, { "chorusDepth", 0.5 }, { "chorusMix", 0.4 }, { "modShape", Wander }, { "reverbType", PlateVerb }, { "reverbSize", 0.8 }, { "reverbMix", 0.3 }, { "preampLevel", 1.97 }, { "masterGain", 1.10 } });
            b.add("Bow into Germanium", "Bowed", "A lead that sings, spits and feeds a long echo", {
                { "exciterType", Bow }, { "bowSpeed", 0.9 }, { "bowForce", 0.7 }, { "rosinGrit", 0.4 }, { "contactPos", 0.1 }, { "decayTime", 2.5 }, { "brightness", 0.6 }, { "pickupType", Magnetic }, { "preampMode", Germanium }, { "preampDrive", 0.7 }, { "preampTone", 0.5 },
                { "chorusTremoloMode", Echo }, { "delaySync", N4 }, { "chorusDepth", 0.45 }, { "chorusMix", 0.3 }, { "modChance", 0.35 }, { "reverbType", Spring }, { "reverbMix", 0.15 }, { "polyphony", 1 }, { "masterGain", 0.43 } });
        }

        void addPads(Bank& b)
        {
            b.add("Slow Bronze", "Pads", "Soft mallets on a large plate", {
                { "hardness", 0.08 }, { "strikeClick", 0.0 }, { "resonatorType", Plate }, { "contactPos", 0.35 }, { "decayTime", 10.0 }, { "brightness", 0.35 }, { "damperRelease", 0.9 }, { "beatingBloom", 0.8 },
                { "chorusTremoloMode", Chorus }, { "chorusRate", 0.25 }, { "chorusDepth", 0.5 }, { "chorusMix", 0.45 }, { "modShape", Wander }, { "modChance", 0.5 }, { "reverbType", Hall }, { "reverbSize", 0.88 }, { "reverbMix", 0.42 }, { "masterGain", 1.07 } });
            b.add("Breath on Wire", "Pads", "Grains of air keep the strings moving", {
                { "exciterType", Noise }, { "hardness", 0.3 }, { "particleDensity", 0.85 }, { "particleScatter", 110 }, { "decayTime", 8.0 }, { "brightness", 0.45 }, { "damperRelease", 0.9 }, { "beatingBloom", 0.6 }, { "bodyType", Harp }, { "bodySize", 1.5 }, { "bodyMix", 0.45 },
                { "chorusTremoloMode", Ensemble }, { "chorusRate", 0.4 }, { "chorusDepth", 0.5 }, { "chorusMix", 0.5 }, { "modChance", 0.5 }, { "reverbType", Hall }, { "reverbSize", 0.9 }, { "reverbMix", 0.42 }, { "masterGain", 0.38 } });
            b.add("Old Cinema", "Pads", "Bowed strings on a reel that has seen better days", {
                { "exciterType", Bow }, { "bowSpeed", 0.35 }, { "bowForce", 0.35 }, { "rosinGrit", 0.1 }, { "contactPos", 0.22 }, { "decayTime", 5.0 }, { "brightness", 0.38 }, { "damperRelease", 0.75 }, { "bodyType", Violin }, { "bodySize", 1.3 }, { "bodyMix", 0.5 },
                { "preampMode", Tape }, { "preampDrive", 0.55 }, { "preampTone", 0.35 }, { "chorusTremoloMode", WowFlutter }, { "chorusRate", 0.8 }, { "chorusDepth", 0.55 }, { "flutterDepth", 0.22 }, { "flutterRate", 16 }, { "modChance", 0.8 }, { "chorusMix", 1.0 },
                { "reverbType", PlateVerb }, { "reverbSize", 0.75 }, { "reverbMix", 0.3 }, { "masterGain", 0.57 } });
            b.add("Frozen Phaser", "Pads", "A long string that the phaser slowly turns over", {
                { "hardness", 0.3 }, { "strikeClick", 0.0 }, { "contactPos", 0.09 }, { "decayTime", 11.0 }, { "brightness", 0.7 }, { "damperRelease", 0.9 }, { "beatingBloom", 0.7 }, { "bodyType", Soundboard }, { "bodyMix", 0.4 },
                { "chorusTremoloMode", Phaser }, { "chorusRate", 0.12 }, { "chorusDepth", 0.95 }, { "chorusMix", 0.9 }, { "modShape", Triangle }, { "modChance", 0.3 }, { "reverbType", Hall }, { "reverbSize", 0.85 }, { "reverbMix", 0.38 }, { "preampLevel", 1.43 }, { "masterGain", 1.10 } });
            b.add("Half Bell, Half String", "Pads", "Turn Morph while it rings", {
                { "hardness", 0.35 }, { "strikeClick", 0.05 }, { "morphTo", Plate }, { "morph", 0.45 }, { "decayTime", 9.0 }, { "brightness", 0.5 }, { "damperRelease", 0.85 }, { "beatingBloom", 0.65 },
                { "chorusTremoloMode", Chorus }, { "chorusRate", 0.35 }, { "chorusDepth", 0.4 }, { "chorusMix", 0.4 }, { "reverbType", Hall }, { "reverbSize", 0.85 }, { "reverbMix", 0.36 }, { "preampLevel", 1.16 }, { "masterGain", 1.10 } });
            b.add("Random Stairs", "Pads", "Every step of the flanger lands somewhere else", {
                { "exciterType", Bow }, { "bowSpeed", 0.4 }, { "bowForce", 0.4 }, { "rosinGrit", 0.15 }, { "contactPos", 0.15 }, { "decayTime", 5.0 }, { "brightness", 0.65 }, { "damperRelease", 0.7 },
                { "chorusTremoloMode", Flanger }, { "chorusRate", 2.5 }, { "chorusDepth", 0.7 }, { "chorusMix", 0.6 }, { "modShape", Steps }, { "reverbType", Hall }, { "reverbSize", 0.8 }, { "reverbMix", 0.3 }, { "masterGain", 0.77 } });
        }

        void addMallets(Bank& b)
        {
            b.add("Rosewood Rolls", "Mallets", "A marimba that rolls while the key is held", {
                { "hardness", 0.38 }, { "resonatorType", Bar }, { "contactPos", 0.45 }, { "rollRate", 11.5 }, { "decayTime", 1.4 }, { "brightness", 0.45 }, { "materialBalance", 0.3 }, { "bodyType", Tube }, { "bodyMix", 0.7 }, { "reverbMix", 0.2 }, { "masterGain", 0.64 } });
            b.add("Marimba, Hard Sticks", "Mallets", "The wood of the stick is heard before the bar", {
                { "hardness", 0.95 }, { "strikeClick", 0.5 }, { "resonatorType", Bar }, { "contactPos", 0.42 }, { "decayTime", 1.2 }, { "brightness", 0.65 }, { "materialBalance", 0.3 }, { "bodyType", Tube }, { "bodyMix", 0.6 }, { "reverbMix", 0.15 }, { "preampLevel", 1.47 }, { "masterGain", 1.10 } });
            b.add("Vibraphone, Motor On", "Mallets", "Metal bars over turning fans", {
                { "hardness", 0.48 }, { "resonatorType", Bar }, { "contactPos", 0.4 }, { "decayTime", 7.0 }, { "brightness", 0.5 }, { "damperRelease", 0.4 }, { "materialBalance", 0.85 }, { "bodyType", Tube }, { "bodyMix", 0.55 },
                { "chorusTremoloMode", Tremolo }, { "chorusRate", 5.2 }, { "chorusDepth", 0.55 }, { "chorusMix", 0.7 }, { "reverbType", PlateVerb }, { "reverbMix", 0.2 }, { "preampLevel", 1.49 }, { "masterGain", 1.10 } });
            b.add("Pan on the Beach", "Mallets", "A tenor steel pan in the open air", {
                { "hardness", 0.55 }, { "resonatorType", Pan }, { "contactPos", 0.35 }, { "decayTime", 2.8 }, { "brightness", 0.6 }, { "damperRelease", 0.4 }, { "bodyType", Barrel }, { "bodyMix", 0.55 }, { "reverbMix", 0.16 }, { "preampLevel", 1.89 }, { "masterGain", 1.10 } });
            b.add("Gamelan at Dusk", "Mallets", "Bronze plates in pairs that beat against each other", {
                { "hardness", 0.62 }, { "resonatorType", Bar }, { "morphTo", Plate }, { "morph", 0.35 }, { "contactPos", 0.3 }, { "decayTime", 5.0 }, { "brightness", 0.6 }, { "beatingBloom", 0.9 }, { "damperRelease", 0.5 }, { "materialBalance", 0.75 }, { "bodyType", Barrel }, { "bodyMix", 0.4 },
                { "reverbType", Hall }, { "reverbSize", 0.7 }, { "reverbMix", 0.26 }, { "preampLevel", 1.83 }, { "masterGain", 1.10 } });
            b.add("Music Box, Failing Spring", "Mallets", "Runs a little faster, a little slower, never the same", {
                { "exciterType", Pluck }, { "hardness", 0.8 }, { "resonatorType", Tine }, { "contactPos", 0.7 }, { "decayTime", 3.0 }, { "brightness", 0.7 }, { "materialBalance", 0.8 }, { "bodyType", Harp }, { "bodySize", 0.55 }, { "bodyMix", 0.5 },
                { "chorusTremoloMode", WowFlutter }, { "chorusRate", 2.0 }, { "chorusDepth", 0.4 }, { "flutterDepth", 0.1 }, { "flutterRate", 7 }, { "modShape", Wander }, { "modChance", 0.6 }, { "chorusMix", 1.0 }, { "reverbType", PlateVerb }, { "reverbMix", 0.2 }, { "masterGain", 0.40 } });
            b.add("Bottles and Diodes", "Mallets", "Glass, clipped", {
                { "hardness", 0.8 }, { "resonatorType", Bar }, { "morphTo", Pan }, { "morph", 0.6 }, { "contactPos", 0.35 }, { "decayTime", 2.0 }, { "brightness", 0.65 }, { "preampMode", Diodes }, { "preampDrive", 0.5 }, { "preampTone", 0.5 },
                { "chorusTremoloMode", Echo }, { "delaySync", N16D }, { "chorusDepth", 0.4 }, { "chorusMix", 0.35 }, { "modChance", 0.2 }, { "reverbMix", 0.14 }, { "masterGain", 0.68 } });
        }

        void addDrums(Bank& b)
        {
            b.add("Low Tom Skin", "Drums", "A deep drum with a falling pitch", {
                { "hardness", 0.45 }, { "resonatorType", Membrane }, { "contactPos", 0.3 }, { "decayTime", 1.6 }, { "brightness", 0.45 }, { "pitchDropAmount", 4.0 }, { "pitchDropDecay", 90 }, { "bodyType", Drum }, { "bodySize", 1.4 }, { "bodyMix", 0.7 },
                { "preampMode", Transformer }, { "preampDrive", 0.4 }, { "reverbMix", 0.12 }, { "preampLevel", 1.21 }, { "masterGain", 1.10 } });
            b.add("Kick through Iron", "Drums", "Play it low: hard beater, saturated transformer", {
                { "hardness", 0.9 }, { "strikeClick", 0.6 }, { "resonatorType", Membrane }, { "contactPos", 0.45 }, { "decayTime", 0.7 }, { "brightness", 0.4 }, { "damperRelease", 0.8 }, { "pitchDropAmount", 11.0 }, { "pitchDropDecay", 42 }, { "bodyType", Drum }, { "bodySize", 1.7 }, { "bodyMix", 0.65 },
                { "preampMode", Transformer }, { "preampDrive", 0.7 }, { "reverbMix", 0.03 }, { "polyphony", 2 }, { "preampLevel", 1.18 }, { "masterGain", 1.10 } });
            b.add("Hand Drum", "Drums", "Fingers near the rim, palms further in", {
                { "hardness", 0.35 }, { "strikeClick", 0.4 }, { "resonatorType", Membrane }, { "contactPos", 0.18 }, { "decayTime", 0.9 }, { "brightness", 0.6 }, { "pitchDropAmount", 1.5 }, { "pitchDropDecay", 70 }, { "bodyType", Drum }, { "bodySize", 0.9 }, { "bodyMix", 0.6 }, { "reverbMix", 0.14 }, { "preampLevel", 2.00 }, { "masterGain", 1.50 } });
            b.add("Timpani Roll", "Drums", "Hold a key and it swells", {
                { "hardness", 0.22 }, { "resonatorType", Membrane }, { "contactPos", 0.22 }, { "rollRate", 14.0 }, { "decayTime", 3.5 }, { "brightness", 0.35 }, { "damperRelease", 0.6 }, { "pitchDropAmount", 0.4 }, { "bodyType", Drum }, { "bodySize", 2.0 }, { "bodyMix", 0.6 },
                { "reverbType", Hall }, { "reverbSize", 0.7 }, { "reverbMix", 0.26 }, { "preampLevel", 1.43 }, { "masterGain", 1.10 } });
            b.add("Brushes", "Drums", "A handful of wires over a small drum", {
                { "exciterType", Noise }, { "hardness", 0.7 }, { "particleDensity", 0.75 }, { "particleScatter", 60 }, { "resonatorType", Membrane }, { "decayTime", 0.5 }, { "brightness", 0.75 }, { "bodyType", Drum }, { "bodySize", 0.8 }, { "bodyMix", 0.55 }, { "reverbMix", 0.14 }, { "preampLevel", 2.00 }, { "masterGain", 1.50 } });
            b.add("Scrap Metal", "Drums", "A bent plate with a bolt still in it", {
                { "hardness", 0.95 }, { "strikeClick", 0.6 }, { "resonatorType", Plate }, { "contactPos", 0.2 }, { "decayTime", 1.5 }, { "brightness", 0.75 }, { "prepObject", Bolt }, { "prepAmount", 0.9 }, { "prepPos", 0.3 }, { "bodyType", Barrel }, { "bodyMix", 0.5 },
                { "preampMode", Diodes }, { "preampDrive", 0.35 }, { "reverbMix", 0.16 }, { "masterGain", 0.71 } });
            b.add("Dub Rim", "Drums", "A click, a spring and an echo that drifts", {
                { "hardness", 1.0 }, { "strikeClick", 0.8 }, { "resonatorType", Bar }, { "contactPos", 0.1 }, { "decayTime", 0.25 }, { "brightness", 0.7 }, { "materialBalance", 0.2 }, { "preampMode", Germanium }, { "preampDrive", 0.35 },
                { "chorusTremoloMode", Echo }, { "delaySync", N8D }, { "chorusDepth", 0.75 }, { "chorusMix", 0.5 }, { "modChance", 0.5 }, { "reverbType", Spring }, { "reverbSize", 0.7 }, { "reverbDamp", 0.15 }, { "reverbMix", 0.4 }, { "preampLevel", 2.00 }, { "masterGain", 1.50 } });
        }

        void addEffects(Bank& b)
        {
            b.add("Kicked Spring Tank", "Textures", "What happens when somebody drops the amplifier", {
                { "hardness", 1.0 }, { "resonatorType", Plate }, { "decayTime", 0.3 }, { "brightness", 0.7 }, { "reverbType", Spring }, { "reverbSize", 0.95 }, { "reverbDamp", 0.05 }, { "reverbMix", 0.95 }, { "preampMode", Console }, { "preampDrive", 0.3 }, { "preampLevel", 2.00 }, { "masterGain", 1.50 } });
            b.add("Rain on Tin", "Textures", "Hold low keys for a downpour", {
                { "exciterType", Noise }, { "hardness", 0.8 }, { "particleDensity", 0.18 }, { "particleScatter", 150 }, { "resonatorType", Pan }, { "decayTime", 0.6 }, { "rollRate", 7 }, { "brightness", 0.7 }, { "damperRelease", 0.7 }, { "bodyType", Barrel }, { "bodyMix", 0.4 },
                { "chorusTremoloMode", Echo }, { "chorusRate", 2.1 }, { "chorusDepth", 0.6 }, { "chorusMix", 0.4 }, { "modChance", 0.7 }, { "reverbType", Hall }, { "reverbMix", 0.3 }, { "preampLevel", 2.00 }, { "masterGain", 1.50 } });
            b.add("Cassette Left in the Sun", "Textures", "Wow, flutter and chance, all of it", {
                { "hardness", 0.4 }, { "resonatorType", Reed }, { "decayTime", 6.0 }, { "brightness", 0.5 }, { "damperRelease", 0.6 }, { "preampMode", Tape }, { "preampDrive", 0.75 }, { "preampTone", 0.3 },
                { "chorusTremoloMode", WowFlutter }, { "chorusRate", 1.0 }, { "chorusDepth", 0.95 }, { "flutterDepth", 0.55 }, { "flutterRate", 24 }, { "modShape", Wander }, { "modChance", 1.0 }, { "chorusMix", 1.0 }, { "reverbMix", 0.2 }, { "masterGain", 0.95 } });
            b.add("Clockwork Ghosts", "Textures", "Screws, steps and an echo in triplets", {
                { "exciterType", Pluck }, { "hardness", 0.7 }, { "contactPos", 0.3 }, { "decayTime", 5.0 }, { "brightness", 0.6 }, { "damperRelease", 0.7 }, { "prepObject", Screw }, { "prepAmount", 0.95 }, { "prepPos", 0.33 },
                { "chorusTremoloMode", Echo }, { "delaySync", N8T }, { "chorusDepth", 0.8 }, { "chorusMix", 0.5 }, { "modChance", 0.85 }, { "reverbType", Hall }, { "reverbSize", 0.8 }, { "reverbMix", 0.3 }, { "preampLevel", 1.51 }, { "masterGain", 1.10 } });
            b.add("Chopped Drone", "Textures", "A pulse cuts a bowed gong into slices", {
                { "exciterType", Bow }, { "bowSpeed", 0.6 }, { "bowForce", 0.6 }, { "rosinGrit", 0.4 }, { "resonatorType", Plate }, { "contactPos", 0.2 }, { "decayTime", 6.0 }, { "brightness", 0.55 }, { "damperRelease", 0.7 }, { "preampMode", Diodes }, { "preampDrive", 0.3 },
                { "chorusTremoloMode", Tremolo }, { "chorusRate", 6.0 }, { "chorusDepth", 0.95 }, { "chorusMix", 1.0 }, { "modShape", Pulse }, { "modChance", 0.25 }, { "reverbType", Hall }, { "reverbMix", 0.28 }, { "masterGain", 0.48 } });
            b.add("Siren Song", "Textures", "A ramp drags the string upwards again and again", {
                { "exciterType", Bow }, { "bowSpeed", 0.7 }, { "bowForce", 0.5 }, { "decayTime", 3.0 }, { "brightness", 0.6 }, { "damperRelease", 0.6 }, { "preampMode", Germanium }, { "preampDrive", 0.5 },
                { "chorusTremoloMode", Phaser }, { "chorusRate", 0.9 }, { "chorusDepth", 1.0 }, { "chorusMix", 1.0 }, { "modShape", Ramp }, { "modChance", 0.2 }, { "reverbType", Spring }, { "reverbSize", 0.8 }, { "reverbMix", 0.3 }, { "masterGain", 0.42 } });
        }
    }

    void addNewPresets(std::vector<Preset>& list)
    {
        Bank bank { list };
        addKeys(bank);
        addBass(bank);
        addPlucks(bank);
        addStrings(bank);
        addPads(bank);
        addMallets(bank);
        addDrums(bank);
        addEffects(bank);
    }
}

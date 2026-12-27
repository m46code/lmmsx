#include "MidiSketch.h"

#include <cassert>
#include <iostream>
#include <vector>

using namespace lmms::midisketch;

int main()
{
	int passed = 0;

	// 1. Scale snapping & pitch membership
	assert(isPitchInScale(48, 0, ScaleType::Major));   // C in C major
	assert(!isPitchInScale(49, 0, ScaleType::Major));  // C# not in C major
	assert(isPitchInScale(snapKeyToScale(49, 0, ScaleType::Major), 0, ScaleType::Major));
	assert(isPitchInScale(snapKeyToScale(54, 9, ScaleType::NaturalMinor), 9, ScaleType::NaturalMinor));
	++passed;

	// 2. Chord building & voice leading
	auto triad = buildChord(0, 9, ScaleType::NaturalMinor, 4, ChordType::Triad); // A minor triad
	assert(triad.size() == 3);
	auto seventh = buildChord(0, 0, ScaleType::Major, 4, ChordType::Seventh);
	assert(seventh.size() == 4);
	auto power = buildChord(0, 2, ScaleType::NaturalMinor, 3, ChordType::Power);
	assert(power.size() == 3);
	auto vl = applyVoiceLeading(triad, buildChord(4, 9, ScaleType::NaturalMinor, 5, ChordType::Triad));
	assert(vl.size() == 3);
	++passed;

	// 3. Chord progression generator (with strum & voice leading)
	ChordProgressionParams cp;
	cp.rootPitchClass = 9; // A
	cp.scale = ScaleType::NaturalMinor;
	cp.preset = ProgressionPreset::DarkTrap;
	cp.chordType = ChordType::Triad;
	cp.bars = 4;
	cp.octave = 4;
	cp.voiceLeading = true;
	cp.strumTicks = 4;
	cp.velocity = 100;
	auto chords = generateChordProgression(cp, kDefaultTicksPerBar);
	assert(chords.size() == 12); // 4 bars * 3 notes
	assert(chords[0].pos == 0);
	assert(chords[1].pos == 4);
	assert(chords[2].pos == 8);
	for (const auto& n : chords)
	{
		assert(n.key >= kMinMidiKey && n.key <= kMaxMidiKey);
		assert(isPitchInScale(n.key, cp.rootPitchClass, cp.scale));
		assert(n.volume >= kMinLmmsVolume && n.volume <= kMaxLmmsVolume);
	}
	++passed;

	// 4. Melody, Bassline, Arp determinism & scale lock
	MelodySketchParams mp;
	mp.rootPitchClass = 9;
	mp.scale = ScaleType::NaturalMinor;
	mp.bars = 4;
	mp.octave = 5;
	mp.density = 0.75f;
	mp.syncopation = 0.4f;
	mp.seed = 2026u;

	for (auto mode : {SketchMode::Melody, SketchMode::Bassline, SketchMode::Arp, SketchMode::CounterMelody})
	{
		mp.mode = mode;
		auto a = generateMelodySketch(mp, chords, kDefaultTicksPerBar);
		auto b = generateMelodySketch(mp, chords, kDefaultTicksPerBar);
		assert(!a.empty());
		assert(a.size() == b.size());
		for (std::size_t i = 0; i < a.size(); ++i)
		{
			assert(a[i].pos == b[i].pos);
			assert(a[i].key == b[i].key);
			assert(a[i].length == b[i].length);
			assert(isPitchInScale(a[i].key, mp.rootPitchClass, mp.scale));
		}
	}
	++passed;

	// 5. Humanize
	auto hum = chords;
	HumanizeParams hp;
	hp.timingJitterTicks = 4;
	hp.velocityJitter = 15;
	hp.seed = 99u;
	humanizeNotes(hum, hp);
	assert(hum.size() == chords.size());
	bool changed = false;
	for (std::size_t i = 0; i < hum.size(); ++i)
	{
		assert(hum[i].pos >= 0);
		assert(hum[i].volume >= kMinLmmsVolume && hum[i].volume <= kMaxLmmsVolume);
		if (hum[i].pos != chords[i].pos || hum[i].volume != chords[i].volume)
		{
			changed = true;
		}
	}
	assert(changed);
	++passed;

	// 6. Chop / Roll (1/16 and 1/32)
	std::vector<SketchNote> oneBar{{0, 192, 60, 100, 0}};
	auto chopped16 = chopNotes(oneBar, ChopDivision::Sixteenth, 192);
	assert(chopped16.size() == 16);
	assert(chopped16[0].length == 12);
	auto chopped32 = chopNotes(oneBar, ChopDivision::ThirtySecond, 192);
	assert(chopped32.size() == 32);
	assert(chopped32[0].length == 6);
	++passed;

	// 7. Invert in scale
	std::vector<SketchNote> inv{{0, 24, 64, 100, 0}, {24, 24, 60, 100, 0}};
	invertNotes(inv, 60, 0, ScaleType::Major);
	assert(isPitchInScale(inv[0].key, 0, ScaleType::Major));
	assert(inv[0].key < 60);
	assert(inv[1].key == 60);
	++passed;

	// 8. Retrograde / Reverse
	std::vector<SketchNote> ret{{0, 24, 60, 100, 0}, {24, 48, 67, 100, 0}};
	retrogradeNotes(ret);
	assert(ret[0].pos == 0 && ret[0].length == 48 && ret[0].key == 67);
	assert(ret[1].pos == 48 && ret[1].length == 24 && ret[1].key == 60);
	++passed;

	// 9. Legato
	std::vector<SketchNote> leg{{0, 12, 60, 100, 0}, {48, 12, 62, 100, 0}};
	legatoNotes(leg, 96);
	assert(leg[0].length == 48);
	assert(leg[1].length == 48);
	++passed;

	// 10. Randomize velocity & octave bounce
	randomizeVelocity(leg, 70, 130, 123u);
	for (const auto& n : leg)
	{
		assert(n.volume >= 70 && n.volume <= 130);
	}
	octaveBounce(leg, 1.0f, 1, 123u);
	assert(leg[0].key == 72 && leg[1].key == 74);
	++passed;

	std::cout << "ALL " << passed << "/10 MIDISketch C++17 unit test groups PASSED!\n";
	return 0;
}

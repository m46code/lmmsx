/*
 * MidiSketch.h - pure C++17 composition and MIDI sketching engine for Piano Roll
 *
 * Copyright (c) 2026 LMMS MIDISketch Contributors
 *
 * This file is part of LMMS - https://lmms.io
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public
 * License along with this program (see COPYING); if not, write to the
 * Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301 USA.
 *
 */

#ifndef LMMS_MIDISKETCH_H
#define LMMS_MIDISKETCH_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <cstddef>
#include <cstdint>
#include <vector>

#if !defined(MIDISKETCH_STANDALONE) && defined(__has_include)
#if __has_include("lmms_export.h")
#include "lmms_export.h"
#define MIDISKETCH_API LMMS_EXPORT
#else
#define MIDISKETCH_API
#endif
#else
#define MIDISKETCH_API
#endif

namespace lmms::midisketch
{

constexpr int kDefaultTicksPerBar = 192;
constexpr int kMinMidiKey = 0;
constexpr int kMaxMidiKey = 127;
constexpr int kMinLmmsVolume = 0;
constexpr int kMaxLmmsVolume = 200;
constexpr int kDefaultLmmsVolume = 100;

struct SketchNote
{
	int pos = 0;
	int length = 12;
	int key = 60;
	int volume = kDefaultLmmsVolume;
	int panning = 0;
};

enum class ScaleType
{
	Major = 0,
	NaturalMinor,
	HarmonicMinor,
	MelodicMinor,
	Dorian,
	Phrygian,
	Lydian,
	Mixolydian,
	MinorPentatonic,
	MajorPentatonic,
	Blues,
	Chromatic
};

enum class ChordType
{
	Triad = 0,
	Seventh,
	Sus2,
	Sus4,
	Power,
	Add9
};

enum class ProgressionPreset
{
	Pop = 0,           // I - V - vi - IV
	DarkTrap,          // i - VI - VII - i
	ClassicMinor,      // i - iv - v - i
	NeoSoul,           // ii - V - I - vi
	Sad,               // i - VI - III - VII
	Epic,              // vi - IV - I - V
	PhrygianDark,      // i - II - i - VII
	DorianGroove       // i - IV - i - IV
};

enum class SketchMode
{
	Melody = 0,
	Bassline,
	Arp,
	CounterMelody
};

enum class ApplyMode
{
	Append = 0,
	ReplaceClip,
	ReplaceSelection
};

enum class ChopDivision
{
	Eighth = 0,
	Sixteenth,
	ThirtySecond,
	EighthTriplet,
	SixteenthTriplet
};

struct ChordProgressionParams
{
	int rootPitchClass = 0; // 0 = C ... 11 = B
	ScaleType scale = ScaleType::NaturalMinor;
	ProgressionPreset preset = ProgressionPreset::DarkTrap;
	ChordType chordType = ChordType::Triad;
	int bars = 4;
	int octave = 4;
	bool voiceLeading = true;
	int strumTicks = 0;
	int velocity = kDefaultLmmsVolume;
	uint32_t seed = 1337u;
};

struct MelodySketchParams
{
	int rootPitchClass = 0;
	ScaleType scale = ScaleType::NaturalMinor;
	SketchMode mode = SketchMode::Melody;
	int bars = 4;
	int octave = 5;
	float density = 0.65f;
	float syncopation = 0.35f;
	int leapRange = 7;
	int noteLengthTicks = 24;
	int velocity = kDefaultLmmsVolume;
	uint32_t seed = 42u;
};

struct HumanizeParams
{
	int timingJitterTicks = 4;
	int velocityJitter = 16;
	uint32_t seed = 777u;
};

// Scale & music-theory helpers
MIDISKETCH_API const std::vector<int>& scaleIntervals(ScaleType scale);
MIDISKETCH_API const std::vector<int>& progressionDegrees(ProgressionPreset preset);
MIDISKETCH_API const char* scaleName(ScaleType scale);
MIDISKETCH_API const char* chordTypeName(ChordType type);
MIDISKETCH_API const char* progressionPresetName(ProgressionPreset preset);

MIDISKETCH_API int clampMidiKey(int key);
MIDISKETCH_API int clampVolume(int vol);
MIDISKETCH_API bool isPitchInScale(int midiKey, int rootPitchClass, ScaleType scale);
MIDISKETCH_API int snapKeyToScale(int midiKey, int rootPitchClass, ScaleType scale);
MIDISKETCH_API int degreeToPitch(int degree, int rootPitchClass, ScaleType scale, int octave);
MIDISKETCH_API std::vector<int> buildChord(int degree, int rootPitchClass, ScaleType scale, int octave, ChordType type);
MIDISKETCH_API std::vector<int> applyVoiceLeading(const std::vector<int>& prevChord, std::vector<int> currentChord);

// Generators
MIDISKETCH_API std::vector<SketchNote> generateChordProgression(const ChordProgressionParams& params,
	int ticksPerBar = kDefaultTicksPerBar);

MIDISKETCH_API std::vector<SketchNote> generateMelodySketch(const MelodySketchParams& params,
	const std::vector<SketchNote>& guideChords = {},
	int ticksPerBar = kDefaultTicksPerBar);

// Undo-friendly MIDI polish / transformation tools
MIDISKETCH_API void humanizeNotes(std::vector<SketchNote>& notes, const HumanizeParams& params);
MIDISKETCH_API std::vector<SketchNote> chopNotes(const std::vector<SketchNote>& notes, ChopDivision div,
	int ticksPerBar = kDefaultTicksPerBar);
MIDISKETCH_API void invertNotes(std::vector<SketchNote>& notes, int anchorKey, int rootPitchClass, ScaleType scale);
MIDISKETCH_API void retrogradeNotes(std::vector<SketchNote>& notes);
MIDISKETCH_API void legatoNotes(std::vector<SketchNote>& notes, int clipEndTick = -1);
MIDISKETCH_API void randomizeVelocity(std::vector<SketchNote>& notes, int minVol, int maxVol, uint32_t seed);
MIDISKETCH_API void octaveBounce(std::vector<SketchNote>& notes, float probability, int deltaOctaves, uint32_t seed);

} // namespace lmms::midisketch

#endif // LMMS_MIDISKETCH_H

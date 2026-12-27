/*
 * MidiSketch.cpp - implementation of pure C++17 MIDISketch engine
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

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include "MidiSketch.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <random>

namespace lmms::midisketch
{

namespace
{

int positiveMod(int value, int mod)
{
	int r = value % mod;
	return (r < 0) ? (r + mod) : r;
}

int divisionTicks(ChopDivision div, int ticksPerBar)
{
	switch (div)
	{
	case ChopDivision::Eighth: return std::max(1, ticksPerBar / 8);
	case ChopDivision::Sixteenth: return std::max(1, ticksPerBar / 16);
	case ChopDivision::ThirtySecond: return std::max(1, ticksPerBar / 32);
	case ChopDivision::EighthTriplet: return std::max(1, ticksPerBar / 12);
	case ChopDivision::SixteenthTriplet: return std::max(1, ticksPerBar / 24);
	}
	return std::max(1, ticksPerBar / 16);
}

std::vector<int> extractActiveChordPitchesAt(const std::vector<SketchNote>& guideChords, int tick)
{
	std::vector<int> pitches;
	for (const auto& n : guideChords)
	{
		if (n.pos <= tick && tick < n.pos + n.length)
		{
			pitches.push_back(n.key);
		}
	}
	std::sort(pitches.begin(), pitches.end());
	pitches.erase(std::unique(pitches.begin(), pitches.end()), pitches.end());
	return pitches;
}

} // namespace

const std::vector<int>& scaleIntervals(ScaleType scale)
{
	static const std::vector<int> kMajor{0, 2, 4, 5, 7, 9, 11};
	static const std::vector<int> kNaturalMinor{0, 2, 3, 5, 7, 8, 10};
	static const std::vector<int> kHarmonicMinor{0, 2, 3, 5, 7, 8, 11};
	static const std::vector<int> kMelodicMinor{0, 2, 3, 5, 7, 9, 11};
	static const std::vector<int> kDorian{0, 2, 3, 5, 7, 9, 10};
	static const std::vector<int> kPhrygian{0, 1, 3, 5, 7, 8, 10};
	static const std::vector<int> kLydian{0, 2, 4, 6, 7, 9, 11};
	static const std::vector<int> kMixolydian{0, 2, 4, 5, 7, 9, 10};
	static const std::vector<int> kMinorPentatonic{0, 3, 5, 7, 10};
	static const std::vector<int> kMajorPentatonic{0, 2, 4, 7, 9};
	static const std::vector<int> kBlues{0, 3, 5, 6, 7, 10};
	static const std::vector<int> kChromatic{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};

	switch (scale)
	{
	case ScaleType::Major: return kMajor;
	case ScaleType::NaturalMinor: return kNaturalMinor;
	case ScaleType::HarmonicMinor: return kHarmonicMinor;
	case ScaleType::MelodicMinor: return kMelodicMinor;
	case ScaleType::Dorian: return kDorian;
	case ScaleType::Phrygian: return kPhrygian;
	case ScaleType::Lydian: return kLydian;
	case ScaleType::Mixolydian: return kMixolydian;
	case ScaleType::MinorPentatonic: return kMinorPentatonic;
	case ScaleType::MajorPentatonic: return kMajorPentatonic;
	case ScaleType::Blues: return kBlues;
	case ScaleType::Chromatic: return kChromatic;
	}
	return kNaturalMinor;
}

const std::vector<int>& progressionDegrees(ProgressionPreset preset)
{
	// 0-based scale degrees
	static const std::vector<int> kPop{0, 4, 5, 3};          // I - V - vi - IV
	static const std::vector<int> kDarkTrap{0, 5, 6, 0};     // i - VI - VII - i
	static const std::vector<int> kClassicMinor{0, 3, 4, 0}; // i - iv - v - i
	static const std::vector<int> kNeoSoul{1, 4, 0, 5};      // ii - V - I - vi
	static const std::vector<int> kSad{0, 5, 2, 6};          // i - VI - III - VII
	static const std::vector<int> kEpic{5, 3, 0, 4};         // vi - IV - I - V
	static const std::vector<int> kPhrygianDark{0, 1, 0, 6}; // i - II - i - VII
	static const std::vector<int> kDorianGroove{0, 3, 0, 3}; // i - IV - i - IV

	switch (preset)
	{
	case ProgressionPreset::Pop: return kPop;
	case ProgressionPreset::DarkTrap: return kDarkTrap;
	case ProgressionPreset::ClassicMinor: return kClassicMinor;
	case ProgressionPreset::NeoSoul: return kNeoSoul;
	case ProgressionPreset::Sad: return kSad;
	case ProgressionPreset::Epic: return kEpic;
	case ProgressionPreset::PhrygianDark: return kPhrygianDark;
	case ProgressionPreset::DorianGroove: return kDorianGroove;
	}
	return kDarkTrap;
}

const char* scaleName(ScaleType scale)
{
	switch (scale)
	{
	case ScaleType::Major: return "Major";
	case ScaleType::NaturalMinor: return "Natural Minor";
	case ScaleType::HarmonicMinor: return "Harmonic Minor";
	case ScaleType::MelodicMinor: return "Melodic Minor";
	case ScaleType::Dorian: return "Dorian";
	case ScaleType::Phrygian: return "Phrygian";
	case ScaleType::Lydian: return "Lydian";
	case ScaleType::Mixolydian: return "Mixolydian";
	case ScaleType::MinorPentatonic: return "Minor Pentatonic";
	case ScaleType::MajorPentatonic: return "Major Pentatonic";
	case ScaleType::Blues: return "Blues";
	case ScaleType::Chromatic: return "Chromatic";
	}
	return "Natural Minor";
}

const char* chordTypeName(ChordType type)
{
	switch (type)
	{
	case ChordType::Triad: return "Triad";
	case ChordType::Seventh: return "7th";
	case ChordType::Sus2: return "Sus2";
	case ChordType::Sus4: return "Sus4";
	case ChordType::Power: return "Power (5th)";
	case ChordType::Add9: return "Add9";
	}
	return "Triad";
}

const char* progressionPresetName(ProgressionPreset preset)
{
	switch (preset)
	{
	case ProgressionPreset::Pop: return "Pop (I-V-vi-IV)";
	case ProgressionPreset::DarkTrap: return "Dark Trap (i-VI-VII-i)";
	case ProgressionPreset::ClassicMinor: return "Classic Minor (i-iv-v-i)";
	case ProgressionPreset::NeoSoul: return "Neo-Soul (ii7-V7-Imaj7-vi)";
	case ProgressionPreset::Sad: return "Sad (i-VI-III-VII)";
	case ProgressionPreset::Epic: return "Epic (vi-IV-I-V)";
	case ProgressionPreset::PhrygianDark: return "Phrygian Dark (i-II-i-VII)";
	case ProgressionPreset::DorianGroove: return "Dorian Groove (i-IV-i-IV)";
	}
	return "Dark Trap (i-VI-VII-i)";
}

int clampMidiKey(int key)
{
	return std::clamp(key, kMinMidiKey, kMaxMidiKey);
}

int clampVolume(int vol)
{
	return std::clamp(vol, kMinLmmsVolume, kMaxLmmsVolume);
}

bool isPitchInScale(int midiKey, int rootPitchClass, ScaleType scale)
{
	const int root = positiveMod(rootPitchClass, 12);
	const int pc = positiveMod(midiKey - root, 12);
	const auto& intervals = scaleIntervals(scale);
	return std::find(intervals.begin(), intervals.end(), pc) != intervals.end();
}

int snapKeyToScale(int midiKey, int rootPitchClass, ScaleType scale)
{
	midiKey = clampMidiKey(midiKey);
	if (isPitchInScale(midiKey, rootPitchClass, scale))
	{
		return midiKey;
	}
	for (int offset = 1; offset <= 6; ++offset)
	{
		if (midiKey - offset >= kMinMidiKey && isPitchInScale(midiKey - offset, rootPitchClass, scale))
		{
			return midiKey - offset;
		}
		if (midiKey + offset <= kMaxMidiKey && isPitchInScale(midiKey + offset, rootPitchClass, scale))
		{
			return midiKey + offset;
		}
	}
	return midiKey;
}

int degreeToPitch(int degree, int rootPitchClass, ScaleType scale, int octave)
{
	const auto& intervals = scaleIntervals(scale);
	const int n = static_cast<int>(intervals.size());
	const int wrappedDegree = positiveMod(degree, n);
	const int octaveShift = (degree >= 0) ? (degree / n) : ((degree - n + 1) / n);
	const int root = positiveMod(rootPitchClass, 12);
	// LMMS note numbering: Octave_4 + C == 4 * 12 + 0 = 48 (or MIDI C4=60 depending on convention;
	// here octave=4 -> 4*12 + root = 48 matches LMMS Note::operator+(Octave, Key)).
	const int key = (octave + octaveShift) * 12 + root + intervals[static_cast<std::size_t>(wrappedDegree)];
	return clampMidiKey(key);
}

std::vector<int> buildChord(int degree, int rootPitchClass, ScaleType scale, int octave, ChordType type)
{
	std::vector<int> offsets;
	switch (type)
	{
	case ChordType::Triad: offsets = {0, 2, 4}; break;
	case ChordType::Seventh: offsets = {0, 2, 4, 6}; break;
	case ChordType::Sus2: offsets = {0, 1, 4}; break;
	case ChordType::Sus4: offsets = {0, 3, 4}; break;
	case ChordType::Power: offsets = {0, 4, 7}; break;
	case ChordType::Add9: offsets = {0, 2, 4, 8}; break;
	}

	std::vector<int> chord;
	chord.reserve(offsets.size());
	for (int off : offsets)
	{
		chord.push_back(degreeToPitch(degree + off, rootPitchClass, scale, octave));
	}
	std::sort(chord.begin(), chord.end());
	chord.erase(std::unique(chord.begin(), chord.end()), chord.end());
	return chord;
}

std::vector<int> applyVoiceLeading(const std::vector<int>& prevChord, std::vector<int> currentChord)
{
	if (prevChord.empty() || currentChord.empty())
	{
		return currentChord;
	}

	double prevCenter = 0.0;
	for (int p : prevChord)
	{
		prevCenter += static_cast<double>(p);
	}
	prevCenter /= static_cast<double>(prevChord.size());

	// Shift each chord tone by octaves to minimize distance to previous chord center
	for (int& p : currentChord)
	{
		int best = p;
		double bestDist = std::abs(static_cast<double>(p) - prevCenter);
		for (int shift : {-24, -12, 12, 24})
		{
			const int cand = p + shift;
			if (cand < kMinMidiKey || cand > kMaxMidiKey)
			{
				continue;
			}
			const double d = std::abs(static_cast<double>(cand) - prevCenter);
			if (d < bestDist)
			{
				bestDist = d;
				best = cand;
			}
		}
		p = best;
	}

	std::sort(currentChord.begin(), currentChord.end());
	return currentChord;
}

std::vector<SketchNote> generateChordProgression(const ChordProgressionParams& params, int ticksPerBar)
{
	ticksPerBar = std::max(16, ticksPerBar);
	const int bars = std::clamp(params.bars, 1, 16);
	const auto& degrees = progressionDegrees(params.preset);
	const int baseVol = clampVolume(params.velocity);

	std::vector<SketchNote> out;
	std::vector<int> prevChord;
	const int strum = std::max(0, params.strumTicks);

	for (int bar = 0; bar < bars; ++bar)
	{
		const int degree = degrees[static_cast<std::size_t>(bar % static_cast<int>(degrees.size()))];
		std::vector<int> chord = buildChord(degree, params.rootPitchClass, params.scale, params.octave, params.chordType);
		if (params.voiceLeading && !prevChord.empty())
		{
			chord = applyVoiceLeading(prevChord, chord);
		}
		prevChord = chord;

		const int barStart = bar * ticksPerBar;
		for (std::size_t i = 0; i < chord.size(); ++i)
		{
			const int noteStart = barStart + static_cast<int>(i) * strum;
			const int noteLen = std::max(6, ticksPerBar - static_cast<int>(i) * strum);
			const int velAccent = (i == 0) ? std::min(kMaxLmmsVolume, baseVol + 6) : baseVol;
			out.push_back(SketchNote{noteStart, noteLen, chord[i], velAccent, 0});
		}
	}

	return out;
}

std::vector<SketchNote> generateMelodySketch(const MelodySketchParams& params,
	const std::vector<SketchNote>& guideChords,
	int ticksPerBar)
{
	ticksPerBar = std::max(16, ticksPerBar);
	const int bars = std::clamp(params.bars, 1, 16);
	const int totalTicks = bars * ticksPerBar;
	const float density = std::clamp(params.density, 0.05f, 1.0f);
	const float syncopation = std::clamp(params.syncopation, 0.0f, 1.0f);
	const int leapRange = std::clamp(params.leapRange, 1, 24);
	const int baseVol = clampVolume(params.velocity);

	std::mt19937 rng(params.seed);
	std::uniform_real_distribution<float> prob(0.0f, 1.0f);
	std::uniform_int_distribution<int> stepDir(-leapRange, leapRange);

	std::vector<SketchNote> out;

	if (params.mode == SketchMode::Arp)
	{
		const int stepTicks = std::clamp(params.noteLengthTicks, std::max(3, ticksPerBar / 32), ticksPerBar / 2);
		std::size_t arpIdx = 0;
		for (int t = 0; t < totalTicks; t += stepTicks)
		{
			if (prob(rng) > density && (t % (ticksPerBar / 4) != 0))
			{
				continue;
			}
			std::vector<int> pool = extractActiveChordPitchesAt(guideChords, t);
			if (pool.empty())
			{
				pool = buildChord(0, params.rootPitchClass, params.scale, params.octave, ChordType::Triad);
			}
			else
			{
				// Transpose guide chord tones toward requested octave
				const int targetBase = params.octave * 12;
				for (int& p : pool)
				{
					while (p < targetBase - 6 && p + 12 <= kMaxMidiKey) { p += 12; }
					while (p > targetBase + 18 && p - 12 >= kMinMidiKey) { p -= 12; }
				}
				std::sort(pool.begin(), pool.end());
			}
			const int key = snapKeyToScale(pool[arpIdx % pool.size()], params.rootPitchClass, params.scale);
			const int vel = clampVolume(baseVol + ((t % (ticksPerBar / 4) == 0) ? 10 : -8));
			out.push_back(SketchNote{t, std::min(stepTicks, totalTicks - t), key, vel, 0});
			++arpIdx;
		}
		return out;
	}

	if (params.mode == SketchMode::Bassline)
	{
		const int stepTicks = std::max(ticksPerBar / 8, 12);
		const int bassOct = std::clamp(params.octave - 2, 1, 4);
		for (int t = 0; t < totalTicks; t += stepTicks)
		{
			const bool downbeat = (t % ticksPerBar == 0);
			const bool beat = (t % (ticksPerBar / 4) == 0);
			const float triggerProb = downbeat ? 1.0f : (beat ? std::max(density, 0.55f) : density * (0.4f + 0.5f * syncopation));
			if (prob(rng) > triggerProb)
			{
				continue;
			}

			int key = degreeToPitch(0, params.rootPitchClass, params.scale, bassOct);
			const auto active = extractActiveChordPitchesAt(guideChords, t);
			if (!active.empty())
			{
				key = active.front();
				while (key > bassOct * 12 + 11 && key - 12 >= kMinMidiKey) { key -= 12; }
				while (key < bassOct * 12 && key + 12 <= kMaxMidiKey) { key += 12; }
			}
			else if (!downbeat && prob(rng) < 0.35f)
			{
				key = degreeToPitch(4, params.rootPitchClass, params.scale, bassOct); // fifth
			}
			key = snapKeyToScale(key, params.rootPitchClass, params.scale);
			const int len = std::min(std::max(stepTicks, params.noteLengthTicks), totalTicks - t);
			const int vel = clampVolume(baseVol + (downbeat ? 14 : (beat ? 4 : -10)));
			out.push_back(SketchNote{t, len, key, vel, 0});
		}
		return out;
	}

	// Melody / CounterMelody
	const int grid = std::max(ticksPerBar / 16, 6);
	const int baseLen = std::clamp(params.noteLengthTicks, grid, ticksPerBar);
	const int targetOct = (params.mode == SketchMode::CounterMelody) ? std::min(7, params.octave + 1) : params.octave;
	int currentKey = degreeToPitch(0, params.rootPitchClass, params.scale, targetOct);
	int t = 0;

	while (t < totalTicks)
	{
		const bool strongBeat = (t % (ticksPerBar / 4) == 0);
		const bool offBeat = (t % (ticksPerBar / 8) != 0);
		const float chance = strongBeat ? density : (offBeat ? density * syncopation : density * 0.75f);

		if (prob(rng) <= chance)
		{
			int nextKey = clampMidiKey(currentKey + stepDir(rng));
			nextKey = snapKeyToScale(nextKey, params.rootPitchClass, params.scale);

			const auto active = extractActiveChordPitchesAt(guideChords, t);
			if (!active.empty() && (strongBeat || prob(rng) < 0.45f))
			{
				// Pull melody toward nearest chord tone for musical coherence
				int best = nextKey;
				int bestDist = 128;
				for (int cp : active)
				{
					const int pc = positiveMod(cp, 12);
					for (int oct = targetOct - 1; oct <= targetOct + 1; ++oct)
					{
						const int cand = clampMidiKey(oct * 12 + pc);
						const int d = std::abs(cand - nextKey);
						if (d < bestDist)
						{
							bestDist = d;
							best = cand;
						}
					}
				}
				nextKey = snapKeyToScale(best, params.rootPitchClass, params.scale);
			}

			const int maxLen = totalTicks - t;
			int len = std::min(baseLen, maxLen);
			if (prob(rng) < 0.25f)
			{
				len = std::min(baseLen * 2, maxLen);
			}
			const int vel = clampVolume(baseVol + (strongBeat ? 8 : -8));
			out.push_back(SketchNote{t, std::max(grid, len), nextKey, vel, 0});
			currentKey = nextKey;
			t += std::max(grid, len);
		}
		else
		{
			t += grid;
		}
	}

	return out;
}

void humanizeNotes(std::vector<SketchNote>& notes, const HumanizeParams& params)
{
	std::mt19937 rng(params.seed);
	const int tj = std::max(0, params.timingJitterTicks);
	const int vj = std::max(0, params.velocityJitter);
	std::uniform_int_distribution<int> timeDist(-tj, tj);
	std::uniform_int_distribution<int> velDist(-vj, vj);

	for (auto& n : notes)
	{
		if (tj > 0)
		{
			n.pos = std::max(0, n.pos + timeDist(rng));
		}
		if (vj > 0)
		{
			n.volume = clampVolume(n.volume + velDist(rng));
		}
	}
}

std::vector<SketchNote> chopNotes(const std::vector<SketchNote>& notes, ChopDivision div, int ticksPerBar)
{
	const int step = divisionTicks(div, ticksPerBar);
	std::vector<SketchNote> out;

	for (const auto& n : notes)
	{
		if (n.length <= step)
		{
			out.push_back(n);
			continue;
		}
		int t = n.pos;
		const int end = n.pos + n.length;
		while (t < end)
		{
			const int len = std::min(step, end - t);
			SketchNote piece = n;
			piece.pos = t;
			piece.length = len;
			out.push_back(piece);
			t += step;
		}
	}

	return out;
}

void invertNotes(std::vector<SketchNote>& notes, int anchorKey, int rootPitchClass, ScaleType scale)
{
	for (auto& n : notes)
	{
		const int mirrored = anchorKey - (n.key - anchorKey);
		n.key = snapKeyToScale(mirrored, rootPitchClass, scale);
	}
}

void retrogradeNotes(std::vector<SketchNote>& notes)
{
	if (notes.empty())
	{
		return;
	}

	int minStart = std::numeric_limits<int>::max();
	int maxEnd = std::numeric_limits<int>::min();
	for (const auto& n : notes)
	{
		minStart = std::min(minStart, n.pos);
		maxEnd = std::max(maxEnd, n.pos + n.length);
	}

	for (auto& n : notes)
	{
		n.pos = minStart + (maxEnd - (n.pos + n.length));
	}

	std::sort(notes.begin(), notes.end(), [](const SketchNote& a, const SketchNote& b) {
		if (a.pos != b.pos) { return a.pos < b.pos; }
		return a.key > b.key;
	});
}

void legatoNotes(std::vector<SketchNote>& notes, int clipEndTick)
{
	if (notes.empty())
	{
		return;
	}

	std::sort(notes.begin(), notes.end(), [](const SketchNote& a, const SketchNote& b) {
		if (a.pos != b.pos) { return a.pos < b.pos; }
		return a.key > b.key;
	});

	for (std::size_t i = 0; i < notes.size(); ++i)
	{
		int nextStart = -1;
		for (std::size_t j = i + 1; j < notes.size(); ++j)
		{
			if (notes[j].pos > notes[i].pos)
			{
				nextStart = notes[j].pos;
				break;
			}
		}

		if (nextStart > notes[i].pos)
		{
			notes[i].length = nextStart - notes[i].pos;
		}
		else if (clipEndTick > notes[i].pos)
		{
			notes[i].length = clipEndTick - notes[i].pos;
		}
	}
}

void randomizeVelocity(std::vector<SketchNote>& notes, int minVol, int maxVol, uint32_t seed)
{
	const int lo = clampVolume(std::min(minVol, maxVol));
	const int hi = clampVolume(std::max(minVol, maxVol));
	std::mt19937 rng(seed);
	std::uniform_int_distribution<int> dist(lo, hi);
	for (auto& n : notes)
	{
		n.volume = dist(rng);
	}
}

void octaveBounce(std::vector<SketchNote>& notes, float probability, int deltaOctaves, uint32_t seed)
{
	const float p = std::clamp(probability, 0.0f, 1.0f);
	const int shift = deltaOctaves * 12;
	if (shift == 0 || p <= 0.0f)
	{
		return;
	}
	std::mt19937 rng(seed);
	std::uniform_real_distribution<float> dist(0.0f, 1.0f);
	for (auto& n : notes)
	{
		if (dist(rng) <= p)
		{
			n.key = clampMidiKey(n.key + shift);
		}
	}
}

} // namespace lmms::midisketch

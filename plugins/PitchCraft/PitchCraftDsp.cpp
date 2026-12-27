/*
 * PitchCraftDsp.cpp - Clean-room C++17 pitch-and-time correction engine (v2)
 *
 * Pure ASCII string literals for Windows 10 MSVC without /utf-8.
 */

#include "PitchCraftDsp.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

namespace lmms::pitchcraft
{

namespace
{

constexpr double kPi = 3.14159265358979323846;

double clampDouble(double v, double lo, double hi)
{
	return std::max(lo, std::min(hi, v));
}

double dbToLinear(double db)
{
	return std::pow(10.0, db / 20.0);
}

int wrapPitchClass(int pc)
{
	int m = pc % 12;
	return (m < 0) ? (m + 12) : m;
}

const std::array<const char*, 12> kNoteNames = {
	"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};

} // namespace

PitchCraftDsp::PitchCraftDsp() = default;

void PitchCraftDsp::prepare(double sampleRate)
{
	m_sampleRate = (sampleRate >= 8000.0 && sampleRate <= 384000.0) ? sampleRate : 48000.0;
}

void PitchCraftDsp::setKeyAndScale(int rootPitchClass, ScaleType scale)
{
	m_rootPitchClass = wrapPitchClass(rootPitchClass);
	m_scale = scale;
}

void PitchCraftDsp::setMasterTuningHz(double hz)
{
	m_masterTuningHz = clampDouble(hz, 415.0, 466.0);
}

void PitchCraftDsp::setCustomScaleIntervals(const std::array<bool, 12>& intervals)
{
	bool any = false;
	for (bool b : intervals)
	{
		if (b)
		{
			any = true;
			break;
		}
	}
	if (any)
	{
		m_customScaleIntervals = intervals;
	}
}

void PitchCraftDsp::setChordPitchClasses(const std::vector<int>& pitchClasses)
{
	m_chordPitchClasses.clear();
	for (int pc : pitchClasses)
	{
		const int w = wrapPitchClass(pc);
		if (std::find(m_chordPitchClasses.begin(), m_chordPitchClasses.end(), w) == m_chordPitchClasses.end())
		{
			m_chordPitchClasses.push_back(w);
		}
	}
}

void PitchCraftDsp::setNoteAssignmentParams(const NoteAssignmentParams& params)
{
	m_assignmentParams.melodicSensitivity = clampDouble(params.melodicSensitivity, 0.0, 100.0);
	m_assignmentParams.energyThresholdDb = clampDouble(params.energyThresholdDb, -60.0, -6.0);
	m_assignmentParams.harmonicSplitThreshold = clampDouble(params.harmonicSplitThreshold, 0.0, 100.0);
}

void PitchCraftDsp::setSoundEditorParams(const SoundEditorParams& params)
{
	for (std::size_t i = 0; i < m_soundParams.harmonicGainsDb.size(); ++i)
	{
		m_soundParams.harmonicGainsDb[i] = clampDouble(params.harmonicGainsDb[i], -18.0, 18.0);
	}
	m_soundParams.synthesisBlend = clampDouble(params.synthesisBlend, 0.0, 100.0);
	m_soundParams.envelopeBalance = clampDouble(params.envelopeBalance, 0.0, 100.0);
	m_soundParams.emphasis = clampDouble(params.emphasis, -100.0, 100.0);
	m_soundParams.dynamics = clampDouble(params.dynamics, -100.0, 100.0);
	m_soundParams.brillianceAirDb = clampDouble(params.brillianceAirDb, -12.0, 12.0);
	m_soundParams.lowContourDb = clampDouble(params.lowContourDb, -12.0, 12.0);
	m_soundParams.highContourDb = clampDouble(params.highContourDb, -12.0, 12.0);
}

double PitchCraftDsp::freqToMidiFloat(double freqHz, double a4Hz)
{
	if (freqHz <= 0.0 || a4Hz <= 0.0)
	{
		return 0.0;
	}
	return 69.0 + 12.0 * std::log2(freqHz / a4Hz);
}

double PitchCraftDsp::midiToFreq(double midiNote, double a4Hz)
{
	return a4Hz * std::pow(2.0, (midiNote - 69.0) / 12.0);
}

bool PitchCraftDsp::isPitchClassInScale(int pitchClass, int rootPitchClass, ScaleType scale)
{
	const int pc = wrapPitchClass(pitchClass - rootPitchClass);
	switch (scale)
	{
	case ScaleType::Chromatic:
	case ScaleType::Custom:
		return true;
	case ScaleType::Major:
		return pc == 0 || pc == 2 || pc == 4 || pc == 5 || pc == 7 || pc == 9 || pc == 11;
	case ScaleType::Minor:
		return pc == 0 || pc == 2 || pc == 3 || pc == 5 || pc == 7 || pc == 8 || pc == 10;
	case ScaleType::HarmonicMinor:
		return pc == 0 || pc == 2 || pc == 3 || pc == 5 || pc == 7 || pc == 8 || pc == 11;
	case ScaleType::Dorian:
		return pc == 0 || pc == 2 || pc == 3 || pc == 5 || pc == 7 || pc == 9 || pc == 10;
	case ScaleType::MinorPentatonic:
		return pc == 0 || pc == 3 || pc == 5 || pc == 7 || pc == 10;
	}
	return true;
}

bool PitchCraftDsp::isPitchClassInActiveScale(int pitchClass) const
{
	if (m_scale == ScaleType::Custom)
	{
		const int rel = wrapPitchClass(pitchClass - m_rootPitchClass);
		return m_customScaleIntervals[static_cast<std::size_t>(rel)];
	}
	return isPitchClassInScale(pitchClass, m_rootPitchClass, m_scale);
}

bool PitchCraftDsp::isPitchClassInActiveChord(int pitchClass) const
{
	if (m_chordPitchClasses.empty())
	{
		return isPitchClassInActiveScale(pitchClass);
	}
	const int w = wrapPitchClass(pitchClass);
	return std::find(m_chordPitchClasses.begin(), m_chordPitchClasses.end(), w) != m_chordPitchClasses.end();
}

int PitchCraftDsp::snapMidiToScale(int midiNote, int rootPitchClass, ScaleType scale)
{
	if (scale == ScaleType::Chromatic || scale == ScaleType::Custom || isPitchClassInScale(midiNote, rootPitchClass, scale))
	{
		return std::max(0, std::min(127, midiNote));
	}
	for (int d = 1; d <= 6; ++d)
	{
		if (isPitchClassInScale(midiNote - d, rootPitchClass, scale))
		{
			return std::max(0, std::min(127, midiNote - d));
		}
		if (isPitchClassInScale(midiNote + d, rootPitchClass, scale))
		{
			return std::max(0, std::min(127, midiNote + d));
		}
	}
	return std::max(0, std::min(127, midiNote));
}

int PitchCraftDsp::snapMidiToChord(int midiNote) const
{
	if (m_chordPitchClasses.empty())
	{
		return snapMidiWithMode(midiNote, SnapMode::Scale);
	}
	if (isPitchClassInActiveChord(midiNote))
	{
		return std::max(0, std::min(127, midiNote));
	}
	for (int d = 1; d <= 6; ++d)
	{
		if (isPitchClassInActiveChord(midiNote - d))
		{
			return std::max(0, std::min(127, midiNote - d));
		}
		if (isPitchClassInActiveChord(midiNote + d))
		{
			return std::max(0, std::min(127, midiNote + d));
		}
	}
	return std::max(0, std::min(127, midiNote));
}

int PitchCraftDsp::snapMidiWithMode(int midiNote, SnapMode mode) const
{
	const int clamped = std::max(0, std::min(127, midiNote));
	switch (mode)
	{
	case SnapMode::NoSnap:
	case SnapMode::Chromatic:
		return clamped;
	case SnapMode::Scale:
		if (m_scale == ScaleType::Custom)
		{
			if (isPitchClassInActiveScale(clamped))
			{
				return clamped;
			}
			for (int d = 1; d <= 6; ++d)
			{
				if (isPitchClassInActiveScale(clamped - d))
				{
					return std::max(0, std::min(127, clamped - d));
				}
				if (isPitchClassInActiveScale(clamped + d))
				{
					return std::max(0, std::min(127, clamped + d));
				}
			}
			return clamped;
		}
		return snapMidiToScale(clamped, m_rootPitchClass, m_scale);
	case SnapMode::Chord:
		return snapMidiToChord(clamped);
	}
	return clamped;
}

std::string PitchCraftDsp::keyScaleLabel(int rootPitchClass, ScaleType scale)
{
	const char* root = kNoteNames[static_cast<std::size_t>(wrapPitchClass(rootPitchClass))];
	const char* scaleStr = "Chromatic";
	switch (scale)
	{
	case ScaleType::Chromatic: scaleStr = "Chromatic"; break;
	case ScaleType::Major: scaleStr = "Major"; break;
	case ScaleType::Minor: scaleStr = "Minor"; break;
	case ScaleType::HarmonicMinor: scaleStr = "Harm. Minor"; break;
	case ScaleType::Dorian: scaleStr = "Dorian"; break;
	case ScaleType::MinorPentatonic: scaleStr = "Min. Pent."; break;
	case ScaleType::Custom: scaleStr = "Custom"; break;
	}
	return std::string(root) + " " + scaleStr;
}

std::string PitchCraftDsp::midiNoteName(int midiNote)
{
	const int m = std::max(0, std::min(127, midiNote));
	const int pc = wrapPitchClass(m);
	const int oct = (m / 12) - 1;
	return std::string(kNoteNames[static_cast<std::size_t>(pc)]) + std::to_string(oct);
}

const char* PitchCraftDsp::algorithmName(DetectionAlgorithm algo)
{
	switch (algo)
	{
	case DetectionAlgorithm::Melodic: return "Melodic";
	case DetectionAlgorithm::Percussive: return "Percussive";
	case DetectionAlgorithm::PolyphonicSustain: return "Poly Sustain";
	case DetectionAlgorithm::PolyphonicDecay: return "Poly Decay";
	case DetectionAlgorithm::Universal: return "Universal";
	}
	return "Melodic";
}

const char* PitchCraftDsp::snapModeName(SnapMode mode)
{
	switch (mode)
	{
	case SnapMode::NoSnap: return "No Snap";
	case SnapMode::Chromatic: return "Chromatic";
	case SnapMode::Scale: return "Scale";
	case SnapMode::Chord: return "Chord";
	}
	return "Scale";
}

double PitchCraftDsp::estimatePitchYin(const float* samples, std::size_t count, double& outConfidence) const
{
	outConfidence = 0.0;
	if (!samples || count < 64)
	{
		return 0.0;
	}

	const std::size_t minTau = std::max<std::size_t>(2, static_cast<std::size_t>(m_sampleRate / 1200.0));
	const std::size_t maxTau = std::min<std::size_t>(count / 2, static_cast<std::size_t>(m_sampleRate / 65.0));
	if (maxTau <= minTau + 2)
	{
		return 0.0;
	}

	std::vector<double> diff(maxTau + 1, 0.0);
	std::vector<double> cmnd(maxTau + 1, 1.0);

	double runningSum = 0.0;
	for (std::size_t tau = 1; tau <= maxTau; ++tau)
	{
		double sum = 0.0;
		const std::size_t limit = count - maxTau;
		for (std::size_t i = 0; i < limit; ++i)
		{
			const double d = static_cast<double>(samples[i]) - static_cast<double>(samples[i + tau]);
			sum += d * d;
		}
		diff[tau] = sum;
		runningSum += sum;
		cmnd[tau] = (runningSum > 1e-12) ? (diff[tau] * static_cast<double>(tau) / runningSum) : 1.0;
	}

	constexpr double kYinThreshold = 0.15;
	std::size_t bestTau = 0;
	for (std::size_t tau = minTau; tau < maxTau; ++tau)
	{
		if (cmnd[tau] < kYinThreshold)
		{
			while (tau + 1 < maxTau && cmnd[tau + 1] < cmnd[tau])
			{
				++tau;
			}
			bestTau = tau;
			break;
		}
	}

	if (bestTau == 0)
	{
		double minVal = 1.0;
		for (std::size_t tau = minTau; tau < maxTau; ++tau)
		{
			if (cmnd[tau] < minVal)
			{
				minVal = cmnd[tau];
				bestTau = tau;
			}
		}
	}

	if (bestTau == 0 || bestTau >= maxTau)
	{
		return 0.0;
	}

	double betterTau = static_cast<double>(bestTau);
	if (bestTau > 1 && bestTau + 1 <= maxTau)
	{
		const double s0 = cmnd[bestTau - 1];
		const double s1 = cmnd[bestTau];
		const double s2 = cmnd[bestTau + 1];
		const double denom = 2.0 * (2.0 * s1 - s2 - s0);
		if (std::abs(denom) > 1e-12)
		{
			betterTau += (s2 - s0) / denom;
		}
	}

	outConfidence = clampDouble(1.0 - cmnd[bestTau], 0.0, 1.0);
	if (betterTau <= 0.0)
	{
		return 0.0;
	}
	return m_sampleRate / betterTau;
}

void PitchCraftDsp::captureBuffer(const std::vector<float>& monoAudio)
{
	m_buffer = monoAudio;
	m_undoStack.clear();
	m_redoStack.clear();
	analyzeBuffer();
}

void PitchCraftDsp::analyzeBuffer()
{
	m_blobs.clear();
	m_nextBlobId = 1;
	if (m_buffer.empty())
	{
		return;
	}

	switch (m_algorithm)
	{
	case DetectionAlgorithm::Melodic:
	case DetectionAlgorithm::Universal:
		analyzeMelodicOrUniversal();
		break;
	case DetectionAlgorithm::Percussive:
		analyzePercussive();
		break;
	case DetectionAlgorithm::PolyphonicSustain:
	case DetectionAlgorithm::PolyphonicDecay:
		analyzePolyphonic();
		break;
	}
}

void PitchCraftDsp::computeBlobWaveformEnvelope(NoteBlob& blob, std::size_t bins) const
{
	blob.waveformEnvelope.assign(bins, 0.0f);
	if (m_buffer.empty() || blob.endSample <= blob.startSample)
	{
		return;
	}
	const std::size_t start = std::min(blob.startSample, m_buffer.size() - 1);
	const std::size_t end = std::min(blob.endSample, m_buffer.size());
	const std::size_t len = end - start;
	if (len == 0)
	{
		return;
	}

	float maxPeak = 1e-6f;
	for (std::size_t b = 0; b < bins; ++b)
	{
		const std::size_t s0 = start + (b * len) / bins;
		const std::size_t s1 = std::max(s0 + 1, start + ((b + 1) * len) / bins);
		float peak = 0.0f;
		for (std::size_t i = s0; i < s1 && i < end; ++i)
		{
			const float a = std::abs(m_buffer[i]);
			if (a > peak)
			{
				peak = a;
			}
		}
		blob.waveformEnvelope[b] = peak;
		if (peak > maxPeak)
		{
			maxPeak = peak;
		}
	}
	for (float& v : blob.waveformEnvelope)
	{
		v = std::min(1.0f, v / maxPeak);
	}
}

void PitchCraftDsp::computeBlobPitchStats(NoteBlob& blob, const std::vector<PitchFrame>& frames,
	std::size_t fStart, std::size_t fEnd) const
{
	if (fEnd <= fStart || fEnd > frames.size())
	{
		computeBlobWaveformEnvelope(blob);
		return;
	}

	std::vector<double> midis;
	double rmsSum = 0.0;
	int sibCount = 0;
	for (std::size_t i = fStart; i < fEnd; ++i)
	{
		rmsSum += frames[i].rms;
		if (frames[i].sibilant)
		{
			++sibCount;
		}
		if (frames[i].freqHz > 0.0 && frames[i].confidence > 0.35)
		{
			midis.push_back(freqToMidiFloat(frames[i].freqHz, m_masterTuningHz));
		}
	}

	const std::size_t nFrames = fEnd - fStart;
	blob.avgRms = rmsSum / static_cast<double>(nFrames);
	blob.isSibilant = (sibCount * 2 >= static_cast<int>(nFrames));

	if (!midis.empty())
	{
		std::vector<double> sorted = midis;
		std::sort(sorted.begin(), sorted.end());
		const double medMidi = sorted[sorted.size() / 2];
		blob.detectedMidiNote = static_cast<int>(std::llround(medMidi));
		blob.targetMidiNote = blob.detectedMidiNote;
		blob.detectedCentsOffset = clampDouble((medMidi - static_cast<double>(blob.detectedMidiNote)) * 100.0, -50.0, 50.0);

		blob.pitchTraceCents.clear();
		blob.pitchTraceCents.reserve(midis.size());
		double devSum = 0.0;
		for (double m : midis)
		{
			const double c = clampDouble((m - static_cast<double>(blob.detectedMidiNote)) * 100.0, -150.0, 150.0);
			blob.pitchTraceCents.push_back(c);
			devSum += std::abs(c - blob.detectedCentsOffset);
		}
		blob.vibratoDepthCents = clampDouble(devSum / static_cast<double>(midis.size()), 0.0, 120.0);

		if (blob.pitchTraceCents.size() >= 4)
		{
			const std::size_t q = blob.pitchTraceCents.size() / 4;
			double firstAvg = 0.0;
			double lastAvg = 0.0;
			for (std::size_t k = 0; k < q; ++k)
			{
				firstAvg += blob.pitchTraceCents[k];
				lastAvg += blob.pitchTraceCents[blob.pitchTraceCents.size() - 1 - k];
			}
			firstAvg /= static_cast<double>(q);
			lastAvg /= static_cast<double>(q);
			blob.driftCents = clampDouble(lastAvg - firstAvg, -120.0, 120.0);
		}
	}
	else
	{
		blob.detectedMidiNote = 60;
		blob.targetMidiNote = 60;
		blob.detectedCentsOffset = 0.0;
		blob.pitchTraceCents = {0.0, 0.0};
	}

	computeBlobWaveformEnvelope(blob);
}

void PitchCraftDsp::analyzeMelodicOrUniversal()
{
	const std::size_t winSize = std::max<std::size_t>(512, static_cast<std::size_t>(m_sampleRate * 0.04));
	const std::size_t hopSize = winSize / 2;
	if (m_buffer.size() < winSize)
	{
		return;
	}

	const double energyThreshLin = dbToLinear(m_assignmentParams.energyThresholdDb);
	std::vector<PitchFrame> frames;
	for (std::size_t pos = 0; pos + winSize <= m_buffer.size(); pos += hopSize)
	{
		PitchFrame pf;
		pf.samplePos = pos;
		double sqSum = 0.0;
		int zc = 0;
		for (std::size_t i = 0; i < winSize; ++i)
		{
			const float s = m_buffer[pos + i];
			sqSum += static_cast<double>(s) * static_cast<double>(s);
			if (i > 0 && ((m_buffer[pos + i - 1] >= 0.0f && s < 0.0f) || (m_buffer[pos + i - 1] < 0.0f && s >= 0.0f)))
			{
				++zc;
			}
		}
		pf.rms = std::sqrt(sqSum / static_cast<double>(winSize));
		pf.zcr = static_cast<double>(zc) / static_cast<double>(winSize);
		pf.sibilant = (pf.rms > energyThreshLin && pf.zcr > 0.22);

		if (pf.rms > energyThreshLin)
		{
			pf.freqHz = estimatePitchYin(m_buffer.data() + pos, winSize, pf.confidence);
		}
		frames.push_back(pf);
	}

	if (frames.empty())
	{
		return;
	}

	if (m_algorithm == DetectionAlgorithm::Universal)
	{
		NoteBlob blob;
		blob.id = m_nextBlobId++;
		blob.startSample = 0;
		blob.endSample = m_buffer.size();
		computeBlobPitchStats(blob, frames, 0, frames.size());
		m_blobs.push_back(std::move(blob));
		return;
	}

	// Melodic sensitivity maps 0..100 -> pitch jump threshold 2.5..0.5 semitones
	const double pitchJumpSemi = 2.5 - 0.02 * m_assignmentParams.melodicSensitivity;
	bool inBlob = false;
	std::size_t fStart = 0;
	int curMidi = -1;

	auto flushBlob = [&](std::size_t fEnd) {
		if (fEnd <= fStart)
		{
			return;
		}
		NoteBlob blob;
		blob.id = m_nextBlobId++;
		blob.startSample = frames[fStart].samplePos;
		blob.endSample = std::min(m_buffer.size(), frames[fEnd - 1].samplePos + winSize);
		computeBlobPitchStats(blob, frames, fStart, fEnd);
		if (blob.endSample > blob.startSample)
		{
			m_blobs.push_back(std::move(blob));
		}
	};

	for (std::size_t i = 0; i < frames.size(); ++i)
	{
		const bool active = (frames[i].rms > energyThreshLin);
		if (!active)
		{
			if (inBlob)
			{
				flushBlob(i);
				inBlob = false;
				curMidi = -1;
			}
			continue;
		}

		const int estMidi = (frames[i].freqHz > 0.0)
			? static_cast<int>(std::llround(freqToMidiFloat(frames[i].freqHz, m_masterTuningHz)))
			: curMidi;
		if (!inBlob)
		{
			inBlob = true;
			fStart = i;
			curMidi = estMidi;
		}
		else if (curMidi >= 0 && estMidi >= 0 && std::abs(estMidi - curMidi) >= pitchJumpSemi && (i - fStart) >= 2)
		{
			flushBlob(i);
			fStart = i;
			curMidi = estMidi;
		}
	}
	if (inBlob)
	{
		flushBlob(frames.size());
	}
}

void PitchCraftDsp::analyzePercussive()
{
	const std::size_t hop = std::max<std::size_t>(256, static_cast<std::size_t>(m_sampleRate * 0.01));
	const double energyThreshLin = dbToLinear(m_assignmentParams.energyThresholdDb);
	bool inHit = false;
	std::size_t start = 0;
	double prevRms = 0.0;

	for (std::size_t pos = 0; pos + hop <= m_buffer.size(); pos += hop)
	{
		double sq = 0.0;
		for (std::size_t i = 0; i < hop; ++i)
		{
			const float s = m_buffer[pos + i];
			sq += static_cast<double>(s) * static_cast<double>(s);
		}
		const double rms = std::sqrt(sq / static_cast<double>(hop));
		if (!inHit && rms > energyThreshLin && rms > prevRms * 1.15)
		{
			inHit = true;
			start = pos;
		}
		else if (inHit && rms < energyThreshLin * 0.5)
		{
			NoteBlob blob;
			blob.id = m_nextBlobId++;
			blob.startSample = start;
			blob.endSample = pos + hop;
			blob.isPercussive = true;
			blob.detectedMidiNote = 60;
			blob.targetMidiNote = 60;
			blob.avgRms = prevRms;
			blob.pitchTraceCents = {0.0, 0.0};
			computeBlobWaveformEnvelope(blob);
			m_blobs.push_back(std::move(blob));
			inHit = false;
		}
		prevRms = rms;
	}
	if (inHit)
	{
		NoteBlob blob;
		blob.id = m_nextBlobId++;
		blob.startSample = start;
		blob.endSample = m_buffer.size();
		blob.isPercussive = true;
		blob.detectedMidiNote = 60;
		blob.targetMidiNote = 60;
		blob.avgRms = prevRms;
		blob.pitchTraceCents = {0.0, 0.0};
		computeBlobWaveformEnvelope(blob);
		m_blobs.push_back(std::move(blob));
	}
}

void PitchCraftDsp::analyzePolyphonic()
{
	// Start from melodic segmentation and mark harmonic sensitivity
	analyzeMelodicOrUniversal();
	if (m_blobs.empty() && !m_buffer.empty())
	{
		NoteBlob blob;
		blob.id = m_nextBlobId++;
		blob.startSample = 0;
		blob.endSample = m_buffer.size();
		blob.detectedMidiNote = 60;
		blob.targetMidiNote = 60;
		blob.pitchTraceCents = {0.0, 0.0};
		computeBlobWaveformEnvelope(blob);
		m_blobs.push_back(std::move(blob));
	}
}

NoteBlob* PitchCraftDsp::findBlob(std::uint32_t blobId)
{
	for (auto& b : m_blobs)
	{
		if (b.id == blobId)
		{
			return &b;
		}
	}
	return nullptr;
}

const NoteBlob* PitchCraftDsp::findBlob(std::uint32_t blobId) const
{
	for (const auto& b : m_blobs)
	{
		if (b.id == blobId)
		{
			return &b;
		}
	}
	return nullptr;
}

void PitchCraftDsp::addReferenceTrack(const std::string& name, const std::vector<NoteBlob>& refBlobs, bool visible)
{
	ReferenceTrack rt;
	rt.name = name;
	rt.blobs = refBlobs;
	rt.visible = visible;
	m_referenceTracks.push_back(std::move(rt));
}

void PitchCraftDsp::setReferenceTrackVisible(std::size_t index, bool visible)
{
	if (index < m_referenceTracks.size())
	{
		m_referenceTracks[index].visible = visible;
	}
}

void PitchCraftDsp::clearReferenceTracks()
{
	m_referenceTracks.clear();
}

void PitchCraftDsp::autoDetectKeyAndScale()
{
	if (m_blobs.empty())
	{
		return;
	}
	std::array<double, 12> hist{};
	for (const auto& b : m_blobs)
	{
		if (b.isPercussive || b.isOvertone)
		{
			continue;
		}
		const double dur = static_cast<double>(b.endSample > b.startSample ? (b.endSample - b.startSample) : 1);
		hist[static_cast<std::size_t>(wrapPitchClass(b.detectedMidiNote))] += dur;
	}

	const ScaleType candidates[] = {ScaleType::Major, ScaleType::Minor, ScaleType::Dorian};
	double bestScore = -1.0;
	int bestRoot = 0;
	ScaleType bestScale = ScaleType::Major;

	for (int root = 0; root < 12; ++root)
	{
		for (ScaleType sc : candidates)
		{
			double score = 0.0;
			for (int pc = 0; pc < 12; ++pc)
			{
				if (isPitchClassInScale(pc, root, sc))
				{
					score += hist[static_cast<std::size_t>(pc)];
				}
			}
			score += 0.15 * hist[static_cast<std::size_t>(root)];
			if (score > bestScore)
			{
				bestScore = score;
				bestRoot = root;
				bestScale = sc;
			}
		}
	}

	m_rootPitchClass = bestRoot;
	m_scale = bestScale;
}

bool PitchCraftDsp::setBlobPitchCenter(std::uint32_t blobId, int targetMidiNote, double fineCents, bool snapToScale)
{
	NoteBlob* b = findBlob(blobId);
	if (!b)
	{
		return false;
	}
	b->targetMidiNote = snapToScale ? snapMidiWithMode(targetMidiNote, m_snapMode) : std::max(0, std::min(127, targetMidiNote));
	b->fineCents = clampDouble(fineCents, -100.0, 100.0);
	return true;
}

bool PitchCraftDsp::setBlobModulation(std::uint32_t blobId, double modPercent)
{
	NoteBlob* b = findBlob(blobId);
	if (!b)
	{
		return false;
	}
	b->pitchModPercent = clampDouble(modPercent, 0.0, 200.0);
	return true;
}

bool PitchCraftDsp::setBlobDrift(std::uint32_t blobId, double driftPercent)
{
	NoteBlob* b = findBlob(blobId);
	if (!b)
	{
		return false;
	}
	b->pitchDriftPercent = clampDouble(driftPercent, 0.0, 200.0);
	return true;
}

bool PitchCraftDsp::setBlobFormant(std::uint32_t blobId, double semitones)
{
	NoteBlob* b = findBlob(blobId);
	if (!b)
	{
		return false;
	}
	b->formantShiftSemi = clampDouble(semitones, -12.0, 12.0);
	return true;
}

bool PitchCraftDsp::setBlobAmplitude(std::uint32_t blobId, double gainDb, bool muted, double sibilanceDb)
{
	NoteBlob* b = findBlob(blobId);
	if (!b)
	{
		return false;
	}
	b->gainDb = clampDouble(gainDb, -24.0, 24.0);
	b->muted = muted;
	b->sibilanceDb = clampDouble(sibilanceDb, -18.0, 18.0);
	return true;
}

bool PitchCraftDsp::setBlobFadeAndTransition(std::uint32_t blobId, double fadeInMs, double fadeOutMs, double transitionSlope)
{
	NoteBlob* b = findBlob(blobId);
	if (!b)
	{
		return false;
	}
	b->fadeInMs = clampDouble(fadeInMs, 0.0, 500.0);
	b->fadeOutMs = clampDouble(fadeOutMs, 0.0, 500.0);
	b->transitionSlope = clampDouble(transitionSlope, 0.0, 100.0);
	return true;
}

bool PitchCraftDsp::setBlobTiming(std::uint32_t blobId, std::int64_t startOffsetSamples, double attackSpeed, double timeStretch)
{
	NoteBlob* b = findBlob(blobId);
	if (!b)
	{
		return false;
	}
	b->startOffsetSamples = startOffsetSamples;
	b->attackSpeed = clampDouble(attackSpeed, 0.25, 4.0);
	b->timeStretch = clampDouble(timeStretch, 0.25, 4.0);
	return true;
}

bool PitchCraftDsp::setBlobSeparationType(std::uint32_t blobId, SeparationType type)
{
	NoteBlob* b = findBlob(blobId);
	if (!b)
	{
		return false;
	}
	b->separationType = type;
	return true;
}

int PitchCraftDsp::addTimeHandle(std::uint32_t blobId, double normalizedPos, std::int64_t offsetSamples)
{
	NoteBlob* b = findBlob(blobId);
	if (!b)
	{
		return -1;
	}
	TimeHandle th;
	th.normalizedPos = clampDouble(normalizedPos, 0.05, 0.95);
	th.offsetSamples = offsetSamples;
	b->timeHandles.push_back(th);
	return static_cast<int>(b->timeHandles.size()) - 1;
}

bool PitchCraftDsp::moveTimeHandle(std::uint32_t blobId, std::size_t handleIndex, std::int64_t offsetSamples)
{
	NoteBlob* b = findBlob(blobId);
	if (!b || handleIndex >= b->timeHandles.size())
	{
		return false;
	}
	b->timeHandles[handleIndex].offsetSamples = offsetSamples;
	return true;
}

bool PitchCraftDsp::clearTimeHandles(std::uint32_t blobId)
{
	NoteBlob* b = findBlob(blobId);
	if (!b)
	{
		return false;
	}
	b->timeHandles.clear();
	return true;
}

bool PitchCraftDsp::flipBlobOctave(std::uint32_t blobId, int deltaOctaves)
{
	NoteBlob* b = findBlob(blobId);
	if (!b || deltaOctaves == 0)
	{
		return false;
	}
	const int shift = deltaOctaves * 12;
	b->detectedMidiNote = std::max(0, std::min(127, b->detectedMidiNote + shift));
	b->targetMidiNote = std::max(0, std::min(127, b->targetMidiNote + shift));
	return true;
}

bool PitchCraftDsp::promoteOvertone(std::uint32_t blobId)
{
	NoteBlob* b = findBlob(blobId);
	if (!b)
	{
		return false;
	}
	b->isOvertone = false;
	b->muted = false;
	return true;
}

bool PitchCraftDsp::demoteOvertone(std::uint32_t blobId)
{
	NoteBlob* b = findBlob(blobId);
	if (!b)
	{
		return false;
	}
	b->isOvertone = true;
	b->muted = true;
	return true;
}

std::uint32_t PitchCraftDsp::splitBlobAtSample(std::uint32_t blobId, std::size_t splitSample)
{
	for (std::size_t i = 0; i < m_blobs.size(); ++i)
	{
		if (m_blobs[i].id != blobId)
		{
			continue;
		}
		NoteBlob& first = m_blobs[i];
		if (splitSample <= first.startSample + 32 || splitSample + 32 >= first.endSample)
		{
			return 0;
		}
		NoteBlob second = first;
		second.id = m_nextBlobId++;
		second.startSample = splitSample;
		second.timeHandles.clear();
		first.endSample = splitSample;

		computeBlobWaveformEnvelope(first);
		computeBlobWaveformEnvelope(second);

		const std::uint32_t newId = second.id;
		m_blobs.insert(m_blobs.begin() + static_cast<std::ptrdiff_t>(i + 1), std::move(second));
		return newId;
	}
	return 0;
}

bool PitchCraftDsp::mergeBlobs(std::uint32_t firstBlobId, std::uint32_t secondBlobId)
{
	if (firstBlobId == secondBlobId)
	{
		return false;
	}
	std::size_t idxA = m_blobs.size();
	std::size_t idxB = m_blobs.size();
	for (std::size_t i = 0; i < m_blobs.size(); ++i)
	{
		if (m_blobs[i].id == firstBlobId)
		{
			idxA = i;
		}
		if (m_blobs[i].id == secondBlobId)
		{
			idxB = i;
		}
	}
	if (idxA == m_blobs.size() || idxB == m_blobs.size())
	{
		return false;
	}
	if (idxA > idxB)
	{
		std::swap(idxA, idxB);
	}
	NoteBlob& a = m_blobs[idxA];
	const NoteBlob& b = m_blobs[idxB];
	a.endSample = std::max(a.endSample, b.endSample);
	a.pitchTraceCents.insert(a.pitchTraceCents.end(), b.pitchTraceCents.begin(), b.pitchTraceCents.end());
	computeBlobWaveformEnvelope(a);
	m_blobs.erase(m_blobs.begin() + static_cast<std::ptrdiff_t>(idxB));
	return true;
}

bool PitchCraftDsp::resetBlob(std::uint32_t blobId)
{
	NoteBlob* b = findBlob(blobId);
	if (!b)
	{
		return false;
	}
	b->targetMidiNote = b->detectedMidiNote;
	b->fineCents = 0.0;
	b->pitchModPercent = 100.0;
	b->pitchDriftPercent = 100.0;
	b->formantShiftSemi = 0.0;
	b->gainDb = 0.0;
	b->muted = false;
	b->fadeInMs = 2.0;
	b->fadeOutMs = 2.0;
	b->transitionSlope = 50.0;
	b->sibilanceDb = 0.0;
	b->startOffsetSamples = 0;
	b->attackSpeed = 1.0;
	b->timeStretch = 1.0;
	b->separationType = SeparationType::Hard;
	b->isOvertone = false;
	b->timeHandles.clear();
	return true;
}

void PitchCraftDsp::resetAllBlobs()
{
	for (auto& b : m_blobs)
	{
		resetBlob(b.id);
	}
}

void PitchCraftDsp::applyCorrectPitchMacro(const CorrectPitchMacroParams& params)
{
	const double centerAmt = clampDouble(params.pitchCenterPercent, 0.0, 100.0) / 100.0;
	const double driftRed = clampDouble(params.pitchDriftPercent, 0.0, 100.0) / 100.0;
	for (auto& b : m_blobs)
	{
		if (b.isPercussive || b.isOvertone)
		{
			continue;
		}
		if (params.snapToScale)
		{
			const SnapMode effectiveMode = (m_snapMode == SnapMode::NoSnap) ? SnapMode::Scale : m_snapMode;
			b.targetMidiNote = snapMidiWithMode(b.detectedMidiNote, effectiveMode);
		}
		b.fineCents = -b.detectedCentsOffset * (1.0 - centerAmt);
		b.pitchDriftPercent = 100.0 * (1.0 - driftRed);
	}
}

void PitchCraftDsp::applyQuantizeTimeMacro(const QuantizeTimeMacroParams& params)
{
	const double bpm = clampDouble(params.bpm, 30.0, 300.0);
	const double gridBeats = clampDouble(params.gridBeats, 0.0625, 4.0);
	const double strength = clampDouble(params.strengthPercent, 0.0, 100.0) / 100.0;
	const double gridSamples = (60.0 / bpm) * gridBeats * m_sampleRate;
	if (gridSamples < 1.0)
	{
		return;
	}
	for (auto& b : m_blobs)
	{
		const double nearest = std::round(static_cast<double>(b.startSample) / gridSamples) * gridSamples;
		const double diff = nearest - static_cast<double>(b.startSample);
		b.startOffsetSamples = static_cast<std::int64_t>(std::llround(diff * strength));
	}
}

void PitchCraftDsp::applyLevelNotesMacro(double compressionPercent)
{
	if (m_blobs.empty())
	{
		return;
	}
	double sumRms = 0.0;
	int count = 0;
	for (const auto& b : m_blobs)
	{
		if (!b.muted && b.avgRms > 1e-6)
		{
			sumRms += b.avgRms;
			++count;
		}
	}
	if (count == 0)
	{
		return;
	}
	const double targetRms = sumRms / static_cast<double>(count);
	const double amt = clampDouble(compressionPercent, 0.0, 100.0) / 100.0;
	for (auto& b : m_blobs)
	{
		if (b.muted || b.avgRms <= 1e-6)
		{
			continue;
		}
		const double diffDb = 20.0 * std::log10(targetRms / b.avgRms);
		b.gainDb = clampDouble(diffDb * amt, -18.0, 18.0);
	}
}

void PitchCraftDsp::applySibilantBalanceMacro(double balancePercent)
{
	// 0 = soften sibilants heavily (-12 dB), 50 = neutral (0 dB), 100 = enhance (+8 dB)
	const double norm = (clampDouble(balancePercent, 0.0, 100.0) - 50.0) / 50.0;
	const double targetDb = (norm < 0.0) ? (norm * 12.0) : (norm * 8.0);
	for (auto& b : m_blobs)
	{
		if (b.isSibilant)
		{
			b.sibilanceDb = clampDouble(targetDb, -18.0, 18.0);
		}
	}
}

EngineSnapshot PitchCraftDsp::captureSnapshot() const
{
	EngineSnapshot s;
	s.blobs = m_blobs;
	s.rootPitchClass = m_rootPitchClass;
	s.scale = m_scale;
	s.snapMode = m_snapMode;
	s.masterTuningHz = m_masterTuningHz;
	s.customScaleIntervals = m_customScaleIntervals;
	s.chordPitchClasses = m_chordPitchClasses;
	s.algorithm = m_algorithm;
	s.assignmentParams = m_assignmentParams;
	s.soundParams = m_soundParams;
	return s;
}

void PitchCraftDsp::restoreSnapshot(const EngineSnapshot& snap)
{
	m_blobs = snap.blobs;
	m_rootPitchClass = snap.rootPitchClass;
	m_scale = snap.scale;
	m_snapMode = snap.snapMode;
	m_masterTuningHz = snap.masterTuningHz;
	m_customScaleIntervals = snap.customScaleIntervals;
	m_chordPitchClasses = snap.chordPitchClasses;
	m_algorithm = snap.algorithm;
	m_assignmentParams = snap.assignmentParams;
	m_soundParams = snap.soundParams;
}

void PitchCraftDsp::pushUndo()
{
	m_undoStack.push_back(captureSnapshot());
	if (m_undoStack.size() > 64)
	{
		m_undoStack.erase(m_undoStack.begin());
	}
	m_redoStack.clear();
}

bool PitchCraftDsp::undo()
{
	if (m_undoStack.empty())
	{
		return false;
	}
	m_redoStack.push_back(captureSnapshot());
	restoreSnapshot(m_undoStack.back());
	m_undoStack.pop_back();
	return true;
}

bool PitchCraftDsp::redo()
{
	if (m_redoStack.empty())
	{
		return false;
	}
	m_undoStack.push_back(captureSnapshot());
	restoreSnapshot(m_redoStack.back());
	m_redoStack.pop_back();
	return true;
}

std::vector<MidiNoteEvent> PitchCraftDsp::exportToMidiNotes() const
{
	MidiExportOptions opts;
	opts.includePitchBend = false;
	opts.quantizeTiming = false;
	return exportToMidiEnhanced(opts).notes;
}

MidiExportResult PitchCraftDsp::exportToMidiEnhanced(const MidiExportOptions& options) const
{
	MidiExportResult res;
	const double bpm = clampDouble(options.bpm, 30.0, 300.0);
	const double gridSec = (60.0 / bpm) * clampDouble(options.gridBeats, 0.0625, 4.0);
	const double pbRangeCents = static_cast<double>(std::max(1, std::min(12, options.pitchBendRangeSemi))) * 100.0;

	for (const auto& b : m_blobs)
	{
		if (b.muted || b.isPercussive || b.isOvertone || b.endSample <= b.startSample)
		{
			continue;
		}
		MidiNoteEvent ev;
		ev.midiKey = std::max(0, std::min(127, b.targetMidiNote));
		const std::int64_t adjStart = static_cast<std::int64_t>(b.startSample) + b.startOffsetSamples;
		double startSec = std::max(0.0, static_cast<double>(adjStart) / m_sampleRate);
		if (options.quantizeTiming && gridSec > 1e-4)
		{
			startSec = std::round(startSec / gridSec) * gridSec;
		}
		ev.startSec = startSec;
		ev.durationSec = std::max(0.01, (static_cast<double>(b.endSample - b.startSample) * b.timeStretch) / m_sampleRate);
		const double velNorm = clampDouble(b.avgRms * dbToLinear(b.gainDb) * 1.4, 0.15, 1.0);
		ev.velocity = static_cast<std::uint8_t>(std::llround(velNorm * 127.0));
		res.notes.push_back(ev);

		if (options.includePitchBend && !b.pitchTraceCents.empty())
		{
			const std::size_t n = b.pitchTraceCents.size();
			for (std::size_t i = 0; i < n; ++i)
			{
				const double frac = (n > 1) ? (static_cast<double>(i) / static_cast<double>(n - 1)) : 0.0;
				const double cents = b.fineCents + (b.pitchTraceCents[i] - b.detectedCentsOffset) * (b.pitchModPercent / 100.0);
				const double normBend = clampDouble(cents / pbRangeCents, -1.0, 1.0);
				MidiPitchBendEvent pb;
				pb.timeSec = startSec + frac * ev.durationSec;
				pb.bendValue14Bit = std::max(0, std::min(16383, static_cast<int>(std::llround(8192.0 + normBend * 8191.0))));
				res.pitchBends.push_back(pb);
			}
		}
	}
	return res;
}

std::vector<float> PitchCraftDsp::renderEditedAudio() const
{
	if (m_buffer.empty())
	{
		return {};
	}
	std::vector<float> out(m_buffer.size(), 0.0f);

	// Global Sound Editor tone/dynamics scalars
	const double airLin = dbToLinear(m_soundParams.brillianceAirDb * 0.35 + m_soundParams.highContourDb * 0.25);
	const double lowLin = dbToLinear(m_soundParams.lowContourDb * 0.25);
	const double emphasisLin = 1.0 + (m_soundParams.emphasis / 200.0);
	const double synthMix = m_soundParams.synthesisBlend / 100.0;

	double avgHarmDb = 0.0;
	for (double h : m_soundParams.harmonicGainsDb)
	{
		avgHarmDb += h;
	}
	avgHarmDb /= static_cast<double>(m_soundParams.harmonicGainsDb.size());
	const double harmLin = dbToLinear(avgHarmDb * 0.4);

	for (const auto& b : m_blobs)
	{
		if (b.muted || b.endSample <= b.startSample)
		{
			continue;
		}
		const double semiShift = static_cast<double>(b.targetMidiNote - b.detectedMidiNote) + (b.fineCents / 100.0);
		const double pitchRatio = std::pow(2.0, semiShift / 12.0);
		double gain = dbToLinear(b.gainDb + (b.isSibilant ? b.sibilanceDb : 0.0)) * emphasisLin * harmLin;
		// Subtle low/high contour balance
		gain *= (b.targetMidiNote < 60) ? lowLin : airLin;

		const std::size_t inLen = b.endSample - b.startSample;
		const std::size_t outLen = std::max<std::size_t>(1, static_cast<std::size_t>(std::llround(static_cast<double>(inLen) * b.timeStretch)));
		const std::size_t fadeIn = static_cast<std::size_t>(std::llround(b.fadeInMs * 0.001 * m_sampleRate));
		const std::size_t fadeOut = static_cast<std::size_t>(std::llround(b.fadeOutMs * 0.001 * m_sampleRate));
		const double dynExp = 1.0 - (m_soundParams.dynamics / 250.0);
		const double fundamentalFreq = midiToFreq(static_cast<double>(b.targetMidiNote) + b.fineCents / 100.0, m_masterTuningHz);

		for (std::size_t i = 0; i < outLen; ++i)
		{
			const std::int64_t dstIdx = static_cast<std::int64_t>(b.startSample) + b.startOffsetSamples + static_cast<std::int64_t>(i);
			if (dstIdx < 0 || static_cast<std::size_t>(dstIdx) >= out.size())
			{
				continue;
			}
			const double srcPos = std::fmod(static_cast<double>(i) * (pitchRatio / b.timeStretch), static_cast<double>(inLen));
			const std::size_t i0 = b.startSample + std::min<std::size_t>(inLen - 1, static_cast<std::size_t>(srcPos));
			const std::size_t i1 = b.startSample + std::min<std::size_t>(inLen - 1, static_cast<std::size_t>(srcPos) + 1);
			const double frac = srcPos - std::floor(srcPos);
			double sample = static_cast<double>(m_buffer[i0]) * (1.0 - frac) + static_cast<double>(m_buffer[i1]) * frac;

			// Soft harmonic synthesis blend
			if (synthMix > 0.001)
			{
				const double t = static_cast<double>(i) / m_sampleRate;
				const double synth = 0.35 * std::sin(2.0 * kPi * fundamentalFreq * t);
				sample = sample * (1.0 - synthMix) + synth * synthMix;
			}

			// Dynamics contour shaping
			if (std::abs(m_soundParams.dynamics) > 0.5)
			{
				const double sgn = (sample >= 0.0) ? 1.0 : -1.0;
				sample = sgn * std::pow(std::abs(sample) + 1e-12, dynExp);
			}

			double env = 1.0;
			if (fadeIn > 0 && i < fadeIn)
			{
				env *= static_cast<double>(i) / static_cast<double>(fadeIn);
			}
			if (fadeOut > 0 && i + fadeOut > outLen)
			{
				env *= static_cast<double>(outLen - i) / static_cast<double>(fadeOut);
			}
			out[static_cast<std::size_t>(dstIdx)] += static_cast<float>(sample * gain * env);
		}
	}

	return out;
}

} // namespace lmms::pitchcraft

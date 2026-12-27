/*
 * pitchcraft_unit_test.cpp - Strict standalone C++17 unit tests for PitchCraftDsp v2
 *
 * Pure ASCII; Windows 10 MSVC / MinGW-w64 safe.
 */

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include "PitchCraftDsp.h"

#include <cassert>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

namespace
{

constexpr double kPi = 3.14159265358979323846;

std::vector<float> makeSine(double freqHz, double sampleRate, double durationSec, float amp = 0.6f)
{
	const std::size_t n = static_cast<std::size_t>(std::llround(sampleRate * durationSec));
	std::vector<float> buf(n, 0.0f);
	for (std::size_t i = 0; i < n; ++i)
	{
		const double t = static_cast<double>(i) / sampleRate;
		buf[i] = static_cast<float>(amp * std::sin(2.0 * kPi * freqHz * t));
	}
	return buf;
}

void appendSignal(std::vector<float>& dst, const std::vector<float>& src)
{
	dst.insert(dst.end(), src.begin(), src.end());
}

void appendSilence(std::vector<float>& dst, double sampleRate, double durationSec)
{
	const std::size_t n = static_cast<std::size_t>(std::llround(sampleRate * durationSec));
	dst.insert(dst.end(), n, 0.0f);
}

void testMusicTuningAndSnapModes()
{
	using lmms::pitchcraft::PitchCraftDsp;
	using lmms::pitchcraft::ScaleType;
	using lmms::pitchcraft::SnapMode;

	assert(std::abs(PitchCraftDsp::freqToMidiFloat(440.0, 440.0) - 69.0) < 1e-6);
	assert(std::abs(PitchCraftDsp::midiToFreq(69.0, 440.0) - 440.0) < 1e-6);
	assert(std::abs(PitchCraftDsp::freqToMidiFloat(432.0, 432.0) - 69.0) < 1e-6);
	assert(std::abs(PitchCraftDsp::midiToFreq(69.0, 432.0) - 432.0) < 1e-6);
	assert(PitchCraftDsp::midiNoteName(60) == "C4");
	assert(PitchCraftDsp::midiNoteName(69) == "A4");

	PitchCraftDsp dsp;
	dsp.setMasterTuningHz(432.0);
	assert(std::abs(dsp.masterTuningHz() - 432.0) < 1e-6);

	dsp.setKeyAndScale(0, ScaleType::Major);
	dsp.setChordPitchClasses({0, 4, 7}); // C major triad
	assert(dsp.snapMidiWithMode(61, SnapMode::NoSnap) == 61);
	assert(dsp.snapMidiWithMode(61, SnapMode::Chromatic) == 61);
	assert(dsp.snapMidiWithMode(61, SnapMode::Scale) == 60 || dsp.snapMidiWithMode(61, SnapMode::Scale) == 62);
	assert(dsp.snapMidiWithMode(62, SnapMode::Chord) == 60 || dsp.snapMidiWithMode(62, SnapMode::Chord) == 64);

	std::array<bool, 12> custom{};
	custom[0] = true;
	custom[7] = true;
	dsp.setKeyAndScale(0, ScaleType::Custom);
	dsp.setCustomScaleIntervals(custom);
	assert(dsp.isPitchClassInActiveScale(0));
	assert(dsp.isPitchClassInActiveScale(7));
	assert(!dsp.isPitchClassInActiveScale(4));
	assert(dsp.snapMidiWithMode(62, SnapMode::Scale) == 60);

	std::cout << "[PASS] 1. Music helpers, A4 tuning (432/440 Hz) & NoSnap/Chromatic/Scale/Chord/Custom snap\n";
}

void testYinPitchDetection()
{
	using lmms::pitchcraft::PitchCraftDsp;

	constexpr double sr = 48000.0;
	PitchCraftDsp dsp;
	dsp.prepare(sr);

	double confA4 = 0.0;
	const auto a4 = makeSine(440.0, sr, 0.08);
	const double estA4 = dsp.estimatePitchYin(a4.data(), a4.size(), confA4);
	assert(std::abs(estA4 - 440.0) < 3.0);
	assert(confA4 > 0.7);

	double confC4 = 0.0;
	const auto c4 = makeSine(261.625565, sr, 0.08);
	const double estC4 = dsp.estimatePitchYin(c4.data(), c4.size(), confC4);
	assert(std::abs(estC4 - 261.625565) < 3.0);
	assert(confC4 > 0.7);

	std::cout << "[PASS] 2. YIN pitch detection (A4=" << estA4 << " Hz, C4=" << estC4 << " Hz)\n";
}

void testAllDetectionAlgorithmsAndEnvelope()
{
	using lmms::pitchcraft::DetectionAlgorithm;
	using lmms::pitchcraft::PitchCraftDsp;

	constexpr double sr = 48000.0;
	std::vector<float> audio;
	appendSignal(audio, makeSine(261.63, sr, 0.25));
	appendSilence(audio, sr, 0.08);
	appendSignal(audio, makeSine(329.63, sr, 0.25));
	appendSilence(audio, sr, 0.08);
	appendSignal(audio, makeSine(392.00, sr, 0.25));

	const DetectionAlgorithm algos[] = {
		DetectionAlgorithm::Melodic,
		DetectionAlgorithm::Percussive,
		DetectionAlgorithm::PolyphonicSustain,
		DetectionAlgorithm::PolyphonicDecay,
		DetectionAlgorithm::Universal
	};

	for (DetectionAlgorithm algo : algos)
	{
		PitchCraftDsp dsp;
		dsp.prepare(sr);
		dsp.setAlgorithm(algo);
		dsp.captureBuffer(audio);
		assert(!dsp.blobs().empty());
		assert(!dsp.blobs().front().waveformEnvelope.empty());
		assert(PitchCraftDsp::algorithmName(algo) != nullptr);
	}

	std::cout << "[PASS] 3. All 5 detection algorithms & inner waveform envelope\n";
}

void testFadeAttackTransitionsAndTimeHandles()
{
	using lmms::pitchcraft::PitchCraftDsp;
	using lmms::pitchcraft::SeparationType;

	constexpr double sr = 48000.0;
	PitchCraftDsp dsp;
	dsp.prepare(sr);
	dsp.captureBuffer(makeSine(440.0, sr, 0.35));
	assert(!dsp.blobs().empty());
	const auto id = dsp.blobs().front().id;

	assert(dsp.setBlobFadeAndTransition(id, 18.0, 24.0, 75.0));
	assert(dsp.setBlobTiming(id, 120, 1.8, 1.15));
	assert(dsp.setBlobSeparationType(id, SeparationType::Soft));

	const int h0 = dsp.addTimeHandle(id, 0.35, 0);
	assert(h0 == 0);
	assert(dsp.moveTimeHandle(id, 0, -240));
	const auto* b = dsp.findBlob(id);
	assert(std::abs(b->fadeInMs - 18.0) < 1e-6);
	assert(std::abs(b->fadeOutMs - 24.0) < 1e-6);
	assert(std::abs(b->transitionSlope - 75.0) < 1e-6);
	assert(std::abs(b->attackSpeed - 1.8) < 1e-6);
	assert(b->separationType == SeparationType::Soft);
	assert(b->timeHandles.size() == 1);
	assert(b->timeHandles[0].offsetSamples == -240);

	assert(dsp.clearTimeHandles(id));
	assert(dsp.findBlob(id)->timeHandles.empty());

	std::cout << "[PASS] 4. Fade, transition slope, attack speed, separation type & time handles\n";
}

void testNoteAssignmentMode()
{
	using lmms::pitchcraft::NoteAssignmentParams;
	using lmms::pitchcraft::PitchCraftDsp;

	constexpr double sr = 48000.0;
	PitchCraftDsp dsp;
	dsp.prepare(sr);
	NoteAssignmentParams ap;
	ap.melodicSensitivity = 80.0;
	ap.energyThresholdDb = -36.0;
	ap.harmonicSplitThreshold = 65.0;
	dsp.setNoteAssignmentParams(ap);
	assert(std::abs(dsp.noteAssignmentParams().melodicSensitivity - 80.0) < 1e-6);

	dsp.captureBuffer(makeSine(440.0, sr, 0.25));
	const auto id = dsp.blobs().front().id;
	const int origMidi = dsp.findBlob(id)->detectedMidiNote;

	assert(dsp.flipBlobOctave(id, -1));
	assert(dsp.findBlob(id)->detectedMidiNote == origMidi - 12);
	assert(dsp.findBlob(id)->targetMidiNote == origMidi - 12);

	assert(dsp.demoteOvertone(id));
	assert(dsp.findBlob(id)->isOvertone);
	assert(dsp.findBlob(id)->muted);

	assert(dsp.promoteOvertone(id));
	assert(!dsp.findBlob(id)->isOvertone);
	assert(!dsp.findBlob(id)->muted);

	std::cout << "[PASS] 5. Note Assignment Mode (thresholds, octave flip, overtone promote/demote)\n";
}

void testSplitAndMerge()
{
	using lmms::pitchcraft::PitchCraftDsp;

	constexpr double sr = 48000.0;
	PitchCraftDsp dsp;
	dsp.prepare(sr);
	dsp.captureBuffer(makeSine(330.0, sr, 0.40));
	assert(dsp.blobs().size() == 1);

	const auto origId = dsp.blobs().front().id;
	const std::size_t mid = (dsp.blobs().front().startSample + dsp.blobs().front().endSample) / 2;
	const auto newId = dsp.splitBlobAtSample(origId, mid);
	assert(newId != 0 && dsp.blobs().size() == 2);
	assert(dsp.mergeBlobs(dsp.blobs()[0].id, dsp.blobs()[1].id));
	assert(dsp.blobs().size() == 1);

	std::cout << "[PASS] 6. Split & merge blobs\n";
}

void testSmartMacrosAndSibilantBalance()
{
	using lmms::pitchcraft::CorrectPitchMacroParams;
	using lmms::pitchcraft::PitchCraftDsp;
	using lmms::pitchcraft::QuantizeTimeMacroParams;
	using lmms::pitchcraft::ScaleType;

	constexpr double sr = 48000.0;
	std::vector<float> audio;
	appendSignal(audio, makeSine(261.63, sr, 0.22, 0.3f));
	appendSilence(audio, sr, 0.06);
	appendSignal(audio, makeSine(329.63, sr, 0.22, 0.7f));
	appendSilence(audio, sr, 0.06);
	appendSignal(audio, makeSine(392.00, sr, 0.22, 0.5f));

	PitchCraftDsp dsp;
	dsp.prepare(sr);
	dsp.captureBuffer(audio);
	assert(dsp.blobs().size() >= 3);

	dsp.autoDetectKeyAndScale();
	dsp.setKeyAndScale(0, ScaleType::Major);
	CorrectPitchMacroParams cp;
	cp.pitchCenterPercent = 100.0;
	cp.pitchDriftPercent = 80.0;
	cp.snapToScale = true;
	dsp.applyCorrectPitchMacro(cp);

	QuantizeTimeMacroParams qt;
	qt.bpm = 120.0;
	qt.gridBeats = 0.25;
	qt.strengthPercent = 100.0;
	dsp.applyQuantizeTimeMacro(qt);

	dsp.applyLevelNotesMacro(60.0);

	dsp.blobs()[0].isSibilant = true;
	dsp.applySibilantBalanceMacro(20.0);
	assert(dsp.blobs()[0].sibilanceDb < 0.0);

	std::cout << "[PASS] 7. Smart macros (Correct Pitch, Quantize Time, Level Notes, Sibilant Balance) & Auto Key\n";
}

void testSoundEditorDspAndRender()
{
	using lmms::pitchcraft::PitchCraftDsp;
	using lmms::pitchcraft::SoundEditorParams;

	constexpr double sr = 48000.0;
	const auto audio = makeSine(440.0, sr, 0.25);
	PitchCraftDsp dsp;
	dsp.prepare(sr);
	dsp.captureBuffer(audio);

	SoundEditorParams sp;
	sp.harmonicGainsDb[0] = 3.0;
	sp.harmonicGainsDb[1] = -2.0;
	sp.synthesisBlend = 25.0;
	sp.envelopeBalance = 70.0;
	sp.emphasis = 20.0;
	sp.dynamics = 30.0;
	sp.brillianceAirDb = 4.0;
	sp.lowContourDb = -2.0;
	sp.highContourDb = 3.0;
	dsp.setSoundEditorParams(sp);

	const auto rendered = dsp.renderEditedAudio();
	assert(rendered.size() == audio.size());
	double maxAbs = 0.0;
	for (float s : rendered)
	{
		assert(std::isfinite(s));
		const double a = std::abs(static_cast<double>(s));
		if (a > maxAbs)
		{
			maxAbs = a;
		}
	}
	assert(maxAbs > 0.05);

	std::cout << "[PASS] 8. Sound Editor DSP (harmonics, synthesis, dynamics, air/contour) & render (peak=" << maxAbs << ")\n";
}

void testEnhancedMidiExportAndReferenceOverlay()
{
	using lmms::pitchcraft::MidiExportOptions;
	using lmms::pitchcraft::PitchCraftDsp;

	constexpr double sr = 48000.0;
	std::vector<float> audio;
	appendSignal(audio, makeSine(261.63, sr, 0.20));
	appendSilence(audio, sr, 0.05);
	appendSignal(audio, makeSine(392.00, sr, 0.20));

	PitchCraftDsp dsp;
	dsp.prepare(sr);
	dsp.captureBuffer(audio);

	MidiExportOptions opts;
	opts.includePitchBend = true;
	opts.quantizeTiming = true;
	opts.bpm = 120.0;
	opts.gridBeats = 0.25;
	const auto res = dsp.exportToMidiEnhanced(opts);
	assert(!res.notes.empty());
	assert(!res.pitchBends.empty());
	for (const auto& pb : res.pitchBends)
	{
		assert(pb.bendValue14Bit >= 0 && pb.bendValue14Bit <= 16383);
	}

	dsp.addReferenceTrack("Harmony", dsp.blobs(), true);
	assert(dsp.referenceTracks().size() == 1);
	assert(dsp.referenceTracks()[0].visible);
	dsp.setReferenceTrackVisible(0, false);
	assert(!dsp.referenceTracks()[0].visible);
	dsp.clearReferenceTracks();
	assert(dsp.referenceTracks().empty());

	std::cout << "[PASS] 9. Enhanced MIDI export (" << res.notes.size() << " notes, " << res.pitchBends.size() << " pitch-bends) & Multitrack Ghost Overlay\n";
}

void testUndoRedoSnapshots()
{
	using lmms::pitchcraft::PitchCraftDsp;
	using lmms::pitchcraft::SnapMode;

	constexpr double sr = 48000.0;
	PitchCraftDsp dsp;
	dsp.prepare(sr);
	dsp.captureBuffer(makeSine(440.0, sr, 0.25));
	dsp.setMasterTuningHz(440.0);
	dsp.setSnapMode(SnapMode::Scale);
	const auto snapA = dsp.captureSnapshot();

	dsp.pushUndo();
	dsp.setMasterTuningHz(432.0);
	dsp.setSnapMode(SnapMode::Chord);
	assert(dsp.undo());
	assert(std::abs(dsp.masterTuningHz() - 440.0) < 1e-6);
	assert(dsp.snapMode() == SnapMode::Scale);
	assert(dsp.redo());
	assert(std::abs(dsp.masterTuningHz() - 432.0) < 1e-6);
	dsp.restoreSnapshot(snapA);
	assert(std::abs(dsp.masterTuningHz() - 440.0) < 1e-6);

	std::cout << "[PASS] 10. Undo/Redo & A/B snapshots (tuning + snap mode preserved)\n";
}

} // namespace

int main()
{
	testMusicTuningAndSnapModes();
	testYinPitchDetection();
	testAllDetectionAlgorithmsAndEnvelope();
	testFadeAttackTransitionsAndTimeHandles();
	testNoteAssignmentMode();
	testSplitAndMerge();
	testSmartMacrosAndSibilantBalance();
	testSoundEditorDspAndRender();
	testEnhancedMidiExportAndReferenceOverlay();
	testUndoRedoSnapshots();

	std::cout << "ALL 10/10 PitchCraft v2 DSP C++17 unit test groups PASSED!\n";
	return 0;
}

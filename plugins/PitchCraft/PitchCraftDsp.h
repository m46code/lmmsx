/*
 * PitchCraftDsp.h - Clean-room C++17 pitch-and-time correction engine (v2)
 *
 * Original implementation inspired by modern surgical vocal/audio pitch editors.
 * Zero proprietary Celemony/Melodyne code, binaries, or trademarked assets.
 * Zero Qt / LMMS dependency; Windows 10 MSVC / MinGW-w64 safe.
 */

#ifndef LMMS_PITCHCRAFT_DSP_H
#define LMMS_PITCHCRAFT_DSP_H

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace lmms::pitchcraft
{

enum class DetectionAlgorithm : int
{
	Melodic = 0,          // Monophonic vocal / lead
	Percussive,           // Drum / unpitched timing
	PolyphonicSustain,    // Chords / sustained harmonic tracking
	PolyphonicDecay,      // Plucked / decaying polyphonic material
	Universal             // Time / pitch without note split
};

enum class ScaleType : int
{
	Chromatic = 0,
	Major,
	Minor,
	HarmonicMinor,
	Dorian,
	MinorPentatonic,
	Custom
};

enum class SnapMode : int
{
	NoSnap = 0,
	Chromatic,
	Scale,
	Chord
};

enum class SeparationType : int
{
	Hard = 0,
	Soft
};

struct TimeHandle
{
	double normalizedPos = 0.5;        // 0..1 inside blob
	std::int64_t offsetSamples = 0;    // relative timing shift of anchor
};

struct NoteAssignmentParams
{
	double melodicSensitivity = 50.0;      // 0..100
	double energyThresholdDb = -42.0;      // -60..-6 dB
	double harmonicSplitThreshold = 50.0;  // 0..100
};

struct SoundEditorParams
{
	std::array<double, 12> harmonicGainsDb{{0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}};
	double synthesisBlend = 0.0;   // 0..100% soft harmonic synthesis blend
	double envelopeBalance = 50.0; // 0 = attack focus, 50 = neutral, 100 = sustain
	double emphasis = 0.0;         // -100..+100%
	double dynamics = 0.0;         // -100..+100%
	double brillianceAirDb = 0.0;  // -12..+12 dB
	double lowContourDb = 0.0;     // -12..+12 dB
	double highContourDb = 0.0;    // -12..+12 dB
};

struct PitchFrame
{
	std::size_t samplePos = 0;
	double freqHz = 0.0;      // 0 = unvoiced
	double confidence = 0.0;  // 0..1
	double rms = 0.0;
	double zcr = 0.0;         // zero-crossing rate (sibilance indicator)
	bool sibilant = false;
};

struct NoteBlob
{
	std::uint32_t id = 0;
	std::size_t startSample = 0;
	std::size_t endSample = 0;
	int detectedMidiNote = 60;
	double detectedCentsOffset = 0.0;  // -50..+50 relative to detectedMidiNote
	double vibratoDepthCents = 0.0;    // fast modulation amplitude
	double driftCents = 0.0;           // slow intonation wander across blob
	bool isSibilant = false;
	bool isPercussive = false;
	bool isOvertone = false;           // demoted/assigned overtone flag
	double avgRms = 0.0;

	// Pitch trace inside the blob (relative cents from detectedMidiNote)
	std::vector<double> pitchTraceCents;
	// Normalized 0..1 inner waveform envelope for UI rendering
	std::vector<float> waveformEnvelope;

	// Editable pitch & tone parameters
	int targetMidiNote = 60;
	double fineCents = 0.0;            // -100..+100
	double pitchModPercent = 100.0;    // 0 = flat vibrato, 100 = original, 200 = exaggerated
	double pitchDriftPercent = 100.0;  // 0 = flat drift, 100 = original, 200 = enhanced
	double formantShiftSemi = 0.0;     // -12..+12 semitones
	double gainDb = 0.0;               // -24..+24 dB
	bool muted = false;
	double fadeInMs = 2.0;
	double fadeOutMs = 2.0;
	double transitionSlope = 50.0;     // 0 = sharp step, 100 = smooth glide
	double sibilanceDb = 0.0;          // -18..+18 dB relative balance

	// Timing parameters
	std::int64_t startOffsetSamples = 0;
	double attackSpeed = 1.0;          // 0.25..4.0
	double timeStretch = 1.0;          // 0.25..4.0
	SeparationType separationType = SeparationType::Hard;
	std::vector<TimeHandle> timeHandles;
};

struct ReferenceTrack
{
	std::string name;
	std::vector<NoteBlob> blobs;
	bool visible = true;
};

struct MidiNoteEvent
{
	int midiKey = 60;
	double startSec = 0.0;
	double durationSec = 0.0;
	std::uint8_t velocity = 100;
};

struct MidiPitchBendEvent
{
	double timeSec = 0.0;
	int bendValue14Bit = 8192; // 0..16383, center = 8192
};

struct MidiExportOptions
{
	bool includePitchBend = true;
	bool quantizeTiming = false;
	double bpm = 120.0;
	double gridBeats = 0.25;
	int pitchBendRangeSemi = 2;
};

struct MidiExportResult
{
	std::vector<MidiNoteEvent> notes;
	std::vector<MidiPitchBendEvent> pitchBends;
};

struct CorrectPitchMacroParams
{
	double pitchCenterPercent = 100.0; // 0..100
	double pitchDriftPercent = 80.0;   // 0..100 reduction strength
	bool snapToScale = true;
};

struct QuantizeTimeMacroParams
{
	double bpm = 120.0;
	double gridBeats = 0.25;           // 0.25 = 16th note
	double strengthPercent = 100.0;    // 0..100
};

struct EngineSnapshot
{
	std::vector<NoteBlob> blobs;
	int rootPitchClass = 0;
	ScaleType scale = ScaleType::Chromatic;
	SnapMode snapMode = SnapMode::Scale;
	double masterTuningHz = 440.0;
	std::array<bool, 12> customScaleIntervals{{true, true, true, true, true, true, true, true, true, true, true, true}};
	std::vector<int> chordPitchClasses;
	DetectionAlgorithm algorithm = DetectionAlgorithm::Melodic;
	NoteAssignmentParams assignmentParams{};
	SoundEditorParams soundParams{};
};

class PitchCraftDsp
{
public:
	PitchCraftDsp();

	void prepare(double sampleRate);
	double sampleRate() const { return m_sampleRate; }

	void setAlgorithm(DetectionAlgorithm algo) { m_algorithm = algo; }
	DetectionAlgorithm algorithm() const { return m_algorithm; }

	void setKeyAndScale(int rootPitchClass, ScaleType scale);
	int rootPitchClass() const { return m_rootPitchClass; }
	ScaleType scale() const { return m_scale; }

	void setSnapMode(SnapMode mode) { m_snapMode = mode; }
	SnapMode snapMode() const { return m_snapMode; }

	void setMasterTuningHz(double hz);
	double masterTuningHz() const { return m_masterTuningHz; }

	void setCustomScaleIntervals(const std::array<bool, 12>& intervals);
	const std::array<bool, 12>& customScaleIntervals() const { return m_customScaleIntervals; }

	void setChordPitchClasses(const std::vector<int>& pitchClasses);
	const std::vector<int>& chordPitchClasses() const { return m_chordPitchClasses; }

	void setNoteAssignmentParams(const NoteAssignmentParams& params);
	const NoteAssignmentParams& noteAssignmentParams() const { return m_assignmentParams; }

	void setSoundEditorParams(const SoundEditorParams& params);
	const SoundEditorParams& soundEditorParams() const { return m_soundParams; }

	// Transfer / capture buffer and run automatic segmentation + analysis
	void captureBuffer(const std::vector<float>& monoAudio);
	void analyzeBuffer();

	const std::vector<float>& capturedBuffer() const { return m_buffer; }
	std::vector<NoteBlob>& blobs() { return m_blobs; }
	const std::vector<NoteBlob>& blobs() const { return m_blobs; }
	NoteBlob* findBlob(std::uint32_t blobId);
	const NoteBlob* findBlob(std::uint32_t blobId) const;

	// Multitrack reference ghost overlay
	void addReferenceTrack(const std::string& name, const std::vector<NoteBlob>& refBlobs, bool visible = true);
	void setReferenceTrackVisible(std::size_t index, bool visible);
	void clearReferenceTracks();
	const std::vector<ReferenceTrack>& referenceTracks() const { return m_referenceTracks; }

	// Pitch & music helpers (with customizable A4 tuning reference)
	static double freqToMidiFloat(double freqHz, double a4Hz = 440.0);
	static double midiToFreq(double midiNote, double a4Hz = 440.0);
	static bool isPitchClassInScale(int pitchClass, int rootPitchClass, ScaleType scale);
	bool isPitchClassInActiveScale(int pitchClass) const;
	bool isPitchClassInActiveChord(int pitchClass) const;
	static int snapMidiToScale(int midiNote, int rootPitchClass, ScaleType scale);
	int snapMidiToChord(int midiNote) const;
	int snapMidiWithMode(int midiNote, SnapMode mode) const;
	static std::string keyScaleLabel(int rootPitchClass, ScaleType scale);
	static std::string midiNoteName(int midiNote);
	static const char* algorithmName(DetectionAlgorithm algo);
	static const char* snapModeName(SnapMode mode);

	// YIN-inspired monophonic pitch estimator on a single window
	double estimatePitchYin(const float* samples, std::size_t count, double& outConfidence) const;

	// Auto-detect key & scale from current blobs
	void autoDetectKeyAndScale();

	// Editing actions
	bool setBlobPitchCenter(std::uint32_t blobId, int targetMidiNote, double fineCents = 0.0, bool snapToScale = false);
	bool setBlobModulation(std::uint32_t blobId, double modPercent);
	bool setBlobDrift(std::uint32_t blobId, double driftPercent);
	bool setBlobFormant(std::uint32_t blobId, double semitones);
	bool setBlobAmplitude(std::uint32_t blobId, double gainDb, bool muted, double sibilanceDb = 0.0);
	bool setBlobFadeAndTransition(std::uint32_t blobId, double fadeInMs, double fadeOutMs, double transitionSlope);
	bool setBlobTiming(std::uint32_t blobId, std::int64_t startOffsetSamples, double attackSpeed, double timeStretch);
	bool setBlobSeparationType(std::uint32_t blobId, SeparationType type);

	// Time handles inside long blobs
	int addTimeHandle(std::uint32_t blobId, double normalizedPos, std::int64_t offsetSamples = 0);
	bool moveTimeHandle(std::uint32_t blobId, std::size_t handleIndex, std::int64_t offsetSamples);
	bool clearTimeHandles(std::uint32_t blobId);

	// Note Assignment Mode actions
	bool flipBlobOctave(std::uint32_t blobId, int deltaOctaves);
	bool promoteOvertone(std::uint32_t blobId);
	bool demoteOvertone(std::uint32_t blobId);

	// Note Separation & Glue/Merge
	std::uint32_t splitBlobAtSample(std::uint32_t blobId, std::size_t splitSample);
	bool mergeBlobs(std::uint32_t firstBlobId, std::uint32_t secondBlobId);

	// Reset single blob or all blobs
	bool resetBlob(std::uint32_t blobId);
	void resetAllBlobs();

	// Smart Macros
	void applyCorrectPitchMacro(const CorrectPitchMacroParams& params);
	void applyQuantizeTimeMacro(const QuantizeTimeMacroParams& params);
	void applyLevelNotesMacro(double compressionPercent = 50.0); // 0..100
	void applySibilantBalanceMacro(double balancePercent = 50.0); // 0..100

	// Undo/Redo & A/B snapshot support
	EngineSnapshot captureSnapshot() const;
	void restoreSnapshot(const EngineSnapshot& snap);
	void pushUndo();
	bool undo();
	bool redo();
	bool canUndo() const { return !m_undoStack.empty(); }
	bool canRedo() const { return !m_redoStack.empty(); }

	// Export detected/edited blobs to MIDI note events (legacy & enhanced with pitch-bend)
	std::vector<MidiNoteEvent> exportToMidiNotes() const;
	MidiExportResult exportToMidiEnhanced(const MidiExportOptions& options) const;

	// Offline/block render of edited blobs back to audio
	std::vector<float> renderEditedAudio() const;

private:
	void analyzeMelodicOrUniversal();
	void analyzePercussive();
	void analyzePolyphonic();
	void computeBlobPitchStats(NoteBlob& blob, const std::vector<PitchFrame>& frames,
		std::size_t fStart, std::size_t fEnd) const;
	void computeBlobWaveformEnvelope(NoteBlob& blob, std::size_t bins = 32) const;

	double m_sampleRate = 48000.0;
	DetectionAlgorithm m_algorithm = DetectionAlgorithm::Melodic;
	int m_rootPitchClass = 0;
	ScaleType m_scale = ScaleType::Chromatic;
	SnapMode m_snapMode = SnapMode::Scale;
	double m_masterTuningHz = 440.0;
	std::array<bool, 12> m_customScaleIntervals{{true, true, true, true, true, true, true, true, true, true, true, true}};
	std::vector<int> m_chordPitchClasses{0, 4, 7}; // Default C major triad
	NoteAssignmentParams m_assignmentParams{};
	SoundEditorParams m_soundParams{};

	std::vector<float> m_buffer;
	std::vector<NoteBlob> m_blobs;
	std::vector<ReferenceTrack> m_referenceTracks;
	std::uint32_t m_nextBlobId = 1;
	std::vector<EngineSnapshot> m_undoStack;
	std::vector<EngineSnapshot> m_redoStack;
};

} // namespace lmms::pitchcraft

#endif // LMMS_PITCHCRAFT_DSP_H

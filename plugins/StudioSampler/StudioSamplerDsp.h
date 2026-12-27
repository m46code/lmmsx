/*
 * StudioSamplerDsp.h - Clean-room C++17 FL-style sampler DSP engine
 *
 * Zero Qt / LMMS dependency; Windows 10 MSVC / MinGW-w64 safe.
 */

#ifndef LMMS_STUDIO_SAMPLER_DSP_H
#define LMMS_STUDIO_SAMPLER_DSP_H

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include <cstddef>
#include <cstdint>
#include <vector>

namespace lmms::sampler
{

enum class FilterMode : int
{
	Off = 0,
	LowPass,
	BandPass,
	HighPass,
	Notch
};

enum class LfoShape : int
{
	Sine = 0,
	Triangle,
	Saw,
	Square,
	SampleAndHold
};

struct AdsrParams
{
	double attackMs = 5.0;
	double decayMs = 120.0;
	double sustain = 0.85;  // 0..1
	double releaseMs = 150.0;
};

struct LfoParams
{
	LfoShape shape = LfoShape::Sine;
	double rateHz = 2.0;
	bool tempoSync = false;
	double syncBeats = 1.0; // beats per cycle when tempoSync is true
	double amount = 0.0;    // 0..1
};

struct SamplerParams
{
	int rootNote = 60;           // MIDI C4
	int semitoneShift = 0;       // -24..+24
	double fineCents = 0.0;      // -100..+100
	double timeStretchRatio = 1.0; // 0.25..4.0

	// Trim / loop (normalized sample indices)
	std::size_t startSample = 0;
	std::size_t endSample = 0;
	bool loopEnabled = false;
	std::size_t loopStartSample = 0;
	std::size_t loopEndSample = 0;

	// Choke groups & polyphony
	int cutGroup = 0;      // 0 = disabled
	int cutByGroup = 0;    // 0 = disabled
	std::size_t maxPolyphony = 16;

	// Envelopes
	AdsrParams volEnv{};
	AdsrParams filterEnv{};
	AdsrParams pitchEnv{};
	AdsrParams modEnv{};
	LfoParams lfo{};

	// Built-in filter
	FilterMode filterMode = FilterMode::LowPass;
	double cutoffHz = 18000.0;
	double resonance = 0.707;
	double drive = 0.0; // 0..1
};

struct VoiceState
{
	bool active = false;
	int midiNote = 60;
	int cutGroup = 0;
	double velocity = 1.0;
	double phase = 0.0;
	double phaseInc = 1.0;
	bool releasing = false;
	double envTimeSec = 0.0;
	double relStartLevel = 1.0;
	double relTimeSec = 0.0;
	double lfoPhase = 0.0;
	double shValue = 0.0;
	double svfIc1 = 0.0;
	double svfIc2 = 0.0;
	std::uint64_t ageOrder = 0;
};

class StudioSamplerDsp
{
public:
	StudioSamplerDsp();

	void prepare(double sampleRate, double bpm = 120.0);
	void setBpm(double bpm);
	void loadSample(const std::vector<float>& monoSamples);
	const std::vector<float>& sampleBuffer() const { return m_samples; }

	void setParams(const SamplerParams& params);
	const SamplerParams& params() const { return m_params; }

	// Zero-crossing snap helper (searches +/- window around index)
	std::size_t snapToZeroCrossing(std::size_t index, std::size_t window = 128) const;

	// Precomputed sample FX (non-RT)
	void applyNormalize(float targetPeak = 0.99f);
	void applyReverse();
	void applyFadeIn(std::size_t lengthSamples);
	void applyFadeOut(std::size_t lengthSamples);
	void applySoftClipBoost(float drive = 2.0f);
	void applyTiltEq(double tiltDb); // -6..+6 dB

	// Voice control & rendering
	void noteOn(int midiNote, double velocity = 1.0);
	void noteOff(int midiNote);
	void allNotesOff();
	std::size_t activeVoiceCount() const;

	void processBlock(float* left, float* right, std::size_t frames);

private:
	double evalAdsr(const AdsrParams& env, const VoiceState& v) const;
	double evalLfo(VoiceState& v, double dt);
	double sampleInterpolated(double pos) const;
	double processFilter(VoiceState& v, double x, double cutoffHz);

	double m_sampleRate = 48000.0;
	double m_bpm = 120.0;
	SamplerParams m_params{};
	std::vector<float> m_samples;
	std::vector<VoiceState> m_voices;
	std::uint64_t m_voiceCounter = 0;
	std::uint32_t m_rngState = 0x12345678u;
};

} // namespace lmms::sampler

#endif // LMMS_STUDIO_SAMPLER_DSP_H

/*
 * SpectralQ4Dsp.h - clean-room C++17 64-bit dynamic/spectral parametric EQ DSP
 *                   closely mirroring modern surgical mastering EQ workflows.
 *
 * Original clean-room implementation for LMMS 1.3.0-alpha.2.
 * Zero Qt / LMMS dependency; MSVC and MinGW-w64 (Windows 10+) safe.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 */

#ifndef LMMS_SPECTRALQ4_DSP_H
#define LMMS_SPECTRALQ4_DSP_H

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include <array>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace lmms::spectralq4
{

constexpr std::size_t kMaxBands = 24;
constexpr std::size_t kMaxBiquadStages = 12;     // 12 * 12 dB/oct = 144 dB/oct (Brickwall)
constexpr std::size_t kFftSize = 1024;           // Radix-2 FFT size for analyzer
constexpr std::size_t kSpectrumBins = kFftSize / 2;
constexpr std::size_t kMaxLinearFirTaps = 513;   // Pre-allocated max FIR size (no RT allocs)

enum class FilterShape : int
{
	Bell = 0,
	LowShelf,
	HighShelf,
	LowCut,
	HighCut,
	Notch,
	BandPass,
	TiltShelf,
	FlatTilt,
	AllPass
};

enum class Slope : int
{
	dB6 = 0,
	dB12,
	dB18,
	dB24,
	dB30,
	dB36,
	dB48,
	dB72,
	dB96,
	Brickwall
};

enum class StereoPlacement : int
{
	Stereo = 0,
	Left,
	Right,
	Mid,
	Side
};

enum class ProcessingMode : int
{
	ZeroLatency = 0,
	NaturalPhase,
	LinearPhase
};

enum class LinearPhaseResolution : int
{
	Low = 0,
	Medium,
	High,
	VeryHigh,
	Maximum
};

enum class CharacterMode : int
{
	Clean = 0,
	Subtle,
	Warm
};

enum class QuickPreset : int
{
	Flat = 0,
	CleanSubCut,
	RiddimMetallicTame,
	PunchyKickSubPocket,
	VocalAirPresence,
	MasteringTilt
};

struct BandParams
{
	bool enabled = false;
	bool solo = false;
	bool muted = false;
	FilterShape shape = FilterShape::Bell;
	Slope slope = Slope::dB12;
	StereoPlacement placement = StereoPlacement::Stereo;
	double freqHz = 1000.0;
	double gainDb = 0.0;
	double q = 1.0;

	// Dynamic EQ
	bool dynamicEnabled = false;
	double dynamicRangeDb = 0.0;   // -30 .. +30 dB
	double dynamicThresholdDb = -18.0;
	bool dynamicAutoThreshold = true;
	double attackMs = 10.0;
	double releaseMs = 120.0;

	// Spectral Dynamics
	bool spectralEnabled = false;
	double spectralAmount = 0.5;   // 0 .. 1
	double spectralDensity = 0.5;  // 0 .. 1 selectivity / density
};

struct GlobalParams
{
	ProcessingMode mode = ProcessingMode::ZeroLatency;
	LinearPhaseResolution linearPhaseRes = LinearPhaseResolution::Medium;
	CharacterMode character = CharacterMode::Clean;
	bool autoGain = false;
	double gainScale = 1.0;        // 0.0 .. 2.0 proportional scaling of band gains
	bool phaseInvert = false;      // Global polarity invert
	double outputGainDb = 0.0;     // -36 .. +36 dB
	double outputPan = 0.0;        // -1.0 (L) .. +1.0 (R)
	double globalTiltDb = 0.0;     // -6 .. +6 dB adaptive tilt
	double harmonicExciter = 0.0;  // 0 .. 1
	bool bypassed = false;

	// Analyzer settings
	bool analyzerShowPre = true;
	bool analyzerShowPost = true;
	bool analyzerFreeze = false;
	double analyzerTiltDbPerOct = 4.5; // 0.0, 3.0, 4.5
	bool collisionHighlight = true;
};

struct DspSnapshot
{
	GlobalParams global{};
	std::array<BandParams, kMaxBands> bands{};
};

struct BiquadCoeffs
{
	double b0 = 1.0;
	double b1 = 0.0;
	double b2 = 0.0;
	double a1 = 0.0;
	double a2 = 0.0;
};

struct BiquadState
{
	double s1 = 0.0;
	double s2 = 0.0;

	void reset()
	{
		s1 = 0.0;
		s2 = 0.0;
	}

	double process(double x, const BiquadCoeffs& c)
	{
		const double y = c.b0 * x + s1;
		s1 = c.b1 * x - c.a1 * y + s2;
		s2 = c.b2 * x - c.a2 * y;
		return y;
	}
};

struct BandRuntime
{
	std::array<BiquadCoeffs, kMaxBiquadStages> coeffs{};
	std::array<BiquadState, kMaxBiquadStages> stateL{};
	std::array<BiquadState, kMaxBiquadStages> stateR{};
	std::size_t stageCount = 0;

	BiquadCoeffs detCoeffs{};
	BiquadState detStateL{};
	BiquadState detStateR{};
	double envelope = 0.0;
	double dynamicGainDb = 0.0;
	double lastEffectiveGainDb = 0.0;

	void reset()
	{
		for (auto& s : stateL) { s.reset(); }
		for (auto& s : stateR) { s.reset(); }
		detStateL.reset();
		detStateR.reset();
		envelope = 0.0;
		dynamicGainDb = 0.0;
		lastEffectiveGainDb = 0.0;
	}
};

class SpectralQ4Dsp
{
public:
	SpectralQ4Dsp();

	void prepare(double sampleRate);
	void reset();

	void setGlobalParams(const GlobalParams& params);
	const GlobalParams& globalParams() const { return m_global; }

	void setBandParams(std::size_t index, const BandParams& params);
	const BandParams& bandParams(std::size_t index) const { return m_bands[index]; }

	// Undo/Redo & A/B snapshot support
	DspSnapshot captureSnapshot() const;
	void restoreSnapshot(const DspSnapshot& snap);

	void applyQuickPreset(QuickPreset preset);
	void fitBandsFromSketchCurve(const std::vector<double>& freqsHz,
		const std::vector<double>& targetGainsDb,
		std::size_t maxBandsToUse = 8);

	// EQ Match helpers
	void captureReferenceSpectrum();
	bool hasReferenceSpectrum() const { return m_hasRefSpectrum; }
	void matchToReferenceSpectrum(std::size_t maxBandsToUse = 8);

	// Real-time safe block processing (zero heap allocations inside)
	void processBlock(float* left, float* right, std::size_t frames);

	// Exact frequency-response evaluation
	double computeBandMagnitudeDb(std::size_t index, double freqHz, bool includeDynamic = true) const;
	double computeCompositeMagnitudeDb(double freqHz, bool includeDynamic = true) const;
	double lastBandDynamicGainDb(std::size_t index) const;
	double autoGainCompensationDb() const { return m_autoGainCompDb; }

	// Output metering (dBFS)
	double outputPeakLeftDb() const { return m_outPeakLeftDb; }
	double outputPeakRightDb() const { return m_outPeakRightDb; }

	// Spectrum analyzer snapshots (dBFS, tilted & smoothed)
	const std::array<float, kSpectrumBins>& preSpectrumDb() const { return m_preSpectrumDb; }
	const std::array<float, kSpectrumBins>& postSpectrumDb() const { return m_postSpectrumDb; }
	const std::array<float, kSpectrumBins>& refSpectrumDb() const { return m_refSpectrumDb; }
	double binToFreqHz(std::size_t bin) const;

	// Piano display / note snapping helpers
	static int freqToMidiNote(double freqHz);
	static double midiNoteToFreq(int midiNote);
	static double snapFreqToMidiNote(double freqHz);

	// Helper names
	static const char* shapeName(FilterShape shape);
	static const char* slopeName(Slope slope);
	static const char* placementName(StereoPlacement placement);
	static const char* modeName(ProcessingMode mode);
	static const char* linearResName(LinearPhaseResolution res);
	static const char* characterName(CharacterMode character);
	static const char* presetName(QuickPreset preset);
	static int slopeDbPerOct(Slope slope);

	static double computeMaskingIndex(const std::array<float, kSpectrumBins>& aDb,
		const std::array<float, kSpectrumBins>& bDb,
		std::size_t startBin = 4,
		std::size_t endBin = kSpectrumBins);

private:
	void rebuildBandCoeffs(std::size_t index, double gainOverrideDb, bool useOverride);
	void rebuildAllCoeffs();
	void rebuildLinearPhaseKernel();
	std::size_t activeFirTapCount() const;
	void pushAnalyzerSamples(double preL, double preR, double postL, double postR);
	void updateSpectrums();

	double applyCharacter(double x) const;
	double applyExciter(double x, double& hpState);

	static std::size_t stageCountForSlope(Slope slope, FilterShape shape);
	static BiquadCoeffs makeBiquad(FilterShape shape, double freqHz, double q, double gainDb,
		double sampleRate, bool naturalPhase, bool firstOrderOnly = false);
	static double evalBiquadMagSq(const BiquadCoeffs& c, double omega);
	static void radix2Fft(std::array<std::complex<double>, kFftSize>& buf);

	double m_sampleRate = 44100.0;
	GlobalParams m_global{};
	std::array<BandParams, kMaxBands> m_bands{};
	std::array<BandRuntime, kMaxBands> m_runtime{};

	// Auto-gain, metering & tilt/exciter state
	double m_inRmsSq = 0.0;
	double m_outRmsSq = 0.0;
	double m_autoGainLinear = 1.0;
	double m_autoGainCompDb = 0.0;
	double m_outPeakLeftDb = -96.0;
	double m_outPeakRightDb = -96.0;
	double m_exciterStateL = 0.0;
	double m_exciterStateR = 0.0;
	BiquadCoeffs m_tiltCoeffs{};
	BiquadState m_tiltStateL{};
	BiquadState m_tiltStateR{};

	// Linear-phase FIR kernel (pre-allocated up to kMaxLinearFirTaps)
	std::array<double, kMaxLinearFirTaps> m_firKernel{};
	std::array<double, kMaxLinearFirTaps> m_firBufL{};
	std::array<double, kMaxLinearFirTaps> m_firBufR{};
	std::size_t m_firPos = 0;
	std::size_t m_firActiveTaps = 129;
	bool m_firDirty = true;

	// Analyzer ring buffer & reference spectrum (EQ Match)
	std::array<double, kFftSize> m_preRing{};
	std::array<double, kFftSize> m_postRing{};
	std::array<double, kFftSize> m_hannWindow{};
	std::array<std::complex<double>, kFftSize> m_fftWork{};
	std::array<float, kSpectrumBins> m_preSpectrumDb{};
	std::array<float, kSpectrumBins> m_postSpectrumDb{};
	std::array<float, kSpectrumBins> m_refSpectrumDb{};
	bool m_hasRefSpectrum = false;
	std::size_t m_ringPos = 0;
	std::size_t m_samplesSinceFft = 0;
};

} // namespace lmms::spectralq4

#endif // LMMS_SPECTRALQ4_DSP_H

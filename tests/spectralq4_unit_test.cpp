#include "SpectralQ4Dsp.h"

#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

using namespace lmms::spectralq4;

namespace
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kSampleRate = 48000.0;

void fillSine(std::vector<float>& bufL, std::vector<float>& bufR, double freqHz, float amp)
{
	for (std::size_t i = 0; i < bufL.size(); ++i)
	{
		const float s = amp * static_cast<float>(std::sin(2.0 * kPi * freqHz * static_cast<double>(i) / kSampleRate));
		bufL[i] = s;
		bufR[i] = s;
	}
}

double rms(const std::vector<float>& buf, std::size_t start = 0)
{
	double acc = 0.0;
	const std::size_t count = buf.size() - start;
	for (std::size_t i = start; i < buf.size(); ++i)
	{
		acc += static_cast<double>(buf[i]) * static_cast<double>(buf[i]);
	}
	return std::sqrt(acc / static_cast<double>(count));
}

bool allFinite(const std::vector<float>& buf)
{
	for (float x : buf)
	{
		if (!std::isfinite(x))
		{
			return false;
		}
	}
	return true;
}
} // namespace

int main()
{
	int passed = 0;

	// 1. Bell accuracy at center frequency (+6 dB)
	{
		SpectralQ4Dsp dsp;
		dsp.prepare(kSampleRate);
		BandParams bp;
		bp.enabled = true;
		bp.shape = FilterShape::Bell;
		bp.freqHz = 1000.0;
		bp.gainDb = 6.0;
		bp.q = 1.2;
		dsp.setBandParams(0, bp);

		const double magCenter = dsp.computeBandMagnitudeDb(0, 1000.0, true);
		assert(std::abs(magCenter - 6.0) < 0.2);
		const double magLow = dsp.computeBandMagnitudeDb(0, 50.0, true);
		assert(std::abs(magLow) < 0.3);
		++passed;
	}

	// 2. LowCut steepness from 6 dB/oct through 96 dB/oct and Brickwall (no NaNs/Infs)
	{
		double prevAtten = 0.0;
		for (auto sl : {Slope::dB6, Slope::dB12, Slope::dB24, Slope::dB48, Slope::dB96, Slope::Brickwall})
		{
			SpectralQ4Dsp dsp;
			dsp.prepare(kSampleRate);
			BandParams bp;
			bp.enabled = true;
			bp.shape = FilterShape::LowCut;
			bp.slope = sl;
			bp.freqHz = 200.0;
			bp.q = 0.707;
			dsp.setBandParams(0, bp);

			const double magBelow = dsp.computeBandMagnitudeDb(0, 50.0, false);
			assert(std::isfinite(magBelow));
			assert(magBelow < -5.0);
			assert(magBelow <= prevAtten + 1.0); // monotonically steeper cut
			prevAtten = magBelow;
		}
		++passed;
	}

	// 3. All 10 filter shapes stable under audio processing
	{
		for (int s = 0; s <= static_cast<int>(FilterShape::AllPass); ++s)
		{
			SpectralQ4Dsp dsp;
			dsp.prepare(kSampleRate);
			BandParams bp;
			bp.enabled = true;
			bp.shape = static_cast<FilterShape>(s);
			bp.freqHz = 800.0;
			bp.gainDb = 4.5;
			bp.q = 1.0;
			dsp.setBandParams(0, bp);

			std::vector<float> l(512), r(512);
			fillSine(l, r, 800.0, 0.4f);
			dsp.processBlock(l.data(), r.data(), l.size());
			assert(allFinite(l) && allFinite(r));
		}
		++passed;
	}

	// 4. Mid / Side routing isolation
	{
		SpectralQ4Dsp dsp;
		dsp.prepare(kSampleRate);
		BandParams bp;
		bp.enabled = true;
		bp.shape = FilterShape::Bell;
		bp.placement = StereoPlacement::Side;
		bp.freqHz = 1000.0;
		bp.gainDb = -18.0;
		bp.q = 1.0;
		dsp.setBandParams(0, bp);

		// Pure mono signal (Side == 0) should be unaffected by a Side-only cut
		std::vector<float> l(1024), r(1024);
		fillSine(l, r, 1000.0, 0.5f);
		const double inRms = rms(l, 256);
		dsp.processBlock(l.data(), r.data(), l.size());
		const double outRms = rms(l, 256);
		assert(std::abs(outRms - inRms) < 0.02);
		++passed;
	}

	// 5. Dynamic EQ & Spectral Dynamics (including spectralDensity) gain reduction on loud bursts
	{
		SpectralQ4Dsp dsp;
		dsp.prepare(kSampleRate);
		BandParams bp;
		bp.enabled = true;
		bp.shape = FilterShape::Bell;
		bp.freqHz = 1000.0;
		bp.gainDb = 0.0;
		bp.q = 1.5;
		bp.dynamicEnabled = true;
		bp.dynamicRangeDb = -12.0;
		bp.dynamicAutoThreshold = false;
		bp.dynamicThresholdDb = -24.0;
		bp.spectralEnabled = true;
		bp.spectralAmount = 0.7;
		bp.spectralDensity = 0.85;
		dsp.setBandParams(0, bp);

		std::vector<float> l(4096), r(4096);
		fillSine(l, r, 1000.0, 0.8f);
		dsp.processBlock(l.data(), r.data(), l.size());
		assert(allFinite(l) && allFinite(r));
		assert(dsp.lastBandDynamicGainDb(0) < -1.0);
		++passed;
	}

	// 6. Processing modes (Zero Latency, Natural Phase, Linear Phase) & Character modes
	{
		for (auto mode : {ProcessingMode::ZeroLatency, ProcessingMode::NaturalPhase, ProcessingMode::LinearPhase})
		{
			for (auto ch : {CharacterMode::Clean, CharacterMode::Subtle, CharacterMode::Warm})
			{
				SpectralQ4Dsp dsp;
				dsp.prepare(kSampleRate);
				GlobalParams g;
				g.mode = mode;
				g.character = ch;
				g.harmonicExciter = 0.25;
				dsp.setGlobalParams(g);
				dsp.applyQuickPreset(QuickPreset::RiddimMetallicTame);

				std::vector<float> l(1024), r(1024);
				fillSine(l, r, 2400.0, 0.5f);
				dsp.processBlock(l.data(), r.data(), l.size());
				assert(allFinite(l) && allFinite(r));
			}
		}
		++passed;
	}

	// 7. Auto-Gain loudness compensation & EQ Sketch band fitting
	{
		SpectralQ4Dsp dsp;
		dsp.prepare(kSampleRate);
		GlobalParams g;
		g.autoGain = true;
		dsp.setGlobalParams(g);
		BandParams bp;
		bp.enabled = true;
		bp.shape = FilterShape::Bell;
		bp.freqHz = 1000.0;
		bp.gainDb = 12.0;
		bp.q = 1.0;
		dsp.setBandParams(0, bp);

		std::vector<float> l(4096), r(4096);
		fillSine(l, r, 1000.0, 0.25f);
		dsp.processBlock(l.data(), r.data(), l.size());
		assert(dsp.autoGainCompensationDb() < -1.0);

		dsp.fitBandsFromSketchCurve({30.0, 200.0, 1000.0, 8000.0}, {-18.0, 2.5, -3.0, 4.0}, 4);
		assert(dsp.bandParams(0).enabled && dsp.bandParams(0).shape == FilterShape::LowCut);
		assert(dsp.bandParams(3).enabled);
		++passed;
	}

	// 8. FFT analyzer updates & masking index sanity
	{
		SpectralQ4Dsp dsp;
		dsp.prepare(kSampleRate);
		std::vector<float> l(2048), r(2048);
		fillSine(l, r, 1000.0, 0.5f);
		dsp.processBlock(l.data(), r.data(), l.size());
		const double maskSelf = SpectralQ4Dsp::computeMaskingIndex(dsp.preSpectrumDb(), dsp.postSpectrumDb());
		assert(maskSelf > 0.7 && maskSelf <= 1.0);
		++passed;
	}

	// 9. Gain Scale, Phase Invert & Output Pan
	{
		SpectralQ4Dsp dsp;
		dsp.prepare(kSampleRate);
		BandParams bp;
		bp.enabled = true;
		bp.shape = FilterShape::Bell;
		bp.freqHz = 1000.0;
		bp.gainDb = 6.0;
		bp.q = 1.0;
		dsp.setBandParams(0, bp);

		GlobalParams g;
		g.gainScale = 0.5;
		dsp.setGlobalParams(g);
		assert(std::abs(dsp.computeBandMagnitudeDb(0, 1000.0, false) - 3.0) < 0.2);

		g.gainScale = 0.0;
		g.phaseInvert = true;
		g.outputPan = -1.0; // hard left
		dsp.setGlobalParams(g);
		dsp.reset();

		std::vector<float> l(256), r(256);
		fillSine(l, r, 1000.0, 0.5f);
		std::vector<float> origL = l;
		dsp.processBlock(l.data(), r.data(), l.size());
		assert(allFinite(l) && allFinite(r));
		// Check hard left muted right channel and inverted left polarity
		assert(rms(r, 0) < 0.01);
		assert(l[12] * origL[12] < 0.0f);
		++passed;
	}

	// 10. All Linear Phase resolutions & output peak metering
	{
		for (int res = 0; res <= static_cast<int>(LinearPhaseResolution::Maximum); ++res)
		{
			SpectralQ4Dsp dsp;
			dsp.prepare(kSampleRate);
			GlobalParams g;
			g.mode = ProcessingMode::LinearPhase;
			g.linearPhaseRes = static_cast<LinearPhaseResolution>(res);
			dsp.setGlobalParams(g);
			dsp.applyQuickPreset(QuickPreset::MasteringTilt);

			std::vector<float> l(1024), r(1024);
			fillSine(l, r, 440.0, 0.5f);
			dsp.processBlock(l.data(), r.data(), l.size());
			assert(allFinite(l) && allFinite(r));
			assert(dsp.outputPeakLeftDb() > -20.0 && dsp.outputPeakRightDb() > -20.0);
		}
		++passed;
	}

	// 11. Undo/Redo & A/B Snapshot capture/restore
	{
		SpectralQ4Dsp dsp;
		dsp.prepare(kSampleRate);
		BandParams bp;
		bp.enabled = true;
		bp.freqHz = 440.0;
		bp.gainDb = 5.0;
		dsp.setBandParams(0, bp);
		const DspSnapshot snapA = dsp.captureSnapshot();

		bp.freqHz = 2200.0;
		bp.gainDb = -7.0;
		dsp.setBandParams(0, bp);
		GlobalParams g = dsp.globalParams();
		g.phaseInvert = true;
		dsp.setGlobalParams(g);

		dsp.restoreSnapshot(snapA);
		assert(std::abs(dsp.bandParams(0).freqHz - 440.0) < 0.1);
		assert(std::abs(dsp.bandParams(0).gainDb - 5.0) < 0.1);
		assert(!dsp.globalParams().phaseInvert);
		++passed;
	}

	// 12. Analyzer Freeze, EQ Match & Piano note snapping
	{
		SpectralQ4Dsp dsp;
		dsp.prepare(kSampleRate);
		std::vector<float> l(2048), r(2048);
		fillSine(l, r, 1000.0, 0.5f);
		dsp.processBlock(l.data(), r.data(), l.size());

		dsp.captureReferenceSpectrum();
		assert(dsp.hasReferenceSpectrum());

		const auto frozenSpec = dsp.postSpectrumDb();
		GlobalParams g = dsp.globalParams();
		g.analyzerFreeze = true;
		dsp.setGlobalParams(g);
		std::vector<float> silL(2048, 0.0f), silR(2048, 0.0f);
		dsp.processBlock(silL.data(), silR.data(), silL.size());
		assert(dsp.postSpectrumDb() == frozenSpec);

		// EQ Match creates bands
		dsp.matchToReferenceSpectrum(6);
		int activeCount = 0;
		for (std::size_t i = 0; i < kMaxBands; ++i)
		{
			if (dsp.bandParams(i).enabled) { ++activeCount; }
		}
		assert(activeCount > 0);

		// Piano note snapping (A4 = MIDI 69 = 440 Hz)
		assert(SpectralQ4Dsp::freqToMidiNote(440.0) == 69);
		assert(std::abs(SpectralQ4Dsp::midiNoteToFreq(69) - 440.0) < 0.01);
		assert(std::abs(SpectralQ4Dsp::snapFreqToMidiNote(445.0) - 440.0) < 0.01);
		++passed;
	}

	std::cout << "ALL " << passed << "/12 SpectralQ4 DSP C++17 unit test groups PASSED!\n";
	return 0;
}

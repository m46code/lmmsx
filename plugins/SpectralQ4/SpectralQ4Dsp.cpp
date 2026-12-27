/*
 * SpectralQ4Dsp.cpp - clean-room C++17 64-bit dynamic/spectral EQ DSP
 *
 * Original clean-room implementation for LMMS 1.3.0-alpha.2.
 * Zero Qt / LMMS dependency; MSVC and MinGW-w64 (Windows 10+) safe.
 */

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include "SpectralQ4Dsp.h"

#include <algorithm>
#include <cmath>

namespace lmms::spectralq4
{

namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 2.0 * kPi;
constexpr double kMinFreqHz = 10.0;
constexpr double kMinGainDb = -36.0;
constexpr double kMaxGainDb = 36.0;
constexpr double kMinQ = 0.05;
constexpr double kMaxQ = 40.0;
constexpr double kEpsilon = 1.0e-12;

double dbToLin(double db)
{
	return std::pow(10.0, db / 20.0);
}

double linToDb(double lin)
{
	return 20.0 * std::log10(std::max(lin, kEpsilon));
}

double sanitizeSample(double x)
{
	if (!std::isfinite(x))
	{
		return 0.0;
	}
	return std::clamp(x, -16.0, 16.0);
}

} // namespace

SpectralQ4Dsp::SpectralQ4Dsp()
{
	for (std::size_t i = 0; i < kFftSize; ++i)
	{
		m_hannWindow[i] = 0.5 * (1.0 - std::cos(kTwoPi * static_cast<double>(i) / static_cast<double>(kFftSize - 1)));
	}
	m_preSpectrumDb.fill(-96.0f);
	m_postSpectrumDb.fill(-96.0f);
	m_refSpectrumDb.fill(-96.0f);
	m_firKernel.fill(0.0);
	m_firKernel[kMaxLinearFirTaps / 2] = 1.0;

	const std::array<double, 4> initFreqs{60.0, 250.0, 2000.0, 10000.0};
	for (std::size_t i = 0; i < initFreqs.size(); ++i)
	{
		m_bands[i].freqHz = initFreqs[i];
	}

	prepare(44100.0);
}

void SpectralQ4Dsp::prepare(double sampleRate)
{
	m_sampleRate = std::clamp(sampleRate, 8000.0, 384000.0);
	reset();
	rebuildAllCoeffs();
}

void SpectralQ4Dsp::reset()
{
	for (auto& r : m_runtime)
	{
		r.reset();
	}
	m_inRmsSq = 0.0;
	m_outRmsSq = 0.0;
	m_autoGainLinear = 1.0;
	m_autoGainCompDb = 0.0;
	m_outPeakLeftDb = -96.0;
	m_outPeakRightDb = -96.0;
	m_exciterStateL = 0.0;
	m_exciterStateR = 0.0;
	m_tiltStateL.reset();
	m_tiltStateR.reset();
	m_firBufL.fill(0.0);
	m_firBufR.fill(0.0);
	m_firPos = 0;
	m_preRing.fill(0.0);
	m_postRing.fill(0.0);
	m_ringPos = 0;
	m_samplesSinceFft = 0;
}

void SpectralQ4Dsp::setGlobalParams(const GlobalParams& params)
{
	const bool modeChanged = (params.mode != m_global.mode) || (params.linearPhaseRes != m_global.linearPhaseRes);
	const bool tiltChanged = (std::abs(params.globalTiltDb - m_global.globalTiltDb) > 1.0e-6);
	const bool scaleChanged = (std::abs(params.gainScale - m_global.gainScale) > 1.0e-6);

	m_global = params;
	m_global.globalTiltDb = std::clamp(m_global.globalTiltDb, -6.0, 6.0);
	m_global.harmonicExciter = std::clamp(m_global.harmonicExciter, 0.0, 1.0);
	m_global.outputGainDb = std::clamp(m_global.outputGainDb, -36.0, 36.0);
	m_global.outputPan = std::clamp(m_global.outputPan, -1.0, 1.0);
	m_global.gainScale = std::clamp(m_global.gainScale, 0.0, 2.0);
	m_global.analyzerTiltDbPerOct = std::clamp(m_global.analyzerTiltDbPerOct, 0.0, 6.0);

	if (modeChanged || tiltChanged || scaleChanged)
	{
		rebuildAllCoeffs();
	}
}

void SpectralQ4Dsp::setBandParams(std::size_t index, const BandParams& params)
{
	if (index >= kMaxBands)
	{
		return;
	}
	BandParams clamped = params;
	clamped.freqHz = std::clamp(clamped.freqHz, kMinFreqHz, m_sampleRate * 0.49);
	clamped.gainDb = std::clamp(clamped.gainDb, kMinGainDb, kMaxGainDb);
	clamped.q = std::clamp(clamped.q, kMinQ, kMaxQ);
	clamped.dynamicRangeDb = std::clamp(clamped.dynamicRangeDb, -30.0, 30.0);
	clamped.dynamicThresholdDb = std::clamp(clamped.dynamicThresholdDb, -60.0, 0.0);
	clamped.attackMs = std::clamp(clamped.attackMs, 0.2, 250.0);
	clamped.releaseMs = std::clamp(clamped.releaseMs, 5.0, 1000.0);
	clamped.spectralAmount = std::clamp(clamped.spectralAmount, 0.0, 1.0);
	clamped.spectralDensity = std::clamp(clamped.spectralDensity, 0.0, 1.0);

	m_bands[index] = clamped;
	rebuildBandCoeffs(index, clamped.gainDb * m_global.gainScale, false);
	m_firDirty = true;
}

DspSnapshot SpectralQ4Dsp::captureSnapshot() const
{
	return DspSnapshot{m_global, m_bands};
}

void SpectralQ4Dsp::restoreSnapshot(const DspSnapshot& snap)
{
	m_global = snap.global;
	m_bands = snap.bands;
	rebuildAllCoeffs();
}

void SpectralQ4Dsp::applyQuickPreset(QuickPreset preset)
{
	for (auto& b : m_bands)
	{
		b = BandParams{};
	}
	m_global.globalTiltDb = 0.0;
	m_global.harmonicExciter = 0.0;
	m_global.character = CharacterMode::Clean;
	m_global.gainScale = 1.0;

	auto enableBand = [this](std::size_t idx, FilterShape shape, Slope slope, double freq, double gain, double q,
		bool dyn = false, double dynRange = 0.0, bool spectral = false, double density = 0.5) {
		BandParams b;
		b.enabled = true;
		b.shape = shape;
		b.slope = slope;
		b.freqHz = freq;
		b.gainDb = gain;
		b.q = q;
		b.dynamicEnabled = dyn;
		b.dynamicRangeDb = dynRange;
		b.spectralEnabled = spectral;
		b.spectralDensity = density;
		setBandParams(idx, b);
	};

	switch (preset)
	{
	case QuickPreset::Flat:
		break;
	case QuickPreset::CleanSubCut:
		enableBand(0, FilterShape::LowCut, Slope::Brickwall, 28.0, 0.0, 0.707);
		enableBand(1, FilterShape::Bell, Slope::dB12, 180.0, -2.5, 1.8);
		enableBand(2, FilterShape::HighShelf, Slope::dB12, 8500.0, 1.2, 0.707);
		break;
	case QuickPreset::RiddimMetallicTame:
		enableBand(0, FilterShape::LowCut, Slope::dB24, 95.0, 0.0, 0.707);
		enableBand(1, FilterShape::Bell, Slope::dB12, 320.0, -2.0, 2.2);
		enableBand(2, FilterShape::Bell, Slope::dB12, 2400.0, -2.5, 3.8, true, -6.0, true, 0.75);
		enableBand(3, FilterShape::Bell, Slope::dB12, 4800.0, -1.5, 4.5, true, -5.0, true, 0.8);
		enableBand(4, FilterShape::HighShelf, Slope::dB12, 11000.0, 2.0, 0.707);
		m_global.character = CharacterMode::Subtle;
		break;
	case QuickPreset::PunchyKickSubPocket:
		enableBand(0, FilterShape::LowCut, Slope::dB36, 26.0, 0.0, 0.707);
		enableBand(1, FilterShape::Bell, Slope::dB12, 58.0, 2.2, 1.4, true, -3.5, false);
		enableBand(2, FilterShape::Bell, Slope::dB12, 310.0, -4.0, 2.0);
		enableBand(3, FilterShape::Bell, Slope::dB12, 3400.0, 2.5, 1.6);
		m_global.character = CharacterMode::Warm;
		break;
	case QuickPreset::VocalAirPresence:
		enableBand(0, FilterShape::LowCut, Slope::dB24, 85.0, 0.0, 0.707);
		enableBand(1, FilterShape::Bell, Slope::dB12, 280.0, -2.2, 1.8);
		enableBand(2, FilterShape::Bell, Slope::dB12, 3200.0, 2.4, 1.3);
		enableBand(3, FilterShape::Bell, Slope::dB12, 6800.0, -1.0, 4.0, true, -4.5, true, 0.65);
		enableBand(4, FilterShape::HighShelf, Slope::dB12, 12000.0, 2.8, 0.707);
		m_global.harmonicExciter = 0.18;
		break;
	case QuickPreset::MasteringTilt:
		enableBand(0, FilterShape::LowCut, Slope::dB24, 24.0, 0.0, 0.707);
		enableBand(1, FilterShape::TiltShelf, Slope::dB12, 1000.0, 1.0, 0.65);
		enableBand(2, FilterShape::HighShelf, Slope::dB12, 14000.0, 1.0, 0.707);
		m_global.globalTiltDb = 0.8;
		m_global.character = CharacterMode::Subtle;
		break;
	}

	rebuildAllCoeffs();
}

void SpectralQ4Dsp::fitBandsFromSketchCurve(const std::vector<double>& freqsHz,
	const std::vector<double>& targetGainsDb,
	std::size_t maxBandsToUse)
{
	const std::size_t n = std::min(freqsHz.size(), targetGainsDb.size());
	if (n == 0 || maxBandsToUse == 0)
	{
		return;
	}
	const std::size_t count = std::min({maxBandsToUse, kMaxBands, n});
	for (std::size_t i = 0; i < kMaxBands; ++i)
	{
		m_bands[i].enabled = false;
	}

	for (std::size_t b = 0; b < count; ++b)
	{
		const std::size_t idx = (count == 1) ? 0 : (b * (n - 1)) / (count - 1);
		BandParams bp;
		bp.enabled = true;
		bp.shape = (b == 0 && targetGainsDb[idx] < -10.0) ? FilterShape::LowCut
			: (b == count - 1 && targetGainsDb[idx] < -10.0) ? FilterShape::HighCut
			: FilterShape::Bell;
		bp.slope = (bp.shape == FilterShape::LowCut || bp.shape == FilterShape::HighCut) ? Slope::dB24 : Slope::dB12;
		bp.freqHz = std::clamp(freqsHz[idx], 20.0, m_sampleRate * 0.45);
		bp.gainDb = std::clamp(targetGainsDb[idx], kMinGainDb, kMaxGainDb);
		bp.q = (bp.shape == FilterShape::Bell) ? 1.4 : 0.707;
		setBandParams(b, bp);
	}
	rebuildAllCoeffs();
}

void SpectralQ4Dsp::captureReferenceSpectrum()
{
	m_refSpectrumDb = m_preSpectrumDb;
	m_hasRefSpectrum = true;
}

void SpectralQ4Dsp::matchToReferenceSpectrum(std::size_t maxBandsToUse)
{
	if (!m_hasRefSpectrum || maxBandsToUse == 0)
	{
		return;
	}
	std::vector<double> freqs;
	std::vector<double> diffs;
	const std::array<double, 8> anchors{60.0, 140.0, 320.0, 750.0, 1600.0, 3500.0, 7500.0, 14000.0};
	const std::size_t count = std::min(maxBandsToUse, anchors.size());
	for (std::size_t i = 0; i < count; ++i)
	{
		const std::size_t bin = std::clamp(
			static_cast<std::size_t>(std::llround(anchors[i] * static_cast<double>(kFftSize) / m_sampleRate)),
			std::size_t{1}, kSpectrumBins - 1);
		const double delta = std::clamp(
			static_cast<double>(m_refSpectrumDb[bin] - m_preSpectrumDb[bin]), -12.0, 12.0);
		freqs.push_back(anchors[i]);
		diffs.push_back(delta);
	}
	fitBandsFromSketchCurve(freqs, diffs, count);
}

void SpectralQ4Dsp::processBlock(float* left, float* right, std::size_t frames)
{
	if (!left || !right || frames == 0)
	{
		return;
	}

	if (m_global.bypassed)
	{
		for (std::size_t i = 0; i < frames; ++i)
		{
			pushAnalyzerSamples(left[i], right[i], left[i], right[i]);
		}
		return;
	}

	bool anySolo = false;
	for (std::size_t b = 0; b < kMaxBands; ++b)
	{
		if (m_bands[b].enabled && m_bands[b].solo)
		{
			anySolo = true;
			break;
		}
	}

	if (m_global.mode == ProcessingMode::LinearPhase && m_firDirty)
	{
		rebuildLinearPhaseKernel();
	}

	const double polarity = m_global.phaseInvert ? -1.0 : 1.0;
	const double outGainLin = dbToLin(m_global.outputGainDb) * polarity;
	const double panAngle = (m_global.outputPan + 1.0) * (kPi * 0.25);
	const double panL = std::cos(panAngle) * 1.41421356237;
	const double panR = std::sin(panAngle) * 1.41421356237;
	const double rmsAlpha = 1.0 - std::exp(-1.0 / (0.150 * m_sampleRate));
	const double agSmooth = 1.0 - std::exp(-1.0 / (0.200 * m_sampleRate));

	double blockPeakL = 0.0;
	double blockPeakR = 0.0;

	for (std::size_t i = 0; i < frames; ++i)
	{
		const double preL = sanitizeSample(left[i]);
		const double preR = sanitizeSample(right[i]);
		m_inRmsSq += rmsAlpha * (0.5 * (preL * preL + preR * preR) - m_inRmsSq);

		double l = preL;
		double r = preR;

		if (m_global.mode == ProcessingMode::LinearPhase)
		{
			m_firBufL[m_firPos] = l;
			m_firBufR[m_firPos] = r;
			double accL = 0.0;
			double accR = 0.0;
			std::size_t rp = m_firPos;
			for (std::size_t k = 0; k < m_firActiveTaps; ++k)
			{
				accL += m_firKernel[k] * m_firBufL[rp];
				accR += m_firKernel[k] * m_firBufR[rp];
				rp = (rp == 0) ? (m_firActiveTaps - 1) : (rp - 1);
			}
			m_firPos = (m_firPos + 1) % m_firActiveTaps;
			l = accL;
			r = accR;
		}
		else
		{
			for (std::size_t b = 0; b < kMaxBands; ++b)
			{
				const auto& bp = m_bands[b];
				if (!bp.enabled || bp.muted || (anySolo && !bp.solo))
				{
					continue;
				}
				auto& rt = m_runtime[b];
				const double baseGainDb = bp.gainDb * m_global.gainScale;

				if (bp.dynamicEnabled || bp.spectralEnabled)
				{
					const double detL = rt.detStateL.process(l, rt.detCoeffs);
					const double detR = rt.detStateR.process(r, rt.detCoeffs);
					const double detMag = std::max(std::abs(detL), std::abs(detR));
					const double atk = std::exp(-1.0 / (std::max(0.2, bp.attackMs) * 0.001 * m_sampleRate));
					const double rel = std::exp(-1.0 / (std::max(5.0, bp.releaseMs) * 0.001 * m_sampleRate));
					const double coef = (detMag > rt.envelope) ? atk : rel;
					rt.envelope = coef * rt.envelope + (1.0 - coef) * detMag;

					const double envDb = linToDb(rt.envelope);
					const double threshDb = bp.dynamicAutoThreshold ? -20.0 : bp.dynamicThresholdDb;
					const double overDb = std::max(0.0, envDb - threshDb);
					const double ratio = std::clamp(overDb / 18.0, 0.0, 1.0);
					double modDb = bp.dynamicRangeDb * ratio;

					if (bp.spectralEnabled)
					{
						// Selectivity / density shapes how tightly spectral damping targets peaks
						const double densityScale = 0.5 + bp.spectralDensity;
						const double crest = std::clamp(detMag / (rt.envelope + 1.0e-4) - 1.0, 0.0, 1.0);
						modDb -= bp.spectralAmount * densityScale * (ratio * 6.0 + crest * 4.0);
					}

					rt.dynamicGainDb = modDb;
					if (std::abs(baseGainDb + modDb - rt.lastEffectiveGainDb) > 0.15)
					{
						rebuildBandCoeffs(b, baseGainDb + modDb, true);
					}
				}
				else
				{
					rt.dynamicGainDb = 0.0;
				}

				switch (bp.placement)
				{
				case StereoPlacement::Stereo:
					for (std::size_t s = 0; s < rt.stageCount; ++s)
					{
						l = rt.stateL[s].process(l, rt.coeffs[s]);
						r = rt.stateR[s].process(r, rt.coeffs[s]);
					}
					break;
				case StereoPlacement::Left:
					for (std::size_t s = 0; s < rt.stageCount; ++s)
					{
						l = rt.stateL[s].process(l, rt.coeffs[s]);
					}
					break;
				case StereoPlacement::Right:
					for (std::size_t s = 0; s < rt.stageCount; ++s)
					{
						r = rt.stateR[s].process(r, rt.coeffs[s]);
					}
					break;
				case StereoPlacement::Mid:
				{
					double mid = 0.5 * (l + r);
					const double side = 0.5 * (l - r);
					for (std::size_t s = 0; s < rt.stageCount; ++s)
					{
						mid = rt.stateL[s].process(mid, rt.coeffs[s]);
					}
					l = mid + side;
					r = mid - side;
					break;
				}
				case StereoPlacement::Side:
				{
					const double mid = 0.5 * (l + r);
					double side = 0.5 * (l - r);
					for (std::size_t s = 0; s < rt.stageCount; ++s)
					{
						side = rt.stateR[s].process(side, rt.coeffs[s]);
					}
					l = mid + side;
					r = mid - side;
					break;
				}
				}
			}

			if (std::abs(m_global.globalTiltDb) > 1.0e-4)
			{
				l = m_tiltStateL.process(l, m_tiltCoeffs);
				r = m_tiltStateR.process(r, m_tiltCoeffs);
			}
		}

		if (m_global.character != CharacterMode::Clean)
		{
			l = applyCharacter(l);
			r = applyCharacter(r);
		}
		if (m_global.harmonicExciter > 1.0e-4)
		{
			l = applyExciter(l, m_exciterStateL);
			r = applyExciter(r, m_exciterStateR);
		}

		if (m_global.autoGain)
		{
			const double postRms = std::sqrt(std::max(0.5 * (l * l + r * r), kEpsilon));
			m_outRmsSq += rmsAlpha * (postRms * postRms - m_outRmsSq);
			if (m_inRmsSq > 1.0e-8 && m_outRmsSq > 1.0e-8)
			{
				const double target = std::clamp(std::sqrt(m_inRmsSq / m_outRmsSq), 0.25, 4.0);
				m_autoGainLinear += agSmooth * (target - m_autoGainLinear);
				m_autoGainCompDb = linToDb(m_autoGainLinear);
			}
			l *= m_autoGainLinear;
			r *= m_autoGainLinear;
		}
		else
		{
			m_autoGainLinear = 1.0;
			m_autoGainCompDb = 0.0;
		}

		const double outL = sanitizeSample(l * outGainLin * panL);
		const double outR = sanitizeSample(r * outGainLin * panR);
		left[i] = static_cast<float>(outL);
		right[i] = static_cast<float>(outR);

		blockPeakL = std::max(blockPeakL, std::abs(outL));
		blockPeakR = std::max(blockPeakR, std::abs(outR));

		pushAnalyzerSamples(preL, preR, outL, outR);
	}

	const double pkLDb = std::clamp(linToDb(blockPeakL), -96.0, 12.0);
	const double pkRDb = std::clamp(linToDb(blockPeakR), -96.0, 12.0);
	m_outPeakLeftDb = (pkLDb > m_outPeakLeftDb) ? pkLDb : (0.85 * m_outPeakLeftDb + 0.15 * pkLDb);
	m_outPeakRightDb = (pkRDb > m_outPeakRightDb) ? pkRDb : (0.85 * m_outPeakRightDb + 0.15 * pkRDb);
}

double SpectralQ4Dsp::computeBandMagnitudeDb(std::size_t index, double freqHz, bool includeDynamic) const
{
	if (index >= kMaxBands || !m_bands[index].enabled || m_bands[index].muted)
	{
		return 0.0;
	}
	const double omega = kTwoPi * std::clamp(freqHz, kMinFreqHz, m_sampleRate * 0.495) / m_sampleRate;
	const auto& rt = m_runtime[index];
	double magSq = 1.0;

	if (includeDynamic)
	{
		for (std::size_t s = 0; s < rt.stageCount; ++s)
		{
			magSq *= evalBiquadMagSq(rt.coeffs[s], omega);
		}
	}
	else
	{
		const std::size_t stages = stageCountForSlope(m_bands[index].slope, m_bands[index].shape);
		const double scaledGain = m_bands[index].gainDb * m_global.gainScale;
		const double gainPerStage = (m_bands[index].shape == FilterShape::LowShelf
			|| m_bands[index].shape == FilterShape::HighShelf
			|| m_bands[index].shape == FilterShape::TiltShelf
			|| m_bands[index].shape == FilterShape::FlatTilt)
			? (scaledGain / static_cast<double>(std::max<std::size_t>(1, stages)))
			: scaledGain;
		const bool nat = (m_global.mode == ProcessingMode::NaturalPhase);
		for (std::size_t s = 0; s < stages; ++s)
		{
			const bool firstOrder = (s == 0 && (m_bands[index].slope == Slope::dB6
				|| m_bands[index].slope == Slope::dB18
				|| m_bands[index].slope == Slope::dB30));
			const auto c = makeBiquad(m_bands[index].shape, m_bands[index].freqHz,
				m_bands[index].q, gainPerStage, m_sampleRate, nat, firstOrder);
			magSq *= evalBiquadMagSq(c, omega);
		}
	}

	return 10.0 * std::log10(std::max(magSq, kEpsilon));
}

double SpectralQ4Dsp::computeCompositeMagnitudeDb(double freqHz, bool includeDynamic) const
{
	double totalDb = 0.0;
	for (std::size_t b = 0; b < kMaxBands; ++b)
	{
		totalDb += computeBandMagnitudeDb(b, freqHz, includeDynamic);
	}
	if (std::abs(m_global.globalTiltDb) > 1.0e-4)
	{
		const double omega = kTwoPi * std::clamp(freqHz, kMinFreqHz, m_sampleRate * 0.495) / m_sampleRate;
		totalDb += 10.0 * std::log10(std::max(evalBiquadMagSq(m_tiltCoeffs, omega), kEpsilon));
	}
	return totalDb;
}

double SpectralQ4Dsp::lastBandDynamicGainDb(std::size_t index) const
{
	if (index >= kMaxBands)
	{
		return 0.0;
	}
	return m_runtime[index].dynamicGainDb;
}

double SpectralQ4Dsp::binToFreqHz(std::size_t bin) const
{
	return static_cast<double>(bin) * m_sampleRate / static_cast<double>(kFftSize);
}

int SpectralQ4Dsp::freqToMidiNote(double freqHz)
{
	const double f = std::max(8.1757989156, freqHz);
	return std::clamp(static_cast<int>(std::llround(69.0 + 12.0 * std::log2(f / 440.0))), 0, 127);
}

double SpectralQ4Dsp::midiNoteToFreq(int midiNote)
{
	const int n = std::clamp(midiNote, 0, 127);
	return 440.0 * std::pow(2.0, static_cast<double>(n - 69) / 12.0);
}

double SpectralQ4Dsp::snapFreqToMidiNote(double freqHz)
{
	return midiNoteToFreq(freqToMidiNote(freqHz));
}

const char* SpectralQ4Dsp::shapeName(FilterShape shape)
{
	switch (shape)
	{
	case FilterShape::Bell: return "Bell";
	case FilterShape::LowShelf: return "Low Shelf";
	case FilterShape::HighShelf: return "High Shelf";
	case FilterShape::LowCut: return "Low Cut";
	case FilterShape::HighCut: return "High Cut";
	case FilterShape::Notch: return "Notch";
	case FilterShape::BandPass: return "Band Pass";
	case FilterShape::TiltShelf: return "Tilt Shelf";
	case FilterShape::FlatTilt: return "Flat Tilt";
	case FilterShape::AllPass: return "All-Pass";
	}
	return "Bell";
}

const char* SpectralQ4Dsp::slopeName(Slope slope)
{
	switch (slope)
	{
	case Slope::dB6: return "6 dB/oct";
	case Slope::dB12: return "12 dB/oct";
	case Slope::dB18: return "18 dB/oct";
	case Slope::dB24: return "24 dB/oct";
	case Slope::dB30: return "30 dB/oct";
	case Slope::dB36: return "36 dB/oct";
	case Slope::dB48: return "48 dB/oct";
	case Slope::dB72: return "72 dB/oct";
	case Slope::dB96: return "96 dB/oct";
	case Slope::Brickwall: return "Brickwall";
	}
	return "12 dB/oct";
}

const char* SpectralQ4Dsp::placementName(StereoPlacement placement)
{
	switch (placement)
	{
	case StereoPlacement::Stereo: return "Stereo";
	case StereoPlacement::Left: return "Left";
	case StereoPlacement::Right: return "Right";
	case StereoPlacement::Mid: return "Mid";
	case StereoPlacement::Side: return "Side";
	}
	return "Stereo";
}

const char* SpectralQ4Dsp::modeName(ProcessingMode mode)
{
	switch (mode)
	{
	case ProcessingMode::ZeroLatency: return "Zero Latency";
	case ProcessingMode::NaturalPhase: return "Natural Phase";
	case ProcessingMode::LinearPhase: return "Linear Phase";
	}
	return "Zero Latency";
}

const char* SpectralQ4Dsp::linearResName(LinearPhaseResolution res)
{
	switch (res)
	{
	case LinearPhaseResolution::Low: return "Low";
	case LinearPhaseResolution::Medium: return "Medium";
	case LinearPhaseResolution::High: return "High";
	case LinearPhaseResolution::VeryHigh: return "Very High";
	case LinearPhaseResolution::Maximum: return "Maximum";
	}
	return "Medium";
}

const char* SpectralQ4Dsp::characterName(CharacterMode character)
{
	switch (character)
	{
	case CharacterMode::Clean: return "Clean";
	case CharacterMode::Subtle: return "Subtle";
	case CharacterMode::Warm: return "Warm";
	}
	return "Clean";
}

const char* SpectralQ4Dsp::presetName(QuickPreset preset)
{
	switch (preset)
	{
	case QuickPreset::Flat: return "Flat / Reset";
	case QuickPreset::CleanSubCut: return "Clean Sub Cut";
	case QuickPreset::RiddimMetallicTame: return "Riddim Metallic Tame";
	case QuickPreset::PunchyKickSubPocket: return "Punchy Kick / Sub Pocket";
	case QuickPreset::VocalAirPresence: return "Vocal Air & Presence";
	case QuickPreset::MasteringTilt: return "Mastering Tilt";
	}
	return "Flat / Reset";
}

int SpectralQ4Dsp::slopeDbPerOct(Slope slope)
{
	switch (slope)
	{
	case Slope::dB6: return 6;
	case Slope::dB12: return 12;
	case Slope::dB18: return 18;
	case Slope::dB24: return 24;
	case Slope::dB30: return 30;
	case Slope::dB36: return 36;
	case Slope::dB48: return 48;
	case Slope::dB72: return 72;
	case Slope::dB96: return 96;
	case Slope::Brickwall: return 144;
	}
	return 12;
}

double SpectralQ4Dsp::computeMaskingIndex(const std::array<float, kSpectrumBins>& aDb,
	const std::array<float, kSpectrumBins>& bDb,
	std::size_t startBin,
	std::size_t endBin)
{
	const std::size_t end = std::min(endBin, kSpectrumBins);
	if (startBin >= end)
	{
		return 0.0;
	}
	double overlapSum = 0.0;
	double normSum = 0.0;
	for (std::size_t i = startBin; i < end; ++i)
	{
		const double ea = std::max(0.0, static_cast<double>(aDb[i]) + 72.0);
		const double eb = std::max(0.0, static_cast<double>(bDb[i]) + 72.0);
		overlapSum += std::min(ea, eb);
		normSum += std::max(ea, eb);
	}
	return (normSum > kEpsilon) ? std::clamp(overlapSum / normSum, 0.0, 1.0) : 0.0;
}

std::size_t SpectralQ4Dsp::activeFirTapCount() const
{
	switch (m_global.linearPhaseRes)
	{
	case LinearPhaseResolution::Low: return 65;
	case LinearPhaseResolution::Medium: return 129;
	case LinearPhaseResolution::High: return 257;
	case LinearPhaseResolution::VeryHigh: return 385;
	case LinearPhaseResolution::Maximum: return 513;
	}
	return 129;
}

void SpectralQ4Dsp::rebuildBandCoeffs(std::size_t index, double gainOverrideDb, bool useOverride)
{
	if (index >= kMaxBands)
	{
		return;
	}
	const auto& bp = m_bands[index];
	auto& rt = m_runtime[index];
	const double effectiveGain = std::clamp(
		useOverride ? gainOverrideDb : (bp.gainDb * m_global.gainScale),
		kMinGainDb, kMaxGainDb);
	rt.lastEffectiveGainDb = effectiveGain;

	const std::size_t stages = stageCountForSlope(bp.slope, bp.shape);
	rt.stageCount = stages;
	const bool nat = (m_global.mode == ProcessingMode::NaturalPhase);

	const bool isSteepCut = (bp.shape == FilterShape::LowCut || bp.shape == FilterShape::HighCut);
	const bool isShelfOrTilt = (bp.shape == FilterShape::LowShelf || bp.shape == FilterShape::HighShelf
		|| bp.shape == FilterShape::TiltShelf || bp.shape == FilterShape::FlatTilt);

	const double gainPerStage = isShelfOrTilt
		? (effectiveGain / static_cast<double>(std::max<std::size_t>(1, stages)))
		: effectiveGain;

	for (std::size_t s = 0; s < stages; ++s)
	{
		const bool firstOrderOnly = (s == 0 && (bp.slope == Slope::dB6
			|| bp.slope == Slope::dB18
			|| bp.slope == Slope::dB30));
		double stageQ = bp.q;
		if (isSteepCut && stages > 1 && !firstOrderOnly)
		{
			const double idx = static_cast<double>(s) + 0.5;
			const double denom = 2.0 * static_cast<double>(stages);
			const double butterQ = 1.0 / (2.0 * std::cos(kPi * idx / denom));
			stageQ = (s == stages - 1) ? std::max(0.5, butterQ * (bp.q / 0.70710678)) : butterQ;
		}
		rt.coeffs[s] = makeBiquad(bp.shape, bp.freqHz, stageQ, gainPerStage, m_sampleRate, nat, firstOrderOnly);
	}

	const double detQ = std::clamp(bp.q * (0.7 + 0.8 * bp.spectralDensity), 0.7, 8.0);
	rt.detCoeffs = makeBiquad(FilterShape::BandPass, bp.freqHz, detQ, 0.0, m_sampleRate, false, false);
}

void SpectralQ4Dsp::rebuildAllCoeffs()
{
	m_firActiveTaps = std::min(activeFirTapCount(), kMaxLinearFirTaps);
	for (std::size_t b = 0; b < kMaxBands; ++b)
	{
		rebuildBandCoeffs(b, m_bands[b].gainDb * m_global.gainScale, false);
	}
	m_tiltCoeffs = makeBiquad(FilterShape::TiltShelf, 1000.0, 0.65, m_global.globalTiltDb, m_sampleRate, false, false);
	m_firDirty = true;
}

void SpectralQ4Dsp::rebuildLinearPhaseKernel()
{
	m_firActiveTaps = std::min(activeFirTapCount(), kMaxLinearFirTaps);
	const std::size_t half = m_firActiveTaps / 2;
	constexpr std::size_t samples = 256;
	std::array<double, samples> mag{};
	for (std::size_t k = 0; k < samples; ++k)
	{
		const double f = (static_cast<double>(k) / static_cast<double>(samples)) * (m_sampleRate * 0.5);
		const double db = computeCompositeMagnitudeDb(std::max(kMinFreqHz, f), false);
		mag[k] = dbToLin(std::clamp(db, -60.0, 24.0));
	}

	m_firKernel.fill(0.0);
	for (std::size_t n = 0; n < m_firActiveTaps; ++n)
	{
		const double m = static_cast<double>(n) - static_cast<double>(half);
		double sum = mag[0];
		for (std::size_t k = 1; k < samples; ++k)
		{
			const double angle = kPi * static_cast<double>(k) * m / static_cast<double>(samples);
			sum += 2.0 * mag[k] * std::cos(angle);
		}
		const double win = 0.5 * (1.0 - std::cos(kTwoPi * static_cast<double>(n) / static_cast<double>(m_firActiveTaps - 1)));
		m_firKernel[n] = (sum / static_cast<double>(2 * samples)) * win;
	}
	m_firDirty = false;
}

void SpectralQ4Dsp::pushAnalyzerSamples(double preL, double preR, double postL, double postR)
{
	m_preRing[m_ringPos] = 0.5 * (preL + preR);
	m_postRing[m_ringPos] = 0.5 * (postL + postR);
	m_ringPos = (m_ringPos + 1) % kFftSize;
	++m_samplesSinceFft;
	if (m_samplesSinceFft >= kFftSize / 2)
	{
		m_samplesSinceFft = 0;
		if (!m_global.analyzerFreeze)
		{
			updateSpectrums();
		}
	}
}

void SpectralQ4Dsp::updateSpectrums()
{
	auto runOne = [this](const std::array<double, kFftSize>& ring, std::array<float, kSpectrumBins>& outDb) {
		for (std::size_t i = 0; i < kFftSize; ++i)
		{
			const std::size_t idx = (m_ringPos + i) % kFftSize;
			m_fftWork[i] = std::complex<double>(ring[idx] * m_hannWindow[i], 0.0);
		}
		radix2Fft(m_fftWork);
		constexpr double norm = 2.0 / static_cast<double>(kFftSize);
		for (std::size_t b = 0; b < kSpectrumBins; ++b)
		{
			const double freq = std::max(20.0, binToFreqHz(b));
			const double tiltOffset = m_global.analyzerTiltDbPerOct * std::log2(freq / 1000.0);
			const double db = std::clamp(linToDb(std::abs(m_fftWork[b]) * norm) + tiltOffset, -96.0, 12.0);
			const float target = static_cast<float>(db);
			outDb[b] = (target > outDb[b]) ? (0.65f * outDb[b] + 0.35f * target)
				: (0.88f * outDb[b] + 0.12f * target);
		}
	};

	runOne(m_preRing, m_preSpectrumDb);
	runOne(m_postRing, m_postSpectrumDb);
}

double SpectralQ4Dsp::applyCharacter(double x) const
{
	if (m_global.character == CharacterMode::Subtle)
	{
		const double drive = 1.08;
		return std::tanh(x * drive) / drive + 0.015 * x * x * (x > 0.0 ? 1.0 : -1.0);
	}
	if (m_global.character == CharacterMode::Warm)
	{
		const double drive = 1.35;
		return std::tanh(x * drive) / drive + 0.03 * std::tanh(x * 2.0) * 0.15;
	}
	return x;
}

double SpectralQ4Dsp::applyExciter(double x, double& hpState)
{
	const double hp = x - hpState;
	hpState += 0.12 * hp;
	const double sat = std::tanh(hp * 2.2) - hp;
	return x + m_global.harmonicExciter * 0.45 * sat;
}

std::size_t SpectralQ4Dsp::stageCountForSlope(Slope slope, FilterShape shape)
{
	if (shape == FilterShape::Bell || shape == FilterShape::Notch
		|| shape == FilterShape::BandPass || shape == FilterShape::AllPass)
	{
		return 1;
	}
	switch (slope)
	{
	case Slope::dB6:
	case Slope::dB12: return 1;
	case Slope::dB18:
	case Slope::dB24: return 2;
	case Slope::dB30:
	case Slope::dB36: return 3;
	case Slope::dB48: return 4;
	case Slope::dB72: return 6;
	case Slope::dB96: return 8;
	case Slope::Brickwall: return 12;
	}
	return 1;
}

BiquadCoeffs SpectralQ4Dsp::makeBiquad(FilterShape shape, double freqHz, double q, double gainDb,
	double sampleRate, bool naturalPhase, bool firstOrderOnly)
{
	const double f = std::clamp(freqHz, kMinFreqHz, sampleRate * 0.49);
	const double w0 = kTwoPi * f / sampleRate;
	const double cosw = std::cos(w0);
	const double sinw = std::sin(w0);
	double safeQ = std::clamp(q, kMinQ, kMaxQ);
	if (naturalPhase)
	{
		const double ratio = f / (sampleRate * 0.5);
		safeQ *= (1.0 + 0.18 * ratio * ratio);
	}
	const double alpha = sinw / (2.0 * safeQ);
	const double A = std::pow(10.0, gainDb / 40.0);
	const double sqrtA2alpha = 2.0 * std::sqrt(A) * alpha;

	BiquadCoeffs out;

	if (firstOrderOnly && (shape == FilterShape::LowCut || shape == FilterShape::HighCut))
	{
		const double t = std::tan(w0 * 0.5);
		const double norm = 1.0 / (1.0 + t);
		if (shape == FilterShape::LowCut)
		{
			out.b0 = norm;
			out.b1 = -norm;
			out.b2 = 0.0;
			out.a1 = (t - 1.0) * norm;
			out.a2 = 0.0;
		}
		else
		{
			out.b0 = t * norm;
			out.b1 = t * norm;
			out.b2 = 0.0;
			out.a1 = (t - 1.0) * norm;
			out.a2 = 0.0;
		}
		return out;
	}

	double b0 = 1.0, b1 = 0.0, b2 = 0.0, a0 = 1.0, a1 = 0.0, a2 = 0.0;

	switch (shape)
	{
	case FilterShape::Bell:
		b0 = 1.0 + alpha * A;
		b1 = -2.0 * cosw;
		b2 = 1.0 - alpha * A;
		a0 = 1.0 + alpha / A;
		a1 = -2.0 * cosw;
		a2 = 1.0 - alpha / A;
		break;
	case FilterShape::LowShelf:
		b0 = A * ((A + 1.0) - (A - 1.0) * cosw + sqrtA2alpha);
		b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cosw);
		b2 = A * ((A + 1.0) - (A - 1.0) * cosw - sqrtA2alpha);
		a0 = (A + 1.0) + (A - 1.0) * cosw + sqrtA2alpha;
		a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cosw);
		a2 = (A + 1.0) + (A - 1.0) * cosw - sqrtA2alpha;
		break;
	case FilterShape::HighShelf:
		b0 = A * ((A + 1.0) + (A - 1.0) * cosw + sqrtA2alpha);
		b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cosw);
		b2 = A * ((A + 1.0) + (A - 1.0) * cosw - sqrtA2alpha);
		a0 = (A + 1.0) - (A - 1.0) * cosw + sqrtA2alpha;
		a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cosw);
		a2 = (A + 1.0) - (A - 1.0) * cosw - sqrtA2alpha;
		break;
	case FilterShape::LowCut:
		b0 = (1.0 + cosw) * 0.5;
		b1 = -(1.0 + cosw);
		b2 = (1.0 + cosw) * 0.5;
		a0 = 1.0 + alpha;
		a1 = -2.0 * cosw;
		a2 = 1.0 - alpha;
		break;
	case FilterShape::HighCut:
		b0 = (1.0 - cosw) * 0.5;
		b1 = 1.0 - cosw;
		b2 = (1.0 - cosw) * 0.5;
		a0 = 1.0 + alpha;
		a1 = -2.0 * cosw;
		a2 = 1.0 - alpha;
		break;
	case FilterShape::Notch:
		b0 = 1.0;
		b1 = -2.0 * cosw;
		b2 = 1.0;
		a0 = 1.0 + alpha;
		a1 = -2.0 * cosw;
		a2 = 1.0 - alpha;
		break;
	case FilterShape::BandPass:
		b0 = alpha;
		b1 = 0.0;
		b2 = -alpha;
		a0 = 1.0 + alpha;
		a1 = -2.0 * cosw;
		a2 = 1.0 - alpha;
		break;
	case FilterShape::TiltShelf:
	case FilterShape::FlatTilt:
	{
		const double halfA = std::pow(10.0, (gainDb * 0.5) / 40.0);
		const double halfS = 2.0 * std::sqrt(halfA) * alpha;
		const double loGain = std::pow(10.0, (-gainDb * 0.5) / 40.0);
		const double effA = halfA / loGain;
		b0 = effA * ((effA + 1.0) + (effA - 1.0) * cosw + halfS);
		b1 = -2.0 * effA * ((effA - 1.0) + (effA + 1.0) * cosw);
		b2 = effA * ((effA + 1.0) + (effA - 1.0) * cosw - halfS);
		a0 = (effA + 1.0) - (effA - 1.0) * cosw + halfS;
		a1 = 2.0 * ((effA - 1.0) - (effA + 1.0) * cosw);
		a2 = (effA + 1.0) - (effA - 1.0) * cosw - halfS;
		break;
	}
	case FilterShape::AllPass:
		b0 = 1.0 - alpha;
		b1 = -2.0 * cosw;
		b2 = 1.0 + alpha;
		a0 = 1.0 + alpha;
		a1 = -2.0 * cosw;
		a2 = 1.0 - alpha;
		break;
	}

	const double invA0 = 1.0 / std::max(std::abs(a0), kEpsilon) * (a0 >= 0.0 ? 1.0 : -1.0);
	out.b0 = b0 * invA0;
	out.b1 = b1 * invA0;
	out.b2 = b2 * invA0;
	out.a1 = a1 * invA0;
	out.a2 = a2 * invA0;
	return out;
}

double SpectralQ4Dsp::evalBiquadMagSq(const BiquadCoeffs& c, double omega)
{
	const std::complex<double> z1(std::cos(-omega), std::sin(-omega));
	const std::complex<double> z2 = z1 * z1;
	const std::complex<double> num = c.b0 + c.b1 * z1 + c.b2 * z2;
	const std::complex<double> den = 1.0 + c.a1 * z1 + c.a2 * z2;
	const double d = std::norm(den);
	return (d > kEpsilon) ? (std::norm(num) / d) : 1.0;
}

void SpectralQ4Dsp::radix2Fft(std::array<std::complex<double>, kFftSize>& buf)
{
	std::size_t j = 0;
	for (std::size_t i = 1; i < kFftSize; ++i)
	{
		std::size_t bit = kFftSize >> 1;
		for (; j & bit; bit >>= 1)
		{
			j ^= bit;
		}
		j ^= bit;
		if (i < j)
		{
			std::swap(buf[i], buf[j]);
		}
	}

	for (std::size_t len = 2; len <= kFftSize; len <<= 1)
	{
		const double ang = -kTwoPi / static_cast<double>(len);
		const std::complex<double> wlen(std::cos(ang), std::sin(ang));
		for (std::size_t i = 0; i < kFftSize; i += len)
		{
			std::complex<double> w(1.0, 0.0);
			const std::size_t half = len >> 1;
			for (std::size_t k = 0; k < half; ++k)
			{
				const auto u = buf[i + k];
				const auto v = buf[i + k + half] * w;
				buf[i + k] = u + v;
				buf[i + k + half] = u - v;
				w *= wlen;
			}
		}
	}
}

} // namespace lmms::spectralq4

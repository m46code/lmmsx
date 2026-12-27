/*
 * StudioSamplerDsp.cpp - Clean-room C++17 FL-style sampler DSP implementation
 */

#include "StudioSamplerDsp.h"

#include <algorithm>
#include <cmath>

namespace lmms::sampler
{

namespace
{
constexpr double kPi = 3.14159265358979323846;
} // namespace

StudioSamplerDsp::StudioSamplerDsp()
{
	m_voices.resize(32);
}

void StudioSamplerDsp::prepare(double sampleRate, double bpm)
{
	m_sampleRate = std::max(8000.0, sampleRate);
	m_bpm = std::clamp(bpm, 20.0, 300.0);
	allNotesOff();
}

void StudioSamplerDsp::setBpm(double bpm)
{
	m_bpm = std::clamp(bpm, 20.0, 300.0);
}

void StudioSamplerDsp::loadSample(const std::vector<float>& monoSamples)
{
	m_samples = monoSamples;
	m_params.startSample = 0;
	m_params.endSample = m_samples.size();
	m_params.loopStartSample = 0;
	m_params.loopEndSample = m_samples.size();
	allNotesOff();
}

void StudioSamplerDsp::setParams(const SamplerParams& params)
{
	m_params = params;
	if (m_params.endSample == 0 || m_params.endSample > m_samples.size())
	{
		m_params.endSample = m_samples.size();
	}
	if (m_params.startSample >= m_params.endSample && !m_samples.empty())
	{
		m_params.startSample = m_params.endSample - 1;
	}
	m_params.maxPolyphony = std::clamp<std::size_t>(m_params.maxPolyphony, 1, m_voices.size());
	m_params.timeStretchRatio = std::clamp(m_params.timeStretchRatio, 0.25, 4.0);
}

std::size_t StudioSamplerDsp::snapToZeroCrossing(std::size_t index, std::size_t window) const
{
	if (m_samples.size() < 2) { return 0; }
	const std::size_t center = std::min(index, m_samples.size() - 1);
	const std::size_t lo = (center > window) ? (center - window) : 1;
	const std::size_t hi = std::min(m_samples.size() - 1, center + window);

	std::size_t bestIdx = center;
	std::size_t bestDist = window + 1;
	for (std::size_t i = lo; i <= hi; ++i)
	{
		const float a = m_samples[i - 1];
		const float b = m_samples[i];
		if ((a <= 0.0f && b >= 0.0f) || (a >= 0.0f && b <= 0.0f))
		{
			const std::size_t dist = (i > center) ? (i - center) : (center - i);
			if (dist < bestDist)
			{
				bestDist = dist;
				bestIdx = i;
			}
		}
	}
	return bestIdx;
}

void StudioSamplerDsp::applyNormalize(float targetPeak)
{
	if (m_samples.empty()) { return; }
	float peak = 0.0f;
	for (float s : m_samples)
	{
		peak = std::max(peak, std::abs(s));
	}
	if (peak < 1e-6f) { return; }
	const float gain = targetPeak / peak;
	for (float& s : m_samples)
	{
		s *= gain;
	}
}

void StudioSamplerDsp::applyReverse()
{
	std::reverse(m_samples.begin(), m_samples.end());
}

void StudioSamplerDsp::applyFadeIn(std::size_t lengthSamples)
{
	const std::size_t len = std::min(lengthSamples, m_samples.size());
	for (std::size_t i = 0; i < len; ++i)
	{
		m_samples[i] *= static_cast<float>(static_cast<double>(i) / static_cast<double>(std::max<std::size_t>(1, len)));
	}
}

void StudioSamplerDsp::applyFadeOut(std::size_t lengthSamples)
{
	const std::size_t len = std::min(lengthSamples, m_samples.size());
	const std::size_t start = m_samples.size() - len;
	for (std::size_t i = 0; i < len; ++i)
	{
		m_samples[start + i] *= static_cast<float>(1.0 - static_cast<double>(i) / static_cast<double>(std::max<std::size_t>(1, len)));
	}
}

void StudioSamplerDsp::applySoftClipBoost(float drive)
{
	const float d = std::max(0.1f, drive);
	const float norm = std::tanh(d);
	for (float& s : m_samples)
	{
		s = std::tanh(s * d) / norm;
	}
}

void StudioSamplerDsp::applyTiltEq(double tiltDb)
{
	if (m_samples.empty() || std::abs(tiltDb) < 0.01) { return; }
	// Simple one-pole spectral tilt split around ~1 kHz
	const double alpha = std::exp(-2.0 * kPi * 1000.0 / m_sampleRate);
	const double loGain = std::pow(10.0, (-tiltDb * 0.5) / 20.0);
	const double hiGain = std::pow(10.0, (tiltDb * 0.5) / 20.0);
	double lp = 0.0;
	for (float& s : m_samples)
	{
		const double x = static_cast<double>(s);
		lp = alpha * lp + (1.0 - alpha) * x;
		const double hp = x - lp;
		s = static_cast<float>(lp * loGain + hp * hiGain);
	}
}

void StudioSamplerDsp::noteOn(int midiNote, double velocity)
{
	if (m_samples.empty()) { return; }

	// Cut / Cut By choke handling
	if (m_params.cutByGroup > 0)
	{
		for (auto& v : m_voices)
		{
			if (v.active && v.cutGroup == m_params.cutByGroup)
			{
				v.active = false;
			}
		}
	}

	// Pick free slot or steal oldest voice respecting maxPolyphony
	VoiceState* target = nullptr;
	std::size_t activeCount = 0;
	VoiceState* oldest = nullptr;
	for (auto& v : m_voices)
	{
		if (!v.active)
		{
			if (!target) { target = &v; }
		}
		else
		{
			++activeCount;
			if (!oldest || v.ageOrder < oldest->ageOrder) { oldest = &v; }
		}
	}
	if (!target || activeCount >= m_params.maxPolyphony)
	{
		target = oldest ? oldest : &m_voices.front();
	}

	const double semitones = static_cast<double>(midiNote - m_params.rootNote + m_params.semitoneShift)
		+ (m_params.fineCents / 100.0);
	target->active = true;
	target->midiNote = midiNote;
	target->cutGroup = m_params.cutGroup;
	target->velocity = std::clamp(velocity, 0.0, 1.0);
	target->phase = static_cast<double>(m_params.startSample);
	target->phaseInc = std::pow(2.0, semitones / 12.0) / m_params.timeStretchRatio;
	target->releasing = false;
	target->envTimeSec = 0.0;
	target->relTimeSec = 0.0;
	target->relStartLevel = 1.0;
	target->lfoPhase = 0.0;
	target->svfIc1 = 0.0;
	target->svfIc2 = 0.0;
	target->ageOrder = ++m_voiceCounter;
}

void StudioSamplerDsp::noteOff(int midiNote)
{
	for (auto& v : m_voices)
	{
		if (v.active && !v.releasing && v.midiNote == midiNote)
		{
			v.releasing = true;
			v.relTimeSec = 0.0;
			v.relStartLevel = evalAdsr(m_params.volEnv, v);
		}
	}
}

void StudioSamplerDsp::allNotesOff()
{
	for (auto& v : m_voices)
	{
		v.active = false;
	}
}

std::size_t StudioSamplerDsp::activeVoiceCount() const
{
	std::size_t count = 0;
	for (const auto& v : m_voices)
	{
		if (v.active) { ++count; }
	}
	return count;
}

double StudioSamplerDsp::evalAdsr(const AdsrParams& env, const VoiceState& v) const
{
	const double att = std::max(0.0005, env.attackMs * 0.001);
	const double dec = std::max(0.0005, env.decayMs * 0.001);
	const double rel = std::max(0.0005, env.releaseMs * 0.001);
	const double sus = std::clamp(env.sustain, 0.0, 1.0);

	if (v.releasing)
	{
		return std::max(0.0, v.relStartLevel * (1.0 - v.relTimeSec / rel));
	}
	if (v.envTimeSec < att)
	{
		return v.envTimeSec / att;
	}
	if (v.envTimeSec < att + dec)
	{
		const double t = (v.envTimeSec - att) / dec;
		return 1.0 + (sus - 1.0) * t;
	}
	return sus;
}

double StudioSamplerDsp::evalLfo(VoiceState& v, double dt)
{
	const double rateHz = m_params.lfo.tempoSync
		? (m_bpm / 60.0) / std::max(0.0625, m_params.lfo.syncBeats)
		: std::max(0.01, m_params.lfo.rateHz);
	const double prevPhase = v.lfoPhase;
	v.lfoPhase = std::fmod(v.lfoPhase + rateHz * dt, 1.0);

	switch (m_params.lfo.shape)
	{
	case LfoShape::Sine:
		return std::sin(2.0 * kPi * v.lfoPhase);
	case LfoShape::Triangle:
		return (v.lfoPhase < 0.5) ? (4.0 * v.lfoPhase - 1.0) : (3.0 - 4.0 * v.lfoPhase);
	case LfoShape::Saw:
		return 2.0 * v.lfoPhase - 1.0;
	case LfoShape::Square:
		return (v.lfoPhase < 0.5) ? 1.0 : -1.0;
	case LfoShape::SampleAndHold:
		if (v.lfoPhase < prevPhase)
		{
			m_rngState = m_rngState * 1664525u + 1013904223u;
			v.shValue = (static_cast<double>(m_rngState & 0xFFFFu) / 32767.5) - 1.0;
		}
		return v.shValue;
	default:
		return 0.0;
	}
}

double StudioSamplerDsp::sampleInterpolated(double pos) const
{
	if (m_samples.empty()) { return 0.0; }
	const std::size_t idx = static_cast<std::size_t>(std::max(0.0, pos));
	if (idx >= m_samples.size()) { return 0.0; }
	const double frac = pos - static_cast<double>(idx);
	const double s0 = static_cast<double>(m_samples[idx]);
	const double s1 = (idx + 1 < m_samples.size()) ? static_cast<double>(m_samples[idx + 1]) : s0;
	return s0 + (s1 - s0) * frac;
}

double StudioSamplerDsp::processFilter(VoiceState& v, double x, double cutoffHz)
{
	if (m_params.filterMode == FilterMode::Off) { return x; }
	const double fc = std::clamp(cutoffHz, 20.0, m_sampleRate * 0.45);
	const double g = std::tan(kPi * fc / m_sampleRate);
	const double k = 1.0 / std::clamp(m_params.resonance, 0.2, 12.0);
	const double a1 = 1.0 / (1.0 + g * (g + k));
	const double a2 = g * a1;
	const double a3 = g * a2;

	const double v3 = x - v.svfIc2;
	const double v1 = a1 * v.svfIc1 + a2 * v3;
	const double v2 = v.svfIc2 + a2 * v.svfIc1 + a3 * v3;
	v.svfIc1 = 2.0 * v1 - v.svfIc1;
	v.svfIc2 = 2.0 * v2 - v.svfIc2;

	double y = v2;
	switch (m_params.filterMode)
	{
	case FilterMode::LowPass:  y = v2; break;
	case FilterMode::BandPass: y = v1; break;
	case FilterMode::HighPass: y = x - k * v1 - v2; break;
	case FilterMode::Notch:    y = x - k * v1; break;
	case FilterMode::Off:
	default:                   y = x; break;
	}
	if (m_params.drive > 0.001)
	{
		const double d = 1.0 + m_params.drive * 4.0;
		y = std::tanh(y * d) / std::tanh(d);
	}
	return y;
}

void StudioSamplerDsp::processBlock(float* left, float* right, std::size_t frames)
{
	const double dt = 1.0 / m_sampleRate;
	const std::size_t endIdx = (m_params.endSample > 0 && m_params.endSample <= m_samples.size())
		? m_params.endSample
		: m_samples.size();
	const std::size_t loopStart = std::min(m_params.loopStartSample, endIdx);
	const std::size_t loopEnd = (m_params.loopEndSample > loopStart && m_params.loopEndSample <= endIdx)
		? m_params.loopEndSample
		: endIdx;

	for (std::size_t f = 0; f < frames; ++f)
	{
		double sum = 0.0;
		for (auto& v : m_voices)
		{
			if (!v.active) { continue; }
			const double vol = evalAdsr(m_params.volEnv, v);
			if (v.releasing && vol <= 0.0001)
			{
				v.active = false;
				continue;
			}
			const double lfoVal = evalLfo(v, dt) * m_params.lfo.amount;
			const double raw = sampleInterpolated(v.phase);
			const double filtEnv = evalAdsr(m_params.filterEnv, v);
			const double cutoffMod = m_params.cutoffHz * std::pow(2.0, lfoVal * 2.0 + (filtEnv - 0.5) * 0.25);
			const double filtered = processFilter(v, raw, cutoffMod);
			sum += filtered * vol * v.velocity;

			v.envTimeSec += dt;
			if (v.releasing) { v.relTimeSec += dt; }

			v.phase += v.phaseInc * (1.0 + lfoVal * 0.02);
			if (m_params.loopEnabled && loopEnd > loopStart)
			{
				if (v.phase >= static_cast<double>(loopEnd))
				{
					v.phase = static_cast<double>(loopStart) + std::fmod(v.phase - static_cast<double>(loopStart),
						static_cast<double>(loopEnd - loopStart));
				}
			}
			else if (v.phase >= static_cast<double>(endIdx))
			{
				v.active = false;
			}
		}
		left[f] = static_cast<float>(sum);
		right[f] = static_cast<float>(sum);
	}
}

} // namespace lmms::sampler

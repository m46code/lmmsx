/*
 * SpectralQ4Effect.cpp - LMMS native effect plugin wrapper for SpectralQ4
 */

#include "SpectralQ4Effect.h"

#include "Engine.h"
#include "embed.h"
#include "plugin_export.h"

#include <algorithm>
#include <cmath>

namespace lmms
{

extern "C"
{

Plugin::Descriptor PLUGIN_EXPORT spectralq4_plugin_descriptor =
{
	LMMS_STRINGIFY(PLUGIN_NAME),
	"SpectralQ4",
	QT_TRANSLATE_NOOP("PluginBrowser", "24-band 64-bit dynamic & spectral EQ with EQ Sketch, Match and M/S"),
	"LMMS SpectralQ4 Contributors",
	0x0110,
	Plugin::Type::Effect,
	new PixmapLoader("lmms-plugin-logo"),
	nullptr,
	nullptr,
};

} // extern "C"

SpectralQ4Effect::SpectralQ4Effect(Model* parent, const Plugin::Descriptor::SubPluginFeatures::Key* key)
	: Effect(&spectralq4_plugin_descriptor, parent, key)
	, m_controls(this)
{
	const double sr = static_cast<double>(Engine::audioEngine()->outputSampleRate());
	m_lastSampleRate = (sr > 1000.0) ? sr : 44100.0;
	m_dsp.prepare(m_lastSampleRate);
	m_scratchL.resize(2048, 0.0f);
	m_scratchR.resize(2048, 0.0f);
}

Effect::ProcessStatus SpectralQ4Effect::processImpl(SampleFrame* buf, const f_cnt_t frames)
{
	if (frames <= 0)
	{
		return ProcessStatus::ContinueIfNotQuiet;
	}

	const auto count = static_cast<std::size_t>(frames);
	if (m_scratchL.size() < count)
	{
		m_scratchL.resize(count, 0.0f);
		m_scratchR.resize(count, 0.0f);
	}

	const double sr = static_cast<double>(Engine::audioEngine()->outputSampleRate());
	if (sr > 1000.0 && std::abs(sr - m_lastSampleRate) > 1.0)
	{
		std::lock_guard<std::mutex> lock(m_dspMutex);
		m_lastSampleRate = sr;
		m_dsp.prepare(sr);
	}

	for (f_cnt_t f = 0; f < frames; ++f)
	{
		m_scratchL[static_cast<std::size_t>(f)] = buf[f][0];
		m_scratchR[static_cast<std::size_t>(f)] = buf[f][1];
	}

	{
		std::lock_guard<std::mutex> lock(m_dspMutex);
		m_dsp.processBlock(m_scratchL.data(), m_scratchR.data(), count);
	}

	const float wet = wetLevel();
	const float dry = dryLevel();
	for (f_cnt_t f = 0; f < frames; ++f)
	{
		const auto idx = static_cast<std::size_t>(f);
		buf[f][0] = buf[f][0] * dry + m_scratchL[idx] * wet;
		buf[f][1] = buf[f][1] * dry + m_scratchR[idx] * wet;
	}

	return ProcessStatus::ContinueIfNotQuiet;
}

void SpectralQ4Effect::syncBandToDsp(std::size_t index, const spectralq4::BandParams& params)
{
	std::lock_guard<std::mutex> lock(m_dspMutex);
	m_dsp.setBandParams(index, params);
}

void SpectralQ4Effect::syncGlobalToDsp(const spectralq4::GlobalParams& params)
{
	std::lock_guard<std::mutex> lock(m_dspMutex);
	m_dsp.setGlobalParams(params);
}

spectralq4::DspSnapshot SpectralQ4Effect::captureSnapshot()
{
	std::lock_guard<std::mutex> lock(m_dspMutex);
	return m_dsp.captureSnapshot();
}

void SpectralQ4Effect::restoreSnapshot(const spectralq4::DspSnapshot& snap)
{
	std::lock_guard<std::mutex> lock(m_dspMutex);
	m_dsp.restoreSnapshot(snap);
}

void SpectralQ4Effect::applyPreset(spectralq4::QuickPreset preset)
{
	std::lock_guard<std::mutex> lock(m_dspMutex);
	m_dsp.applyQuickPreset(preset);
}

void SpectralQ4Effect::fitSketchCurve(const std::vector<double>& freqsHz, const std::vector<double>& gainsDb)
{
	std::lock_guard<std::mutex> lock(m_dspMutex);
	m_dsp.fitBandsFromSketchCurve(freqsHz, gainsDb, 8);
}

void SpectralQ4Effect::captureReferenceSpectrum()
{
	std::lock_guard<std::mutex> lock(m_dspMutex);
	m_dsp.captureReferenceSpectrum();
}

void SpectralQ4Effect::matchToReferenceSpectrum(std::size_t maxBands)
{
	std::lock_guard<std::mutex> lock(m_dspMutex);
	m_dsp.matchToReferenceSpectrum(maxBands);
}

extern "C"
{

PLUGIN_EXPORT Plugin* lmms_plugin_main(Model* parent, void* data)
{
	return new SpectralQ4Effect(parent, static_cast<const Plugin::Descriptor::SubPluginFeatures::Key*>(data));
}

} // extern "C"

} // namespace lmms

/*
 * SpectralQ4Effect.h - LMMS native effect plugin wrapper for SpectralQ4
 *
 * Clean-room original EQ plugin inspired by modern dynamic/spectral mastering EQs.
 */

#ifndef LMMS_SPECTRALQ4_EFFECT_H
#define LMMS_SPECTRALQ4_EFFECT_H

#include "Effect.h"
#include "SpectralQ4Controls.h"
#include "SpectralQ4Dsp.h"

#include <mutex>
#include <vector>

namespace lmms
{

class SpectralQ4Effect : public Effect
{
public:
	SpectralQ4Effect(Model* parent, const Descriptor::SubPluginFeatures::Key* key);
	~SpectralQ4Effect() override = default;

	ProcessStatus processImpl(SampleFrame* buf, const f_cnt_t frames) override;

	EffectControls* controls() override
	{
		return &m_controls;
	}

	spectralq4::SpectralQ4Dsp& dsp() { return m_dsp; }
	const spectralq4::SpectralQ4Dsp& dsp() const { return m_dsp; }

	void syncBandToDsp(std::size_t index, const spectralq4::BandParams& params);
	void syncGlobalToDsp(const spectralq4::GlobalParams& params);
	spectralq4::DspSnapshot captureSnapshot();
	void restoreSnapshot(const spectralq4::DspSnapshot& snap);
	void applyPreset(spectralq4::QuickPreset preset);
	void fitSketchCurve(const std::vector<double>& freqsHz, const std::vector<double>& gainsDb);
	void captureReferenceSpectrum();
	void matchToReferenceSpectrum(std::size_t maxBands = 8);

private:
	SpectralQ4Controls m_controls;
	spectralq4::SpectralQ4Dsp m_dsp;
	std::vector<float> m_scratchL;
	std::vector<float> m_scratchR;
	double m_lastSampleRate = 0.0;
	std::mutex m_dspMutex;
};

} // namespace lmms

#endif // LMMS_SPECTRALQ4_EFFECT_H

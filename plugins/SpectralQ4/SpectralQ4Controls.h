/*
 * SpectralQ4Controls.h - LMMS EffectControls for SpectralQ4 (serialization & UI bridge)
 */

#ifndef LMMS_SPECTRALQ4_CONTROLS_H
#define LMMS_SPECTRALQ4_CONTROLS_H

#include "EffectControls.h"
#include "SpectralQ4Dsp.h"

namespace lmms
{

class SpectralQ4Effect;

class SpectralQ4Controls : public EffectControls
{
	Q_OBJECT
public:
	explicit SpectralQ4Controls(SpectralQ4Effect* effect);
	~SpectralQ4Controls() override = default;

	void saveSettings(QDomDocument& doc, QDomElement& parent) override;
	void loadSettings(const QDomElement& parent) override;

	inline QString nodeName() const override
	{
		return "SpectralQ4";
	}

	int controlCount() override
	{
		return static_cast<int>(spectralq4::kMaxBands * 6 + 6);
	}

	gui::EffectControlDialog* createView() override;

	SpectralQ4Effect* effect() const { return m_effect; }

private:
	SpectralQ4Effect* m_effect;
};

} // namespace lmms

#endif // LMMS_SPECTRALQ4_CONTROLS_H

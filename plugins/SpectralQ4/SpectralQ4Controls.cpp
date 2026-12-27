/*
 * SpectralQ4Controls.cpp - XML save/load & view creation for SpectralQ4
 */

#include "SpectralQ4Controls.h"
#include "SpectralQ4Dialog.h"
#include "SpectralQ4Effect.h"

#include <QDomDocument>
#include <QDomElement>

namespace lmms
{

SpectralQ4Controls::SpectralQ4Controls(SpectralQ4Effect* effect)
	: EffectControls(effect)
	, m_effect(effect)
{
}

void SpectralQ4Controls::saveSettings(QDomDocument& doc, QDomElement& parent)
{
	const auto& g = m_effect->dsp().globalParams();
	parent.setAttribute("mode", static_cast<int>(g.mode));
	parent.setAttribute("linearPhaseRes", static_cast<int>(g.linearPhaseRes));
	parent.setAttribute("character", static_cast<int>(g.character));
	parent.setAttribute("autoGain", g.autoGain ? 1 : 0);
	parent.setAttribute("gainScale", g.gainScale);
	parent.setAttribute("phaseInvert", g.phaseInvert ? 1 : 0);
	parent.setAttribute("outputGainDb", g.outputGainDb);
	parent.setAttribute("outputPan", g.outputPan);
	parent.setAttribute("globalTiltDb", g.globalTiltDb);
	parent.setAttribute("harmonicExciter", g.harmonicExciter);
	parent.setAttribute("bypassed", g.bypassed ? 1 : 0);
	parent.setAttribute("analyzerShowPre", g.analyzerShowPre ? 1 : 0);
	parent.setAttribute("analyzerShowPost", g.analyzerShowPost ? 1 : 0);
	parent.setAttribute("analyzerFreeze", g.analyzerFreeze ? 1 : 0);
	parent.setAttribute("analyzerTiltDbPerOct", g.analyzerTiltDbPerOct);
	parent.setAttribute("collisionHighlight", g.collisionHighlight ? 1 : 0);

	for (std::size_t i = 0; i < spectralq4::kMaxBands; ++i)
	{
		const auto& b = m_effect->dsp().bandParams(i);
		QDomElement be = doc.createElement("band");
		be.setAttribute("index", static_cast<int>(i));
		be.setAttribute("enabled", b.enabled ? 1 : 0);
		be.setAttribute("solo", b.solo ? 1 : 0);
		be.setAttribute("muted", b.muted ? 1 : 0);
		be.setAttribute("shape", static_cast<int>(b.shape));
		be.setAttribute("slope", static_cast<int>(b.slope));
		be.setAttribute("placement", static_cast<int>(b.placement));
		be.setAttribute("freqHz", b.freqHz);
		be.setAttribute("gainDb", b.gainDb);
		be.setAttribute("q", b.q);
		be.setAttribute("dynamicEnabled", b.dynamicEnabled ? 1 : 0);
		be.setAttribute("dynamicRangeDb", b.dynamicRangeDb);
		be.setAttribute("dynamicThresholdDb", b.dynamicThresholdDb);
		be.setAttribute("dynamicAutoThreshold", b.dynamicAutoThreshold ? 1 : 0);
		be.setAttribute("attackMs", b.attackMs);
		be.setAttribute("releaseMs", b.releaseMs);
		be.setAttribute("spectralEnabled", b.spectralEnabled ? 1 : 0);
		be.setAttribute("spectralAmount", b.spectralAmount);
		be.setAttribute("spectralDensity", b.spectralDensity);
		parent.appendChild(be);
	}
}

void SpectralQ4Controls::loadSettings(const QDomElement& parent)
{
	spectralq4::GlobalParams g;
	g.mode = static_cast<spectralq4::ProcessingMode>(parent.attribute("mode", "0").toInt());
	g.linearPhaseRes = static_cast<spectralq4::LinearPhaseResolution>(parent.attribute("linearPhaseRes", "1").toInt());
	g.character = static_cast<spectralq4::CharacterMode>(parent.attribute("character", "0").toInt());
	g.autoGain = (parent.attribute("autoGain", "0").toInt() != 0);
	g.gainScale = parent.attribute("gainScale", "1.0").toDouble();
	g.phaseInvert = (parent.attribute("phaseInvert", "0").toInt() != 0);
	g.outputGainDb = parent.attribute("outputGainDb", "0.0").toDouble();
	g.outputPan = parent.attribute("outputPan", "0.0").toDouble();
	g.globalTiltDb = parent.attribute("globalTiltDb", "0.0").toDouble();
	g.harmonicExciter = parent.attribute("harmonicExciter", "0.0").toDouble();
	g.bypassed = (parent.attribute("bypassed", "0").toInt() != 0);
	g.analyzerShowPre = (parent.attribute("analyzerShowPre", "1").toInt() != 0);
	g.analyzerShowPost = (parent.attribute("analyzerShowPost", "1").toInt() != 0);
	g.analyzerFreeze = (parent.attribute("analyzerFreeze", "0").toInt() != 0);
	g.analyzerTiltDbPerOct = parent.attribute("analyzerTiltDbPerOct", "4.5").toDouble();
	g.collisionHighlight = (parent.attribute("collisionHighlight", "1").toInt() != 0);
	m_effect->syncGlobalToDsp(g);

	QDomNode node = parent.firstChild();
	while (!node.isNull())
	{
		QDomElement be = node.toElement();
		if (!be.isNull() && be.tagName() == "band")
		{
			const int idx = be.attribute("index", "-1").toInt();
			if (idx >= 0 && static_cast<std::size_t>(idx) < spectralq4::kMaxBands)
			{
				spectralq4::BandParams b;
				b.enabled = (be.attribute("enabled", "0").toInt() != 0);
				b.solo = (be.attribute("solo", "0").toInt() != 0);
				b.muted = (be.attribute("muted", "0").toInt() != 0);
				b.shape = static_cast<spectralq4::FilterShape>(be.attribute("shape", "0").toInt());
				b.slope = static_cast<spectralq4::Slope>(be.attribute("slope", "1").toInt());
				b.placement = static_cast<spectralq4::StereoPlacement>(be.attribute("placement", "0").toInt());
				b.freqHz = be.attribute("freqHz", "1000.0").toDouble();
				b.gainDb = be.attribute("gainDb", "0.0").toDouble();
				b.q = be.attribute("q", "1.0").toDouble();
				b.dynamicEnabled = (be.attribute("dynamicEnabled", "0").toInt() != 0);
				b.dynamicRangeDb = be.attribute("dynamicRangeDb", "0.0").toDouble();
				b.dynamicThresholdDb = be.attribute("dynamicThresholdDb", "-18.0").toDouble();
				b.dynamicAutoThreshold = (be.attribute("dynamicAutoThreshold", "1").toInt() != 0);
				b.attackMs = be.attribute("attackMs", "10.0").toDouble();
				b.releaseMs = be.attribute("releaseMs", "120.0").toDouble();
				b.spectralEnabled = (be.attribute("spectralEnabled", "0").toInt() != 0);
				b.spectralAmount = be.attribute("spectralAmount", "0.5").toDouble();
				b.spectralDensity = be.attribute("spectralDensity", "0.5").toDouble();
				m_effect->syncBandToDsp(static_cast<std::size_t>(idx), b);
			}
		}
		node = node.nextSibling();
	}
}

gui::EffectControlDialog* SpectralQ4Controls::createView()
{
	return new gui::SpectralQ4Dialog(this);
}

} // namespace lmms

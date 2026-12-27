/*
 * StudioSamplerDialog.h - Clean-room Qt UI for StudioSampler (FL-style sampler workflow)
 *
 * Pure ASCII string literals for Windows 10 MSVC compatibility without /utf-8.
 */

#ifndef LMMS_GUI_STUDIO_SAMPLER_DIALOG_H
#define LMMS_GUI_STUDIO_SAMPLER_DIALOG_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "StudioSamplerDsp.h"

#include <QWidget>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QPushButton;
class QSpinBox;

namespace lmms::gui
{

class StudioWaveformView : public QWidget
{
	Q_OBJECT
public:
	explicit StudioWaveformView(sampler::StudioSamplerDsp* dsp, QWidget* parent = nullptr);
	QSize sizeHint() const override { return QSize(560, 140); }

protected:
	void paintEvent(QPaintEvent* event) override;

private:
	sampler::StudioSamplerDsp* m_dsp = nullptr;
};

class StudioSamplerDialog : public QWidget
{
	Q_OBJECT
public:
	explicit StudioSamplerDialog(sampler::StudioSamplerDsp* dsp, QWidget* parent = nullptr);

private slots:
	void onParamsChanged();
	void onNormalize();
	void onReverse();
	void onFadeIn();
	void onFadeOut();
	void onSoftClip();
	void onTiltEq();

private:
	void applyTheme();

	sampler::StudioSamplerDsp* m_dsp = nullptr;
	StudioWaveformView* m_waveView = nullptr;
	QSpinBox* m_rootNoteSpin = nullptr;
	QSpinBox* m_semiSpin = nullptr;
	QDoubleSpinBox* m_fineSpin = nullptr;
	QDoubleSpinBox* m_stretchSpin = nullptr;
	QSpinBox* m_cutSpin = nullptr;
	QSpinBox* m_cutBySpin = nullptr;
	QSpinBox* m_polySpin = nullptr;
	QCheckBox* m_loopCheck = nullptr;
	QComboBox* m_filterModeCombo = nullptr;
	QDoubleSpinBox* m_cutoffSpin = nullptr;
	QDoubleSpinBox* m_resSpin = nullptr;
	QDoubleSpinBox* m_driveSpin = nullptr;
	QComboBox* m_lfoShapeCombo = nullptr;
	QDoubleSpinBox* m_lfoRateSpin = nullptr;
	QCheckBox* m_lfoSyncCheck = nullptr;
	QDoubleSpinBox* m_lfoAmtSpin = nullptr;
};

} // namespace lmms::gui

#endif // LMMS_GUI_STUDIO_SAMPLER_DIALOG_H

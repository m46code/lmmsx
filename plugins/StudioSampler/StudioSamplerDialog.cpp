/*
 * StudioSamplerDialog.cpp - Clean-room Qt UI implementation for StudioSampler
 */

#include "StudioSamplerDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace lmms::gui
{

StudioWaveformView::StudioWaveformView(sampler::StudioSamplerDsp* dsp, QWidget* parent)
	: QWidget(parent)
	, m_dsp(dsp)
{
	setMinimumHeight(130);
}

void StudioWaveformView::paintEvent(QPaintEvent* /*event*/)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);
	p.fillRect(rect(), QColor(14, 17, 22));
	p.setPen(QColor(44, 52, 66));
	p.drawRect(rect().adjusted(0, 0, -1, -1));

	const double midY = height() * 0.5;
	p.setPen(QColor(34, 42, 54));
	p.drawLine(QPointF(0, midY), QPointF(width(), midY));

	if (!m_dsp || m_dsp->sampleBuffer().empty())
	{
		p.setPen(QColor(138, 152, 172));
		p.drawText(rect(), Qt::AlignCenter, tr("Drop sample here"));
		return;
	}

	const auto& buf = m_dsp->sampleBuffer();
	const auto& pr = m_dsp->params();
	const std::size_t n = buf.size();
	const int w = std::max(1, width());

	// Shade loop region
	if (pr.loopEnabled && pr.loopEndSample > pr.loopStartSample)
	{
		const double lx0 = width() * (static_cast<double>(pr.loopStartSample) / n);
		const double lx1 = width() * (static_cast<double>(pr.loopEndSample) / n);
		p.fillRect(QRectF(lx0, 1, lx1 - lx0, height() - 2), QColor(242, 159, 75, 36));
	}

	p.setPen(QPen(QColor(42, 209, 201), 1.2));
	for (int x = 0; x < w; ++x)
	{
		const std::size_t i0 = (static_cast<std::size_t>(x) * n) / static_cast<std::size_t>(w);
		const std::size_t i1 = std::min(n, ((static_cast<std::size_t>(x + 1) * n) / static_cast<std::size_t>(w)) + 1);
		float mn = 0.0f;
		float mx = 0.0f;
		for (std::size_t i = i0; i < i1; ++i)
		{
			mn = std::min(mn, buf[i]);
			mx = std::max(mx, buf[i]);
		}
		p.drawLine(QPointF(x, midY - mx * (midY - 6.0)), QPointF(x, midY - mn * (midY - 6.0)));
	}
}

StudioSamplerDialog::StudioSamplerDialog(sampler::StudioSamplerDsp* dsp, QWidget* parent)
	: QWidget(parent)
	, m_dsp(dsp)
{
	setWindowTitle(tr("StudioSampler"));
	applyTheme();

	auto* root = new QVBoxLayout(this);
	root->setContentsMargins(8, 8, 8, 8);
	root->setSpacing(6);

	auto* title = new QLabel(tr("STUDIOSAMPLER"));
	title->setStyleSheet("color: #2AD1C9; font-weight: bold; letter-spacing: 1px;");
	root->addWidget(title);

	m_waveView = new StudioWaveformView(m_dsp, this);
	root->addWidget(m_waveView, 1);

	// Precomputed sample FX bar
	auto* fxBar = new QHBoxLayout();
	auto* normBtn = new QPushButton(tr("Normalize"));
	auto* revBtn = new QPushButton(tr("Reverse"));
	auto* fiBtn = new QPushButton(tr("Fade In"));
	auto* foBtn = new QPushButton(tr("Fade Out"));
	auto* clipBtn = new QPushButton(tr("Soft Clip"));
	auto* tiltBtn = new QPushButton(tr("Tilt +2dB"));
	fxBar->addWidget(normBtn);
	fxBar->addWidget(revBtn);
	fxBar->addWidget(fiBtn);
	fxBar->addWidget(foBtn);
	fxBar->addWidget(clipBtn);
	fxBar->addWidget(tiltBtn);
	fxBar->addStretch(1);
	root->addLayout(fxBar);

	// Controls grid
	auto* grid = new QGridLayout();
	m_rootNoteSpin = new QSpinBox(); m_rootNoteSpin->setRange(0, 127); m_rootNoteSpin->setValue(60);
	m_semiSpin = new QSpinBox(); m_semiSpin->setRange(-24, 24);
	m_fineSpin = new QDoubleSpinBox(); m_fineSpin->setRange(-100.0, 100.0); m_fineSpin->setSuffix(" ct");
	m_stretchSpin = new QDoubleSpinBox(); m_stretchSpin->setRange(0.25, 4.0); m_stretchSpin->setValue(1.0); m_stretchSpin->setSingleStep(0.05);
	m_cutSpin = new QSpinBox(); m_cutSpin->setRange(0, 16);
	m_cutBySpin = new QSpinBox(); m_cutBySpin->setRange(0, 16);
	m_polySpin = new QSpinBox(); m_polySpin->setRange(1, 32); m_polySpin->setValue(16);
	m_loopCheck = new QCheckBox(tr("Loop"));

	m_filterModeCombo = new QComboBox();
	m_filterModeCombo->addItems({tr("Off"), tr("LP"), tr("BP"), tr("HP"), tr("Notch")});
	m_filterModeCombo->setCurrentIndex(1);
	m_cutoffSpin = new QDoubleSpinBox(); m_cutoffSpin->setRange(20.0, 20000.0); m_cutoffSpin->setValue(18000.0); m_cutoffSpin->setSuffix(" Hz");
	m_resSpin = new QDoubleSpinBox(); m_resSpin->setRange(0.2, 12.0); m_resSpin->setValue(0.707); m_resSpin->setSingleStep(0.1);
	m_driveSpin = new QDoubleSpinBox(); m_driveSpin->setRange(0.0, 1.0); m_driveSpin->setSingleStep(0.05);

	m_lfoShapeCombo = new QComboBox();
	m_lfoShapeCombo->addItems({tr("Sine"), tr("Tri"), tr("Saw"), tr("Square"), tr("S&H")});
	m_lfoRateSpin = new QDoubleSpinBox(); m_lfoRateSpin->setRange(0.05, 32.0); m_lfoRateSpin->setValue(2.0); m_lfoRateSpin->setSuffix(" Hz");
	m_lfoSyncCheck = new QCheckBox(tr("Sync"));
	m_lfoAmtSpin = new QDoubleSpinBox(); m_lfoAmtSpin->setRange(0.0, 1.0); m_lfoAmtSpin->setSingleStep(0.05);

	grid->addWidget(new QLabel(tr("Root")), 0, 0); grid->addWidget(m_rootNoteSpin, 0, 1);
	grid->addWidget(new QLabel(tr("Semi")), 0, 2); grid->addWidget(m_semiSpin, 0, 3);
	grid->addWidget(new QLabel(tr("Fine")), 0, 4); grid->addWidget(m_fineSpin, 0, 5);
	grid->addWidget(new QLabel(tr("Stretch")), 0, 6); grid->addWidget(m_stretchSpin, 0, 7);

	grid->addWidget(new QLabel(tr("Cut")), 1, 0); grid->addWidget(m_cutSpin, 1, 1);
	grid->addWidget(new QLabel(tr("CutBy")), 1, 2); grid->addWidget(m_cutBySpin, 1, 3);
	grid->addWidget(new QLabel(tr("Poly")), 1, 4); grid->addWidget(m_polySpin, 1, 5);
	grid->addWidget(m_loopCheck, 1, 6, 1, 2);

	grid->addWidget(new QLabel(tr("Filter")), 2, 0); grid->addWidget(m_filterModeCombo, 2, 1);
	grid->addWidget(new QLabel(tr("Cutoff")), 2, 2); grid->addWidget(m_cutoffSpin, 2, 3);
	grid->addWidget(new QLabel(tr("Res")), 2, 4); grid->addWidget(m_resSpin, 2, 5);
	grid->addWidget(new QLabel(tr("Drive")), 2, 6); grid->addWidget(m_driveSpin, 2, 7);

	grid->addWidget(new QLabel(tr("LFO")), 3, 0); grid->addWidget(m_lfoShapeCombo, 3, 1);
	grid->addWidget(new QLabel(tr("Rate")), 3, 2); grid->addWidget(m_lfoRateSpin, 3, 3);
	grid->addWidget(m_lfoSyncCheck, 3, 4);
	grid->addWidget(new QLabel(tr("Amt")), 3, 6); grid->addWidget(m_lfoAmtSpin, 3, 7);
	root->addLayout(grid);

	connect(normBtn, &QPushButton::clicked, this, &StudioSamplerDialog::onNormalize);
	connect(revBtn, &QPushButton::clicked, this, &StudioSamplerDialog::onReverse);
	connect(fiBtn, &QPushButton::clicked, this, &StudioSamplerDialog::onFadeIn);
	connect(foBtn, &QPushButton::clicked, this, &StudioSamplerDialog::onFadeOut);
	connect(clipBtn, &QPushButton::clicked, this, &StudioSamplerDialog::onSoftClip);
	connect(tiltBtn, &QPushButton::clicked, this, &StudioSamplerDialog::onTiltEq);

	connect(m_rootNoteSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &StudioSamplerDialog::onParamsChanged);
	connect(m_semiSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &StudioSamplerDialog::onParamsChanged);
	connect(m_fineSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &StudioSamplerDialog::onParamsChanged);
	connect(m_stretchSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &StudioSamplerDialog::onParamsChanged);
	connect(m_cutSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &StudioSamplerDialog::onParamsChanged);
	connect(m_cutBySpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &StudioSamplerDialog::onParamsChanged);
	connect(m_polySpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &StudioSamplerDialog::onParamsChanged);
	connect(m_loopCheck, &QCheckBox::toggled, this, &StudioSamplerDialog::onParamsChanged);
	connect(m_filterModeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &StudioSamplerDialog::onParamsChanged);
	connect(m_cutoffSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &StudioSamplerDialog::onParamsChanged);
	connect(m_resSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &StudioSamplerDialog::onParamsChanged);
	connect(m_driveSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &StudioSamplerDialog::onParamsChanged);
	connect(m_lfoShapeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &StudioSamplerDialog::onParamsChanged);
	connect(m_lfoRateSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &StudioSamplerDialog::onParamsChanged);
	connect(m_lfoSyncCheck, &QCheckBox::toggled, this, &StudioSamplerDialog::onParamsChanged);
	connect(m_lfoAmtSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &StudioSamplerDialog::onParamsChanged);

	resize(600, 340);
}

void StudioSamplerDialog::applyTheme()
{
	setStyleSheet(
		"QWidget { background-color: #12161D; color: #E2E8F0; font-size: 11px; }"
		"QPushButton { background-color: #1D2430; border: 1px solid #303949; border-radius: 3px; padding: 3px 8px; }"
		"QPushButton:hover { border-color: #2AD1C9; }"
		"QComboBox, QSpinBox, QDoubleSpinBox { background-color: #181D26; border: 1px solid #2E3746; border-radius: 3px; padding: 2px 4px; }");
}

void StudioSamplerDialog::onParamsChanged()
{
	if (!m_dsp) { return; }
	auto p = m_dsp->params();
	p.rootNote = m_rootNoteSpin->value();
	p.semitoneShift = m_semiSpin->value();
	p.fineCents = m_fineSpin->value();
	p.timeStretchRatio = m_stretchSpin->value();
	p.cutGroup = m_cutSpin->value();
	p.cutByGroup = m_cutBySpin->value();
	p.maxPolyphony = static_cast<std::size_t>(m_polySpin->value());
	p.loopEnabled = m_loopCheck->isChecked();
	p.filterMode = static_cast<sampler::FilterMode>(m_filterModeCombo->currentIndex());
	p.cutoffHz = m_cutoffSpin->value();
	p.resonance = m_resSpin->value();
	p.drive = m_driveSpin->value();
	p.lfo.shape = static_cast<sampler::LfoShape>(m_lfoShapeCombo->currentIndex());
	p.lfo.rateHz = m_lfoRateSpin->value();
	p.lfo.tempoSync = m_lfoSyncCheck->isChecked();
	p.lfo.amount = m_lfoAmtSpin->value();
	m_dsp->setParams(p);
	m_waveView->update();
}

void StudioSamplerDialog::onNormalize() { if (m_dsp) { m_dsp->applyNormalize(); m_waveView->update(); } }
void StudioSamplerDialog::onReverse()   { if (m_dsp) { m_dsp->applyReverse(); m_waveView->update(); } }
void StudioSamplerDialog::onFadeIn()    { if (m_dsp) { m_dsp->applyFadeIn(m_dsp->sampleBuffer().size() / 10); m_waveView->update(); } }
void StudioSamplerDialog::onFadeOut()   { if (m_dsp) { m_dsp->applyFadeOut(m_dsp->sampleBuffer().size() / 8); m_waveView->update(); } }
void StudioSamplerDialog::onSoftClip()  { if (m_dsp) { m_dsp->applySoftClipBoost(2.0f); m_waveView->update(); } }
void StudioSamplerDialog::onTiltEq()    { if (m_dsp) { m_dsp->applyTiltEq(2.0); m_waveView->update(); } }

} // namespace lmms::gui

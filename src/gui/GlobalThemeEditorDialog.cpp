/*
 * GlobalThemeEditorDialog.cpp - Standalone FL Studio-style Global Theme Editor
 *
 * Clean-room original C++17 / Qt; pure ASCII for Windows 10 MSVC without /utf-8.
 */

#include "GlobalThemeEditorDialog.h"

#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

namespace lmms::gui
{

GlobalThemeEditorDialog::GlobalThemeEditorDialog(studio::ThemeTweaker* tweaker, QWidget* parent)
	: QDialog(parent)
	, m_tweaker(tweaker)
{
	setWindowTitle("Global Theme Editor (FL Style)");
	resize(420, 340);

	if (m_tweaker)
	{
		// Strictly mutually exclusive: activating Global closes PerElement editor
		m_tweaker->setActiveMode(studio::ActiveThemeMode::Global);
		m_tweaker->addChangeListener([this](const studio::ThemeState&) {
			if (m_tweaker && m_tweaker->activeMode() != studio::ActiveThemeMode::Global)
			{
				close();
				return;
			}
			applyDialogTheme();
		});
	}

	auto* root = new QVBoxLayout(this);
	auto* form = new QFormLayout();

	m_presetCombo = new QComboBox(this);
	for (const auto& name : studio::ThemeTweaker::builtinPresetNames())
	{
		m_presetCombo->addItem(QString::fromStdString(name));
	}
	form->addRow("Dark Preset:", m_presetCombo);

	auto makeSlider = [&](int minV, int maxV, int val) {
		auto* s = new QSlider(Qt::Horizontal, this);
		s->setRange(minV, maxV);
		s->setValue(val);
		connect(s, &QSlider::valueChanged, this, &GlobalThemeEditorDialog::onSliderChanged);
		return s;
	};

	m_hueSlider = makeSlider(-180, 180, 0);
	m_satSlider = makeSlider(-100, 100, 0);
	m_brightSlider = makeSlider(-100, 100, 0);
	m_contrastSlider = makeSlider(-100, 100, 0);
	m_textContrastSlider = makeSlider(-100, 100, 0);
	m_metersTintSlider = makeSlider(-100, 100, 0);

	form->addRow("Hue Shift:", m_hueSlider);
	form->addRow("Saturation:", m_satSlider);
	form->addRow("Brightness / Lightness:", m_brightSlider);
	form->addRow("Contrast:", m_contrastSlider);
	form->addRow("Text Contrast:", m_textContrastSlider);
	form->addRow("Meters / Highlight Tint:", m_metersTintSlider);
	root->addLayout(form);

	auto* note = new QLabel(
		"Global mode applies macro sliders to the base preset palette only.\n"
		"Per-element manual overrides are disabled while this editor is active.",
		this);
	note->setStyleSheet("color: #9CA3AF; font-size: 11px;");
	root->addWidget(note);

	auto* btns = new QHBoxLayout();
	auto* resetBtn = new QPushButton("Reset Macros", this);
	auto* closeBtn = new QPushButton("Close", this);
	btns->addWidget(resetBtn);
	btns->addStretch(1);
	btns->addWidget(closeBtn);
	root->addLayout(btns);

	connect(m_presetCombo, &QComboBox::currentTextChanged, this, &GlobalThemeEditorDialog::onPresetChanged);
	connect(resetBtn, &QPushButton::clicked, this, &GlobalThemeEditorDialog::onResetMacros);
	connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);

	syncSlidersFromState();
	applyDialogTheme();
}

void GlobalThemeEditorDialog::syncSlidersFromState()
{
	if (!m_tweaker) { return; }
	m_updating = true;
	const auto& adj = m_tweaker->globalAdjust();
	m_presetCombo->setCurrentText(QString::fromStdString(m_tweaker->themeName()));
	m_hueSlider->setValue(static_cast<int>(adj.hueShiftDeg));
	m_satSlider->setValue(static_cast<int>(adj.saturation * 100.0));
	m_brightSlider->setValue(static_cast<int>(adj.brightness * 100.0));
	m_contrastSlider->setValue(static_cast<int>(adj.contrast * 100.0));
	m_textContrastSlider->setValue(static_cast<int>(adj.textContrast * 100.0));
	m_metersTintSlider->setValue(static_cast<int>(adj.metersTint * 100.0));
	m_updating = false;
}

void GlobalThemeEditorDialog::onPresetChanged(const QString& name)
{
	if (m_updating || !m_tweaker) { return; }
	m_tweaker->setActiveMode(studio::ActiveThemeMode::Global);
	m_tweaker->applyPreset(name.toStdString());
	syncSlidersFromState();
}

void GlobalThemeEditorDialog::onSliderChanged()
{
	if (m_updating || !m_tweaker) { return; }
	studio::GlobalColorAdjust adj = m_tweaker->globalAdjust();
	adj.hueShiftDeg = static_cast<double>(m_hueSlider->value());
	adj.tintHueDeg = adj.hueShiftDeg;
	adj.saturation = static_cast<double>(m_satSlider->value()) * 0.01;
	adj.brightness = static_cast<double>(m_brightSlider->value()) * 0.01;
	adj.contrast = static_cast<double>(m_contrastSlider->value()) * 0.01;
	adj.textContrast = static_cast<double>(m_textContrastSlider->value()) * 0.01;
	adj.metersTint = static_cast<double>(m_metersTintSlider->value()) * 0.01;
	m_tweaker->setActiveMode(studio::ActiveThemeMode::Global);
	m_tweaker->setGlobalAdjust(adj);
}

void GlobalThemeEditorDialog::onResetMacros()
{
	if (!m_tweaker) { return; }
	m_tweaker->setGlobalAdjust(studio::GlobalColorAdjust{});
	syncSlidersFromState();
}

void GlobalThemeEditorDialog::applyDialogTheme()
{
	if (!m_tweaker) { return; }
	setStyleSheet(QString::fromStdString(m_tweaker->buildGlobalQss()));
}

} // namespace lmms::gui

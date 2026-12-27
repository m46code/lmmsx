/*
 * MidiSketchDialog.cpp - non-destructive MIDISketch dialog for Piano Roll
 *
 * Copyright (c) 2026 LMMS MIDISketch Contributors
 *
 * This file is part of LMMS - https://lmms.io
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public
 * License along with this program (see COPYING); if not, write to the
 * Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301 USA.
 *
 */

#include "MidiSketchDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <chrono>
#include <random>

namespace lmms::gui
{

namespace
{

const char* const kNoteNames[12] = {
	"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};

} // namespace

MidiSketchDialog::MidiSketchDialog(int initialRootPc,
	midisketch::ScaleType initialScale,
	bool hasSelection,
	QWidget* parent)
	: QDialog(parent)
{
	setWindowTitle(tr("MIDISketch - Piano Roll Assistant"));
	setMinimumWidth(460);

	auto* rootLayout = new QVBoxLayout(this);

	// Shared key / scale / apply-mode bar
	auto* topBox = new QGroupBox(tr("Project Key & Output Mode"), this);
	auto* topLayout = new QGridLayout(topBox);

	m_rootCombo = new QComboBox(topBox);
	for (int i = 0; i < 12; ++i)
	{
		m_rootCombo->addItem(QLatin1String(kNoteNames[i]), i);
	}
	m_rootCombo->setCurrentIndex(std::clamp(initialRootPc, 0, 11));

	m_scaleCombo = new QComboBox(topBox);
	for (int s = 0; s <= static_cast<int>(midisketch::ScaleType::Chromatic); ++s)
	{
		const auto st = static_cast<midisketch::ScaleType>(s);
		m_scaleCombo->addItem(QString::fromUtf8(midisketch::scaleName(st)), s);
	}
	m_scaleCombo->setCurrentIndex(static_cast<int>(initialScale));

	m_applyModeCombo = new QComboBox(topBox);
	m_applyModeCombo->addItem(tr("Append to clip"), static_cast<int>(midisketch::ApplyMode::Append));
	m_applyModeCombo->addItem(tr("Replace entire clip"), static_cast<int>(midisketch::ApplyMode::ReplaceClip));
	m_applyModeCombo->addItem(tr("Replace selected range"), static_cast<int>(midisketch::ApplyMode::ReplaceSelection));
	m_applyModeCombo->setCurrentIndex(hasSelection ? 2 : 0);

	topLayout->addWidget(new QLabel(tr("Root:"), topBox), 0, 0);
	topLayout->addWidget(m_rootCombo, 0, 1);
	topLayout->addWidget(new QLabel(tr("Scale:"), topBox), 0, 2);
	topLayout->addWidget(m_scaleCombo, 0, 3);
	topLayout->addWidget(new QLabel(tr("Apply:"), topBox), 1, 0);
	topLayout->addWidget(m_applyModeCombo, 1, 1, 1, 3);
	rootLayout->addWidget(topBox);

	auto* tabs = new QTabWidget(this);

	// === Tab 1: Chord Progressions ===
	auto* chordsTab = new QWidget(tabs);
	auto* chordsLayout = new QVBoxLayout(chordsTab);
	auto* chordsForm = new QFormLayout();

	m_presetCombo = new QComboBox(chordsTab);
	for (int p = 0; p <= static_cast<int>(midisketch::ProgressionPreset::DorianGroove); ++p)
	{
		const auto pr = static_cast<midisketch::ProgressionPreset>(p);
		m_presetCombo->addItem(QString::fromUtf8(midisketch::progressionPresetName(pr)), p);
	}
	m_presetCombo->setCurrentIndex(static_cast<int>(midisketch::ProgressionPreset::DarkTrap));

	m_chordTypeCombo = new QComboBox(chordsTab);
	for (int c = 0; c <= static_cast<int>(midisketch::ChordType::Add9); ++c)
	{
		const auto ct = static_cast<midisketch::ChordType>(c);
		m_chordTypeCombo->addItem(QString::fromUtf8(midisketch::chordTypeName(ct)), c);
	}

	m_chordBarsSpin = new QSpinBox(chordsTab);
	m_chordBarsSpin->setRange(1, 8);
	m_chordBarsSpin->setValue(4);

	m_chordOctaveSpin = new QSpinBox(chordsTab);
	m_chordOctaveSpin->setRange(1, 7);
	m_chordOctaveSpin->setValue(4);

	m_strumSpin = new QSpinBox(chordsTab);
	m_strumSpin->setRange(0, 16);
	m_strumSpin->setSuffix(tr(" ticks"));
	m_strumSpin->setValue(0);

	m_chordVelSpin = new QSpinBox(chordsTab);
	m_chordVelSpin->setRange(1, 200);
	m_chordVelSpin->setValue(100);

	m_voiceLeadingCheck = new QCheckBox(tr("Smart voice leading / inversions"), chordsTab);
	m_voiceLeadingCheck->setChecked(true);

	chordsForm->addRow(tr("Preset:"), m_presetCombo);
	chordsForm->addRow(tr("Chord type:"), m_chordTypeCombo);
	chordsForm->addRow(tr("Bars:"), m_chordBarsSpin);
	chordsForm->addRow(tr("Octave:"), m_chordOctaveSpin);
	chordsForm->addRow(tr("Strum:"), m_strumSpin);
	chordsForm->addRow(tr("Velocity:"), m_chordVelSpin);
	chordsForm->addRow(QString(), m_voiceLeadingCheck);
	chordsLayout->addLayout(chordsForm);

	auto* genChordsBtn = new QPushButton(tr("Generate Chord Progression"), chordsTab);
	connect(genChordsBtn, &QPushButton::clicked, this, [this]() {
		midisketch::ChordProgressionParams params;
		params.rootPitchClass = currentRootPitchClass();
		params.scale = currentScale();
		params.preset = static_cast<midisketch::ProgressionPreset>(m_presetCombo->currentData().toInt());
		params.chordType = static_cast<midisketch::ChordType>(m_chordTypeCombo->currentData().toInt());
		params.bars = m_chordBarsSpin->value();
		params.octave = m_chordOctaveSpin->value();
		params.voiceLeading = m_voiceLeadingCheck->isChecked();
		params.strumTicks = m_strumSpin->value();
		params.velocity = m_chordVelSpin->value();
		params.seed = static_cast<uint32_t>(m_seedSpin->value());
		emit generateChordsRequested(params, currentApplyMode());
	});
	chordsLayout->addWidget(genChordsBtn);
	chordsLayout->addStretch();
	tabs->addTab(chordsTab, tr("Chords"));

	// === Tab 2: Melody / Bass / Arp ===
	auto* melodyTab = new QWidget(tabs);
	auto* melodyLayout = new QVBoxLayout(melodyTab);
	auto* melodyForm = new QFormLayout();

	m_modeCombo = new QComboBox(melodyTab);
	m_modeCombo->addItem(tr("Melody"), static_cast<int>(midisketch::SketchMode::Melody));
	m_modeCombo->addItem(tr("Bassline"), static_cast<int>(midisketch::SketchMode::Bassline));
	m_modeCombo->addItem(tr("Arp"), static_cast<int>(midisketch::SketchMode::Arp));
	m_modeCombo->addItem(tr("Counter-melody"), static_cast<int>(midisketch::SketchMode::CounterMelody));

	m_melodyBarsSpin = new QSpinBox(melodyTab);
	m_melodyBarsSpin->setRange(1, 8);
	m_melodyBarsSpin->setValue(4);

	m_melodyOctaveSpin = new QSpinBox(melodyTab);
	m_melodyOctaveSpin->setRange(1, 7);
	m_melodyOctaveSpin->setValue(5);

	m_densitySpin = new QDoubleSpinBox(melodyTab);
	m_densitySpin->setRange(0.1, 1.0);
	m_densitySpin->setSingleStep(0.05);
	m_densitySpin->setValue(0.65);

	m_syncopationSpin = new QDoubleSpinBox(melodyTab);
	m_syncopationSpin->setRange(0.0, 1.0);
	m_syncopationSpin->setSingleStep(0.05);
	m_syncopationSpin->setValue(0.35);

	m_leapSpin = new QSpinBox(melodyTab);
	m_leapSpin->setRange(1, 24);
	m_leapSpin->setSuffix(tr(" st"));
	m_leapSpin->setValue(7);

	m_noteLenCombo = new QComboBox(melodyTab);
	m_noteLenCombo->addItem(tr("1/4 (48 ticks)"), 48);
	m_noteLenCombo->addItem(tr("1/8 (24 ticks)"), 24);
	m_noteLenCombo->addItem(tr("1/16 (12 ticks)"), 12);
	m_noteLenCombo->addItem(tr("1/32 (6 ticks)"), 6);
	m_noteLenCombo->addItem(tr("1/8T (16 ticks)"), 16);
	m_noteLenCombo->setCurrentIndex(1);

	m_melodyVelSpin = new QSpinBox(melodyTab);
	m_melodyVelSpin->setRange(1, 200);
	m_melodyVelSpin->setValue(105);

	m_followChordsCheck = new QCheckBox(tr("Follow existing clip chords (guide tones)"), melodyTab);
	m_followChordsCheck->setChecked(true);

	auto* seedRow = new QHBoxLayout();
	m_seedSpin = new QSpinBox(melodyTab);
	m_seedSpin->setRange(0, 999999);
	m_seedSpin->setValue(42);
	auto* randSeedBtn = new QPushButton(tr("Randomize Seed"), melodyTab);
	connect(randSeedBtn, &QPushButton::clicked, this, [this]() {
		m_seedSpin->setValue(static_cast<int>(randomSeed() % 1000000u));
	});
	seedRow->addWidget(m_seedSpin);
	seedRow->addWidget(randSeedBtn);

	melodyForm->addRow(tr("Mode:"), m_modeCombo);
	melodyForm->addRow(tr("Bars:"), m_melodyBarsSpin);
	melodyForm->addRow(tr("Octave:"), m_melodyOctaveSpin);
	melodyForm->addRow(tr("Density:"), m_densitySpin);
	melodyForm->addRow(tr("Syncopation:"), m_syncopationSpin);
	melodyForm->addRow(tr("Leap range:"), m_leapSpin);
	melodyForm->addRow(tr("Note length:"), m_noteLenCombo);
	melodyForm->addRow(tr("Velocity:"), m_melodyVelSpin);
	melodyForm->addRow(tr("Seed:"), seedRow);
	melodyForm->addRow(QString(), m_followChordsCheck);
	melodyLayout->addLayout(melodyForm);

	auto* genMelodyBtn = new QPushButton(tr("Generate Sketch"), melodyTab);
	connect(genMelodyBtn, &QPushButton::clicked, this, [this]() {
		midisketch::MelodySketchParams params;
		params.rootPitchClass = currentRootPitchClass();
		params.scale = currentScale();
		params.mode = static_cast<midisketch::SketchMode>(m_modeCombo->currentData().toInt());
		params.bars = m_melodyBarsSpin->value();
		params.octave = m_melodyOctaveSpin->value();
		params.density = static_cast<float>(m_densitySpin->value());
		params.syncopation = static_cast<float>(m_syncopationSpin->value());
		params.leapRange = m_leapSpin->value();
		params.noteLengthTicks = m_noteLenCombo->currentData().toInt();
		params.velocity = m_melodyVelSpin->value();
		params.seed = static_cast<uint32_t>(m_seedSpin->value());
		emit generateMelodyRequested(params, m_followChordsCheck->isChecked(), currentApplyMode());
	});
	melodyLayout->addWidget(genMelodyBtn);
	melodyLayout->addStretch();
	tabs->addTab(melodyTab, tr("Melody / Bass / Arp"));

	// === Tab 3: Polish & Transform ===
	auto* polishTab = new QWidget(tabs);
	auto* polishLayout = new QVBoxLayout(polishTab);

	// Humanize
	auto* humanizeRow = new QHBoxLayout();
	m_humanizeTimeSpin = new QSpinBox(polishTab);
	m_humanizeTimeSpin->setRange(0, 16);
	m_humanizeTimeSpin->setPrefix(tr("+/-"));
	m_humanizeTimeSpin->setSuffix(tr(" t"));
	m_humanizeTimeSpin->setValue(4);

	m_humanizeVelSpin = new QSpinBox(polishTab);
	m_humanizeVelSpin->setRange(0, 50);
	m_humanizeVelSpin->setPrefix(tr("+/-"));
	m_humanizeVelSpin->setValue(16);

	auto* humanizeBtn = new QPushButton(tr("Humanize"), polishTab);
	connect(humanizeBtn, &QPushButton::clicked, this, [this]() {
		midisketch::HumanizeParams params;
		params.timingJitterTicks = m_humanizeTimeSpin->value();
		params.velocityJitter = m_humanizeVelSpin->value();
		params.seed = static_cast<uint32_t>(m_seedSpin->value());
		emit humanizeRequested(params);
	});
	humanizeRow->addWidget(new QLabel(tr("Time:"), polishTab));
	humanizeRow->addWidget(m_humanizeTimeSpin);
	humanizeRow->addWidget(new QLabel(tr("Vel:"), polishTab));
	humanizeRow->addWidget(m_humanizeVelSpin);
	humanizeRow->addWidget(humanizeBtn);
	polishLayout->addLayout(humanizeRow);

	// Chop / Roll
	auto* chopRow = new QHBoxLayout();
	m_chopDivCombo = new QComboBox(polishTab);
	m_chopDivCombo->addItem(tr("1/8"), static_cast<int>(midisketch::ChopDivision::Eighth));
	m_chopDivCombo->addItem(tr("1/16"), static_cast<int>(midisketch::ChopDivision::Sixteenth));
	m_chopDivCombo->addItem(tr("1/32 (Trap roll)"), static_cast<int>(midisketch::ChopDivision::ThirtySecond));
	m_chopDivCombo->addItem(tr("1/8T"), static_cast<int>(midisketch::ChopDivision::EighthTriplet));
	m_chopDivCombo->addItem(tr("1/16T"), static_cast<int>(midisketch::ChopDivision::SixteenthTriplet));
	m_chopDivCombo->setCurrentIndex(1);

	auto* chopBtn = new QPushButton(tr("Chop / Roll"), polishTab);
	connect(chopBtn, &QPushButton::clicked, this, [this]() {
		emit chopRequested(static_cast<midisketch::ChopDivision>(m_chopDivCombo->currentData().toInt()));
	});
	chopRow->addWidget(new QLabel(tr("Grid:"), polishTab));
	chopRow->addWidget(m_chopDivCombo);
	chopRow->addWidget(chopBtn);
	polishLayout->addLayout(chopRow);

	// Randomize Velocity
	auto* randVelRow = new QHBoxLayout();
	m_randMinVelSpin = new QSpinBox(polishTab);
	m_randMinVelSpin->setRange(1, 200);
	m_randMinVelSpin->setValue(65);
	m_randMaxVelSpin = new QSpinBox(polishTab);
	m_randMaxVelSpin->setRange(1, 200);
	m_randMaxVelSpin->setValue(135);
	auto* randVelBtn = new QPushButton(tr("Randomize Velocity"), polishTab);
	connect(randVelBtn, &QPushButton::clicked, this, [this]() {
		emit randomizeVelocityRequested(
			m_randMinVelSpin->value(),
			m_randMaxVelSpin->value(),
			static_cast<uint32_t>(m_seedSpin->value()));
	});
	randVelRow->addWidget(new QLabel(tr("Min:"), polishTab));
	randVelRow->addWidget(m_randMinVelSpin);
	randVelRow->addWidget(new QLabel(tr("Max:"), polishTab));
	randVelRow->addWidget(m_randMaxVelSpin);
	randVelRow->addWidget(randVelBtn);
	polishLayout->addLayout(randVelRow);

	// Octave Bounce
	auto* bounceRow = new QHBoxLayout();
	m_bounceProbSpin = new QDoubleSpinBox(polishTab);
	m_bounceProbSpin->setRange(0.05, 1.0);
	m_bounceProbSpin->setSingleStep(0.05);
	m_bounceProbSpin->setValue(0.30);
	m_bounceOctSpin = new QSpinBox(polishTab);
	m_bounceOctSpin->setRange(-2, 2);
	m_bounceOctSpin->setValue(1);
	auto* bounceBtn = new QPushButton(tr("Octave Bounce"), polishTab);
	connect(bounceBtn, &QPushButton::clicked, this, [this]() {
		emit octaveBounceRequested(
			static_cast<float>(m_bounceProbSpin->value()),
			m_bounceOctSpin->value(),
			static_cast<uint32_t>(m_seedSpin->value()));
	});
	bounceRow->addWidget(new QLabel(tr("Prob:"), polishTab));
	bounceRow->addWidget(m_bounceProbSpin);
	bounceRow->addWidget(new QLabel(tr("Oct:"), polishTab));
	bounceRow->addWidget(m_bounceOctSpin);
	bounceRow->addWidget(bounceBtn);
	polishLayout->addLayout(bounceRow);

	// Instant pitch/time transforms
	auto* quickGrid = new QGridLayout();
	auto* invertBtn = new QPushButton(tr("Invert in Scale"), polishTab);
	auto* retroBtn = new QPushButton(tr("Retrograde / Reverse"), polishTab);
	auto* legatoBtn = new QPushButton(tr("Legato (Snap Gaps)"), polishTab);

	connect(invertBtn, &QPushButton::clicked, this, [this]() {
		emit invertRequested(currentRootPitchClass(), currentScale());
	});
	connect(retroBtn, &QPushButton::clicked, this, &MidiSketchDialog::retrogradeRequested);
	connect(legatoBtn, &QPushButton::clicked, this, &MidiSketchDialog::legatoRequested);

	quickGrid->addWidget(invertBtn, 0, 0);
	quickGrid->addWidget(retroBtn, 0, 1);
	quickGrid->addWidget(legatoBtn, 1, 0, 1, 2);
	polishLayout->addLayout(quickGrid);
	polishLayout->addStretch();
	tabs->addTab(polishTab, tr("Polish & Transform"));

	rootLayout->addWidget(tabs);

	auto* closeBtn = new QPushButton(tr("Close"), this);
	connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
	rootLayout->addWidget(closeBtn, 0, Qt::AlignRight);
}

midisketch::ApplyMode MidiSketchDialog::currentApplyMode() const
{
	return static_cast<midisketch::ApplyMode>(m_applyModeCombo->currentData().toInt());
}

midisketch::ScaleType MidiSketchDialog::currentScale() const
{
	return static_cast<midisketch::ScaleType>(m_scaleCombo->currentData().toInt());
}

int MidiSketchDialog::currentRootPitchClass() const
{
	return m_rootCombo->currentData().toInt();
}

uint32_t MidiSketchDialog::randomSeed()
{
	std::random_device rd;
	const auto now = static_cast<uint32_t>(
		std::chrono::high_resolution_clock::now().time_since_epoch().count());
	return rd() ^ now;
}

} // namespace lmms::gui

/*
 * MidiSketchDialog.h - non-destructive MIDISketch dialog for Piano Roll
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

#ifndef LMMS_GUI_MIDISKETCH_DIALOG_H
#define LMMS_GUI_MIDISKETCH_DIALOG_H

#include <QDialog>
#include <vector>

#include "MidiSketch.h"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QSpinBox;

namespace lmms::gui
{

class MidiSketchDialog : public QDialog
{
	Q_OBJECT

public:
	explicit MidiSketchDialog(int initialRootPc,
		midisketch::ScaleType initialScale,
		bool hasSelection,
		QWidget* parent = nullptr);

signals:
	void generateChordsRequested(const lmms::midisketch::ChordProgressionParams& params,
		lmms::midisketch::ApplyMode applyMode);
	void generateMelodyRequested(const lmms::midisketch::MelodySketchParams& params,
		bool followClipChords,
		lmms::midisketch::ApplyMode applyMode);
	void humanizeRequested(const lmms::midisketch::HumanizeParams& params);
	void chopRequested(lmms::midisketch::ChopDivision division);
	void invertRequested(int rootPitchClass, lmms::midisketch::ScaleType scale);
	void retrogradeRequested();
	void legatoRequested();
	void randomizeVelocityRequested(int minVol, int maxVol, uint32_t seed);
	void octaveBounceRequested(float probability, int deltaOctaves, uint32_t seed);

private:
	midisketch::ApplyMode currentApplyMode() const;
	midisketch::ScaleType currentScale() const;
	int currentRootPitchClass() const;
	uint32_t randomSeed();

	QComboBox* m_rootCombo = nullptr;
	QComboBox* m_scaleCombo = nullptr;
	QComboBox* m_applyModeCombo = nullptr;

	// Chords tab
	QComboBox* m_presetCombo = nullptr;
	QComboBox* m_chordTypeCombo = nullptr;
	QSpinBox* m_chordBarsSpin = nullptr;
	QSpinBox* m_chordOctaveSpin = nullptr;
	QCheckBox* m_voiceLeadingCheck = nullptr;
	QSpinBox* m_strumSpin = nullptr;
	QSpinBox* m_chordVelSpin = nullptr;

	// Melody / Bass / Arp tab
	QComboBox* m_modeCombo = nullptr;
	QSpinBox* m_melodyBarsSpin = nullptr;
	QSpinBox* m_melodyOctaveSpin = nullptr;
	QDoubleSpinBox* m_densitySpin = nullptr;
	QDoubleSpinBox* m_syncopationSpin = nullptr;
	QSpinBox* m_leapSpin = nullptr;
	QComboBox* m_noteLenCombo = nullptr;
	QSpinBox* m_melodyVelSpin = nullptr;
	QCheckBox* m_followChordsCheck = nullptr;
	QSpinBox* m_seedSpin = nullptr;

	// Polish / Transform tab
	QSpinBox* m_humanizeTimeSpin = nullptr;
	QSpinBox* m_humanizeVelSpin = nullptr;
	QComboBox* m_chopDivCombo = nullptr;
	QSpinBox* m_randMinVelSpin = nullptr;
	QSpinBox* m_randMaxVelSpin = nullptr;
	QDoubleSpinBox* m_bounceProbSpin = nullptr;
	QSpinBox* m_bounceOctSpin = nullptr;
};

} // namespace lmms::gui

#endif // LMMS_GUI_MIDISKETCH_DIALOG_H

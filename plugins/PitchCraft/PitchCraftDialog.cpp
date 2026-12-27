/*
 * PitchCraftDialog.cpp - Authentic Melodyne 5-inspired studio editor dialog
 *
 * Pure ASCII string literals for Windows 10 MSVC compatibility without /utf-8.
 */

#include "PitchCraftDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

#include <cmath>
#include <vector>

namespace lmms::gui
{

namespace
{

constexpr double kPi = 3.14159265358979323846;

std::vector<float> buildDemoVocal()
{
	constexpr double sr = 48000.0;
	const double freqs[] = {261.63, 293.66, 329.63, 392.00, 329.63};
	std::vector<float> audio;
	for (double f : freqs)
	{
		const std::size_t n = static_cast<std::size_t>(sr * 0.28);
		for (std::size_t i = 0; i < n; ++i)
		{
			const double t = static_cast<double>(i) / sr;
			const double vibrato = 1.0 + 0.004 * std::sin(2.0 * kPi * 5.2 * t);
			const double s = 0.55 * std::sin(2.0 * kPi * f * vibrato * t) + 0.14 * std::sin(4.0 * kPi * f * t);
			audio.push_back(static_cast<float>(s));
		}
		audio.insert(audio.end(), static_cast<std::size_t>(sr * 0.04), 0.0f);
	}
	return audio;
}

std::vector<pitchcraft::NoteBlob> buildDemoHarmonyRef()
{
	std::vector<pitchcraft::NoteBlob> refs;
	const int midis[] = {64, 65, 67, 71, 67};
	std::size_t pos = 0;
	for (int i = 0; i < 5; ++i)
	{
		pitchcraft::NoteBlob b;
		b.id = static_cast<std::uint32_t>(100 + i);
		b.startSample = pos;
		b.endSample = pos + 13440;
		b.detectedMidiNote = midis[i];
		b.targetMidiNote = midis[i];
		refs.push_back(b);
		pos += 15360;
	}
	return refs;
}

QDoubleSpinBox* makeCompactSpin(double minV, double maxV, double step, int decimals, const QString& suffix)
{
	auto* sb = new QDoubleSpinBox();
	sb->setRange(minV, maxV);
	sb->setSingleStep(step);
	sb->setDecimals(decimals);
	sb->setSuffix(suffix);
	sb->setMaximumWidth(78);
	return sb;
}

} // namespace

PitchCraftDialog::PitchCraftDialog(pitchcraft::PitchCraftDsp* dsp, QWidget* parent)
	: QWidget(parent)
	, m_dsp(dsp)
{
	setWindowTitle("PitchCraft - Studio Pitch & Time Editor");
	resize(1120, 660);

	auto* root = new QVBoxLayout(this);
	root->setContentsMargins(6, 6, 6, 6);
	root->setSpacing(4);

	// === 1. Classic Top Toolbar ===
	auto* topBar = new QFrame(this);
	topBar->setObjectName("pcToolbar");
	auto* tb = new QHBoxLayout(topBar);
	tb->setContentsMargins(6, 4, 6, 4);
	tb->setSpacing(5);

	auto* captureBtn = new QPushButton("Transfer");
	captureBtn->setToolTip("Capture demo audio buffer and analyze");
	connect(captureBtn, &QPushButton::clicked, this, &PitchCraftDialog::onCaptureDemo);
	tb->addWidget(captureBtn);

	m_algoCombo = new QComboBox();
	m_algoCombo->addItems({"Melodic", "Percussive", "Poly Sustain", "Poly Decay", "Universal"});
	connect(m_algoCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PitchCraftDialog::onAlgorithmChanged);
	tb->addWidget(m_algoCombo);

	m_toolCombo = new QComboBox();
	m_toolCombo->addItems({
		"Main / Smart Tool",
		"Pitch: Center",
		"Pitch: Modulation",
		"Pitch: Drift",
		"Formant Tool",
		"Amplitude: Gain",
		"Amplitude: Fade",
		"Amplitude: Sibilance",
		"Timing: Move",
		"Timing: Time Handle",
		"Timing: Attack Speed",
		"Separation: Split",
		"Separation: Type"
	});
	connect(m_toolCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PitchCraftDialog::onToolModeSelected);
	tb->addWidget(m_toolCombo);

	m_assignBtn = new QPushButton("Assign");
	m_assignBtn->setCheckable(true);
	m_assignBtn->setToolTip("Toggle Note Assignment Mode");
	connect(m_assignBtn, &QPushButton::toggled, this, &PitchCraftDialog::onNoteAssignmentToggled);
	tb->addWidget(m_assignBtn);

	m_ghostBtn = new QPushButton("Ghost");
	m_ghostBtn->setCheckable(true);
	m_ghostBtn->setChecked(true);
	m_ghostBtn->setToolTip("Show Multitrack Reference Ghost Notes");
	connect(m_ghostBtn, &QPushButton::toggled, this, &PitchCraftDialog::onGhostToggle);
	tb->addWidget(m_ghostBtn);

	m_undoBtn = new QPushButton("Undo");
	m_redoBtn = new QPushButton("Redo");
	connect(m_undoBtn, &QPushButton::clicked, this, &PitchCraftDialog::onUndo);
	connect(m_redoBtn, &QPushButton::clicked, this, &PitchCraftDialog::onRedo);
	tb->addWidget(m_undoBtn);
	tb->addWidget(m_redoBtn);

	m_slotABtn = new QPushButton("A");
	m_slotBBtn = new QPushButton("B");
	m_slotABtn->setCheckable(true);
	m_slotBBtn->setCheckable(true);
	m_slotABtn->setChecked(true);
	m_slotABtn->setMaximumWidth(28);
	m_slotBBtn->setMaximumWidth(28);
	connect(m_slotABtn, &QPushButton::clicked, this, &PitchCraftDialog::onSwitchA);
	connect(m_slotBBtn, &QPushButton::clicked, this, &PitchCraftDialog::onSwitchB);
	tb->addWidget(m_slotABtn);
	tb->addWidget(m_slotBBtn);

	// Macros
	auto* mCorrectBtn = new QPushButton("Correct Pitch");
	auto* mQuantBtn = new QPushButton("Quantize Time");
	auto* mLevelBtn = new QPushButton("Level Notes");
	auto* mSibBtn = new QPushButton("Sibilant Bal.");
	connect(mCorrectBtn, &QPushButton::clicked, this, &PitchCraftDialog::onMacroCorrectPitch);
	connect(mQuantBtn, &QPushButton::clicked, this, &PitchCraftDialog::onMacroQuantizeTime);
	connect(mLevelBtn, &QPushButton::clicked, this, &PitchCraftDialog::onMacroLevelNotes);
	connect(mSibBtn, &QPushButton::clicked, this, &PitchCraftDialog::onMacroSibilantBalance);
	tb->addWidget(mCorrectBtn);
	tb->addWidget(mQuantBtn);
	tb->addWidget(mLevelBtn);
	tb->addWidget(mSibBtn);

	auto* exportBtn = new QPushButton("Export MIDI");
	connect(exportBtn, &QPushButton::clicked, this, &PitchCraftDialog::onExportMidi);
	tb->addWidget(exportBtn);

	m_scaleToggleBtn = new QPushButton("Scale");
	m_scaleToggleBtn->setCheckable(true);
	connect(m_scaleToggleBtn, &QPushButton::toggled, this, &PitchCraftDialog::onToggleScalePanel);
	tb->addWidget(m_scaleToggleBtn);

	m_soundToggleBtn = new QPushButton("Sound");
	m_soundToggleBtn->setCheckable(true);
	connect(m_soundToggleBtn, &QPushButton::toggled, this, &PitchCraftDialog::onToggleSoundPanel);
	tb->addWidget(m_soundToggleBtn);

	m_darkBtn = new QPushButton("Dark");
	m_darkBtn->setCheckable(true);
	m_darkBtn->setChecked(true);
	connect(m_darkBtn, &QPushButton::toggled, this, &PitchCraftDialog::onDarkModeToggle);
	tb->addWidget(m_darkBtn);

	root->addWidget(topBar);

	// === 2. Numeric Note Inspector Bar ===
	m_inspectorBar = new QFrame(this);
	m_inspectorBar->setObjectName("pcInspector");
	auto* ib = new QHBoxLayout(m_inspectorBar);
	ib->setContentsMargins(6, 3, 6, 3);
	ib->setSpacing(6);

	m_inspPitchNote = new QLabel("--");
	m_inspPitchNote->setMinimumWidth(34);
	ib->addWidget(new QLabel("Pitch:"));
	ib->addWidget(m_inspPitchNote);

	m_inspCents = makeCompactSpin(-100.0, 100.0, 1.0, 1, "c");
	m_inspDrift = makeCompactSpin(0.0, 200.0, 5.0, 0, "%");
	m_inspMod = makeCompactSpin(0.0, 200.0, 5.0, 0, "%");
	m_inspFormant = makeCompactSpin(-12.0, 12.0, 0.5, 1, "st");
	m_inspAmp = makeCompactSpin(-24.0, 24.0, 0.5, 1, "dB");
	m_inspFade = makeCompactSpin(0.0, 500.0, 1.0, 0, "ms");
	m_inspSib = makeCompactSpin(-18.0, 18.0, 0.5, 1, "dB");
	m_inspAttack = makeCompactSpin(0.25, 4.0, 0.05, 2, "x");
	m_inspStartMs = makeCompactSpin(-2000.0, 10000.0, 1.0, 1, "ms");
	m_inspLenMs = makeCompactSpin(1.0, 10000.0, 1.0, 1, "ms");
	m_inspLenMs->setReadOnly(true);

	auto addPair = [&](const char* lbl, QWidget* w) {
		ib->addWidget(new QLabel(lbl));
		ib->addWidget(w);
	};
	ib->addWidget(m_inspCents);
	addPair("Drift", m_inspDrift);
	addPair("Mod", m_inspMod);
	addPair("Form", m_inspFormant);
	addPair("Amp", m_inspAmp);
	addPair("Fade", m_inspFade);
	addPair("Sib", m_inspSib);
	addPair("Atk", m_inspAttack);
	addPair("Start", m_inspStartMs);
	addPair("Len", m_inspLenMs);

	m_snapCombo = new QComboBox();
	m_snapCombo->addItems({"No Snap", "Chromatic", "Scale", "Chord"});
	m_snapCombo->setCurrentIndex(2);
	connect(m_snapCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PitchCraftDialog::onSnapModeChanged);
	addPair("Snap", m_snapCombo);

	auto* octDnBtn = new QPushButton("-8va");
	auto* octUpBtn = new QPushButton("+8va");
	auto* ovBtn = new QPushButton("Ovt");
	octDnBtn->setMaximumWidth(40);
	octUpBtn->setMaximumWidth(40);
	ovBtn->setMaximumWidth(36);
	connect(octDnBtn, &QPushButton::clicked, this, &PitchCraftDialog::onOctaveDown);
	connect(octUpBtn, &QPushButton::clicked, this, &PitchCraftDialog::onOctaveUp);
	connect(ovBtn, &QPushButton::clicked, this, &PitchCraftDialog::onToggleOvertone);
	ib->addWidget(octDnBtn);
	ib->addWidget(octUpBtn);
	ib->addWidget(ovBtn);

	for (auto* sb : {m_inspCents, m_inspDrift, m_inspMod, m_inspFormant, m_inspAmp, m_inspFade, m_inspSib, m_inspAttack, m_inspStartMs})
	{
		connect(sb, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &PitchCraftDialog::onInspectorEdited);
	}

	root->addWidget(m_inspectorBar);

	// === 3. Main Canvas ===
	m_canvas = new PitchCraftCanvas(m_dsp, this);
	connect(m_canvas, &PitchCraftCanvas::blobSelected, this, &PitchCraftDialog::onBlobSelected);
	connect(m_canvas, &PitchCraftCanvas::blobEdited, this, &PitchCraftDialog::onBlobSelected);
	connect(m_canvas, &PitchCraftCanvas::blobSplitRequested, this, &PitchCraftDialog::onBlobSplit);
	root->addWidget(m_canvas, 1);

	// === 4. Toggleable Scale & Tuning Editor Panel ===
	m_scalePanel = new QFrame(this);
	m_scalePanel->setObjectName("pcSubPanel");
	auto* scLay = new QHBoxLayout(m_scalePanel);
	scLay->setContentsMargins(8, 4, 8, 4);
	scLay->setSpacing(6);

	m_rootCombo = new QComboBox();
	m_rootCombo->addItems({"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"});
	m_scaleCombo = new QComboBox();
	m_scaleCombo->addItems({"Chromatic", "Major", "Minor", "Harm. Minor", "Dorian", "Min. Pent.", "Custom"});
	m_tuningSpin = makeCompactSpin(415.0, 466.0, 0.5, 1, " Hz");
	m_tuningSpin->setValue(440.0);
	m_keyPill = new QLabel("C Chromatic");

	connect(m_rootCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PitchCraftDialog::onScaleEdited);
	connect(m_scaleCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PitchCraftDialog::onScaleEdited);
	connect(m_tuningSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &PitchCraftDialog::onTuningChanged);

	scLay->addWidget(new QLabel("Scale:"));
	scLay->addWidget(m_rootCombo);
	scLay->addWidget(m_scaleCombo);
	scLay->addWidget(new QLabel("A4:"));
	scLay->addWidget(m_tuningSpin);

	auto* autoKeyBtn = new QPushButton("Auto Key");
	connect(autoKeyBtn, &QPushButton::clicked, this, &PitchCraftDialog::onAutoDetectKey);
	scLay->addWidget(autoKeyBtn);

	const char* pcLabels[12] = {"1", "b2", "2", "b3", "3", "4", "b5", "5", "b6", "6", "b7", "7"};
	for (int i = 0; i < 12; ++i)
	{
		auto* cb = new QCheckBox(pcLabels[i]);
		cb->setChecked(true);
		connect(cb, &QCheckBox::toggled, this, &PitchCraftDialog::onScaleEdited);
		m_scaleChecks[static_cast<std::size_t>(i)] = cb;
		scLay->addWidget(cb);
	}
	scLay->addWidget(m_keyPill);
	m_scalePanel->setVisible(false);
	root->addWidget(m_scalePanel);

	// === 5. Toggleable Sound Editor Panel ===
	m_soundPanel = new QFrame(this);
	m_soundPanel->setObjectName("pcSubPanel");
	auto* sndLay = new QHBoxLayout(m_soundPanel);
	sndLay->setContentsMargins(8, 4, 8, 4);
	sndLay->setSpacing(6);

	sndLay->addWidget(new QLabel("Harmonics H1-H12:"));
	for (int i = 0; i < 12; ++i)
	{
		auto* sl = new QSlider(Qt::Vertical);
		sl->setRange(-18, 18);
		sl->setValue(0);
		sl->setMaximumHeight(54);
		sl->setToolTip(QString("H%1 Gain (dB)").arg(i + 1));
		connect(sl, &QSlider::valueChanged, this, &PitchCraftDialog::onSoundEditorEdited);
		m_harmSliders[static_cast<std::size_t>(i)] = sl;
		sndLay->addWidget(sl);
	}

	auto addToneSlider = [&](const char* lbl, int minV, int maxV, int val) -> QSlider* {
		auto* col = new QVBoxLayout();
		col->addWidget(new QLabel(lbl));
		auto* sl = new QSlider(Qt::Horizontal);
		sl->setRange(minV, maxV);
		sl->setValue(val);
		sl->setMaximumWidth(86);
		connect(sl, &QSlider::valueChanged, this, &PitchCraftDialog::onSoundEditorEdited);
		col->addWidget(sl);
		sndLay->addLayout(col);
		return sl;
	};

	m_synthSlider = addToneSlider("Synth", 0, 100, 0);
	m_envSlider = addToneSlider("Env", 0, 100, 50);
	m_emphasisSlider = addToneSlider("Emph", -100, 100, 0);
	m_dynamicsSlider = addToneSlider("Dyn", -100, 100, 0);
	m_airSlider = addToneSlider("Air", -12, 12, 0);
	m_lowContourSlider = addToneSlider("Low", -12, 12, 0);
	m_highContourSlider = addToneSlider("High", -12, 12, 0);

	m_soundPanel->setVisible(false);
	root->addWidget(m_soundPanel);

	// === 6. Compact Footer Status ===
	auto* footer = new QHBoxLayout();
	m_statusLabel = new QLabel("Ready. Click Transfer to load demo vocal + harmony ghost track.");
	auto* resetBtn = new QPushButton("Reset All");
	connect(resetBtn, &QPushButton::clicked, this, &PitchCraftDialog::onResetAll);
	footer->addWidget(m_statusLabel, 1);
	footer->addWidget(resetBtn);
	root->addLayout(footer);

	applyTheme();
	updateKeyLabel();
}

void PitchCraftDialog::applyTheme()
{
	if (m_darkMode)
	{
		setStyleSheet(
			"QWidget { background: #14161A; color: #E5E7EB; font-size: 11px; }"
			"QFrame#pcToolbar, QFrame#pcInspector, QFrame#pcSubPanel { background: #1E2229; border: 1px solid #333A46; border-radius: 3px; }"
			"QPushButton { background: #282E38; border: 1px solid #3F4756; border-radius: 3px; padding: 3px 6px; color: #E5E7EB; }"
			"QPushButton:checked { background: #D97736; border-color: #F59E0B; color: #1A0E07; font-weight: bold; }"
			"QComboBox, QDoubleSpinBox { background: #15181D; border: 1px solid #3F4756; border-radius: 2px; padding: 1px 4px; color: #E5E7EB; }"
		);
	}
	else
	{
		setStyleSheet(
			"QWidget { background: #E3E0D9; color: #2D2B27; font-size: 11px; }"
			"QFrame#pcToolbar, QFrame#pcInspector, QFrame#pcSubPanel { background: #D5D2CA; border: 1px solid #B6B2A8; border-radius: 3px; }"
			"QPushButton { background: #ECEAE4; border: 1px solid #ABA79E; border-radius: 3px; padding: 3px 6px; color: #2D2B27; }"
			"QPushButton:hover { background: #F6F4EF; }"
			"QPushButton:checked { background: #D97736; border-color: #9A4A1C; color: #FFFFFF; font-weight: bold; }"
			"QComboBox, QDoubleSpinBox { background: #F8F7F3; border: 1px solid #ABA79E; border-radius: 2px; padding: 1px 4px; color: #2D2B27; }"
		);
	}
}

void PitchCraftDialog::updateKeyLabel()
{
	if (m_dsp && m_keyPill)
	{
		m_keyPill->setText(QString::fromStdString(
			pitchcraft::PitchCraftDsp::keyScaleLabel(m_dsp->rootPitchClass(), m_dsp->scale())));
	}
}

void PitchCraftDialog::syncInspectorFromBlob(std::uint32_t blobId)
{
	if (!m_dsp)
	{
		return;
	}
	const auto* b = m_dsp->findBlob(blobId);
	if (!b)
	{
		m_inspPitchNote->setText("--");
		return;
	}
	m_updatingUi = true;
	m_inspPitchNote->setText(QString::fromStdString(pitchcraft::PitchCraftDsp::midiNoteName(b->targetMidiNote)));
	m_inspCents->setValue(b->fineCents);
	m_inspDrift->setValue(b->pitchDriftPercent);
	m_inspMod->setValue(b->pitchModPercent);
	m_inspFormant->setValue(b->formantShiftSemi);
	m_inspAmp->setValue(b->gainDb);
	m_inspFade->setValue(b->fadeInMs);
	m_inspSib->setValue(b->sibilanceDb);
	m_inspAttack->setValue(b->attackSpeed);
	const double sr = m_dsp->sampleRate();
	m_inspStartMs->setValue((static_cast<double>(b->startSample) + static_cast<double>(b->startOffsetSamples)) * 1000.0 / sr);
	m_inspLenMs->setValue((static_cast<double>(b->endSample - b->startSample) * b->timeStretch) * 1000.0 / sr);
	m_updatingUi = false;
}

void PitchCraftDialog::onCaptureDemo()
{
	if (!m_dsp)
	{
		return;
	}
	m_dsp->captureBuffer(buildDemoVocal());
	m_dsp->clearReferenceTracks();
	m_dsp->addReferenceTrack("Harmony Guide", buildDemoHarmonyRef(), m_ghostBtn->isChecked());
	m_dsp->autoDetectKeyAndScale();
	m_slotA = m_dsp->captureSnapshot();
	m_slotB = m_slotA;
	updateKeyLabel();
	if (!m_dsp->blobs().empty())
	{
		m_canvas->setSelectedBlob(m_dsp->blobs().front().id);
		syncInspectorFromBlob(m_dsp->blobs().front().id);
	}
	m_statusLabel->setText(QString("Analyzed %1 blobs + 1 reference ghost track.").arg(m_dsp->blobs().size()));
	m_canvas->update();
}

void PitchCraftDialog::onAlgorithmChanged(int index)
{
	if (!m_dsp)
	{
		return;
	}
	m_dsp->setAlgorithm(static_cast<pitchcraft::DetectionAlgorithm>(index));
	if (!m_dsp->capturedBuffer().empty())
	{
		m_dsp->analyzeBuffer();
		m_canvas->update();
	}
}

void PitchCraftDialog::onToolModeSelected(int index)
{
	m_canvas->setToolMode(static_cast<PitchCraftToolMode>(index));
}

void PitchCraftDialog::onNoteAssignmentToggled(bool checked)
{
	m_canvas->setNoteAssignmentMode(checked);
}

void PitchCraftDialog::onGhostToggle(bool checked)
{
	m_canvas->setShowReferenceGhosts(checked);
}

void PitchCraftDialog::onDarkModeToggle(bool checked)
{
	m_darkMode = checked;
	m_canvas->setDarkMode(checked);
	applyTheme();
}

void PitchCraftDialog::onUndo()
{
	if (m_dsp && m_dsp->undo())
	{
		syncInspectorFromBlob(m_canvas->selectedBlobId());
		updateKeyLabel();
		m_canvas->update();
	}
}

void PitchCraftDialog::onRedo()
{
	if (m_dsp && m_dsp->redo())
	{
		syncInspectorFromBlob(m_canvas->selectedBlobId());
		updateKeyLabel();
		m_canvas->update();
	}
}

void PitchCraftDialog::onSwitchA()
{
	if (!m_dsp)
	{
		return;
	}
	if (!m_activeIsA)
	{
		m_slotB = m_dsp->captureSnapshot();
		m_dsp->restoreSnapshot(m_slotA);
		m_activeIsA = true;
	}
	m_slotABtn->setChecked(true);
	m_slotBBtn->setChecked(false);
	syncInspectorFromBlob(m_canvas->selectedBlobId());
	m_canvas->update();
}

void PitchCraftDialog::onSwitchB()
{
	if (!m_dsp)
	{
		return;
	}
	if (m_activeIsA)
	{
		m_slotA = m_dsp->captureSnapshot();
		m_dsp->restoreSnapshot(m_slotB);
		m_activeIsA = false;
	}
	m_slotABtn->setChecked(false);
	m_slotBBtn->setChecked(true);
	syncInspectorFromBlob(m_canvas->selectedBlobId());
	m_canvas->update();
}

void PitchCraftDialog::onExportMidi()
{
	if (!m_dsp)
	{
		return;
	}
	pitchcraft::MidiExportOptions opts;
	opts.includePitchBend = true;
	opts.quantizeTiming = false;
	const auto res = m_dsp->exportToMidiEnhanced(opts);
	m_statusLabel->setText(QString("MIDI ready: %1 notes, %2 pitch-bend events.").arg(res.notes.size()).arg(res.pitchBends.size()));
}

void PitchCraftDialog::onBlobSelected(std::uint32_t blobId)
{
	syncInspectorFromBlob(blobId);
}

void PitchCraftDialog::onBlobSplit(std::uint32_t blobId, std::size_t samplePos)
{
	if (!m_dsp)
	{
		return;
	}
	m_dsp->pushUndo();
	const std::uint32_t newId = m_dsp->splitBlobAtSample(blobId, samplePos);
	if (newId != 0)
	{
		m_canvas->setSelectedBlob(newId);
		syncInspectorFromBlob(newId);
		m_statusLabel->setText("Blob split.");
		m_canvas->update();
	}
}

void PitchCraftDialog::onInspectorEdited()
{
	if (m_updatingUi || !m_dsp)
	{
		return;
	}
	const std::uint32_t id = m_canvas->selectedBlobId();
	const auto* b = m_dsp->findBlob(id);
	if (!b)
	{
		return;
	}
	m_dsp->setBlobPitchCenter(id, b->targetMidiNote, m_inspCents->value(), false);
	m_dsp->setBlobDrift(id, m_inspDrift->value());
	m_dsp->setBlobModulation(id, m_inspMod->value());
	m_dsp->setBlobFormant(id, m_inspFormant->value());
	m_dsp->setBlobAmplitude(id, m_inspAmp->value(), b->muted, m_inspSib->value());
	m_dsp->setBlobFadeAndTransition(id, m_inspFade->value(), b->fadeOutMs, b->transitionSlope);
	const std::int64_t newStartOffset = static_cast<std::int64_t>(std::llround(m_inspStartMs->value() * 0.001 * m_dsp->sampleRate())) - static_cast<std::int64_t>(b->startSample);
	m_dsp->setBlobTiming(id, newStartOffset, m_inspAttack->value(), b->timeStretch);
	m_canvas->update();
}

void PitchCraftDialog::onSnapModeChanged(int index)
{
	if (!m_dsp)
	{
		return;
	}
	m_dsp->setSnapMode(static_cast<pitchcraft::SnapMode>(index));
	m_canvas->update();
}

void PitchCraftDialog::onTuningChanged(double hz)
{
	if (!m_dsp)
	{
		return;
	}
	m_dsp->setMasterTuningHz(hz);
	m_canvas->update();
}

void PitchCraftDialog::onScaleEdited()
{
	if (!m_dsp || m_updatingUi)
	{
		return;
	}
	m_dsp->setKeyAndScale(m_rootCombo->currentIndex(), static_cast<pitchcraft::ScaleType>(m_scaleCombo->currentIndex()));
	std::array<bool, 12> intervals{};
	for (int i = 0; i < 12; ++i)
	{
		intervals[static_cast<std::size_t>(i)] = m_scaleChecks[static_cast<std::size_t>(i)]->isChecked();
	}
	m_dsp->setCustomScaleIntervals(intervals);
	updateKeyLabel();
	m_canvas->update();
}

void PitchCraftDialog::onAutoDetectKey()
{
	if (!m_dsp)
	{
		return;
	}
	m_dsp->autoDetectKeyAndScale();
	m_updatingUi = true;
	m_rootCombo->setCurrentIndex(m_dsp->rootPitchClass());
	m_scaleCombo->setCurrentIndex(static_cast<int>(m_dsp->scale()));
	m_updatingUi = false;
	updateKeyLabel();
	m_canvas->update();
}

void PitchCraftDialog::onSoundEditorEdited()
{
	if (!m_dsp)
	{
		return;
	}
	pitchcraft::SoundEditorParams p;
	for (int i = 0; i < 12; ++i)
	{
		p.harmonicGainsDb[static_cast<std::size_t>(i)] = static_cast<double>(m_harmSliders[static_cast<std::size_t>(i)]->value());
	}
	p.synthesisBlend = static_cast<double>(m_synthSlider->value());
	p.envelopeBalance = static_cast<double>(m_envSlider->value());
	p.emphasis = static_cast<double>(m_emphasisSlider->value());
	p.dynamics = static_cast<double>(m_dynamicsSlider->value());
	p.brillianceAirDb = static_cast<double>(m_airSlider->value());
	p.lowContourDb = static_cast<double>(m_lowContourSlider->value());
	p.highContourDb = static_cast<double>(m_highContourSlider->value());
	m_dsp->setSoundEditorParams(p);
}

void PitchCraftDialog::onMacroCorrectPitch()
{
	if (!m_dsp)
	{
		return;
	}
	m_dsp->pushUndo();
	pitchcraft::CorrectPitchMacroParams cp;
	cp.pitchCenterPercent = 100.0;
	cp.pitchDriftPercent = 80.0;
	cp.snapToScale = (m_dsp->snapMode() != pitchcraft::SnapMode::NoSnap);
	m_dsp->applyCorrectPitchMacro(cp);
	syncInspectorFromBlob(m_canvas->selectedBlobId());
	m_statusLabel->setText("Macro applied: Correct Pitch.");
	m_canvas->update();
}

void PitchCraftDialog::onMacroQuantizeTime()
{
	if (!m_dsp)
	{
		return;
	}
	m_dsp->pushUndo();
	pitchcraft::QuantizeTimeMacroParams qt;
	qt.bpm = 120.0;
	qt.gridBeats = 0.25;
	qt.strengthPercent = 100.0;
	m_dsp->applyQuantizeTimeMacro(qt);
	syncInspectorFromBlob(m_canvas->selectedBlobId());
	m_statusLabel->setText("Macro applied: Quantize Time (1/16).");
	m_canvas->update();
}

void PitchCraftDialog::onMacroLevelNotes()
{
	if (!m_dsp)
	{
		return;
	}
	m_dsp->pushUndo();
	m_dsp->applyLevelNotesMacro(60.0);
	syncInspectorFromBlob(m_canvas->selectedBlobId());
	m_statusLabel->setText("Macro applied: Level Notes.");
	m_canvas->update();
}

void PitchCraftDialog::onMacroSibilantBalance()
{
	if (!m_dsp)
	{
		return;
	}
	m_dsp->pushUndo();
	m_dsp->applySibilantBalanceMacro(30.0);
	syncInspectorFromBlob(m_canvas->selectedBlobId());
	m_statusLabel->setText("Macro applied: Sibilant Balance.");
	m_canvas->update();
}

void PitchCraftDialog::onToggleScalePanel(bool checked)
{
	m_scalePanel->setVisible(checked);
}

void PitchCraftDialog::onToggleSoundPanel(bool checked)
{
	m_soundPanel->setVisible(checked);
}

void PitchCraftDialog::onResetAll()
{
	if (!m_dsp)
	{
		return;
	}
	m_dsp->pushUndo();
	m_dsp->resetAllBlobs();
	syncInspectorFromBlob(m_canvas->selectedBlobId());
	m_canvas->update();
}

void PitchCraftDialog::onOctaveUp()
{
	if (!m_dsp || m_canvas->selectedBlobId() == 0)
	{
		return;
	}
	m_dsp->pushUndo();
	m_dsp->flipBlobOctave(m_canvas->selectedBlobId(), 1);
	syncInspectorFromBlob(m_canvas->selectedBlobId());
	m_canvas->update();
}

void PitchCraftDialog::onOctaveDown()
{
	if (!m_dsp || m_canvas->selectedBlobId() == 0)
	{
		return;
	}
	m_dsp->pushUndo();
	m_dsp->flipBlobOctave(m_canvas->selectedBlobId(), -1);
	syncInspectorFromBlob(m_canvas->selectedBlobId());
	m_canvas->update();
}

void PitchCraftDialog::onToggleOvertone()
{
	if (!m_dsp || m_canvas->selectedBlobId() == 0)
	{
		return;
	}
	const auto* b = m_dsp->findBlob(m_canvas->selectedBlobId());
	if (!b)
	{
		return;
	}
	m_dsp->pushUndo();
	if (b->isOvertone)
	{
		m_dsp->promoteOvertone(b->id);
	}
	else
	{
		m_dsp->demoteOvertone(b->id);
	}
	m_canvas->update();
}

} // namespace lmms::gui

/*
 * PitchCraftDialog.h - Authentic Melodyne 5-inspired studio editor dialog
 *
 * Pure ASCII string literals for Windows 10 MSVC compatibility without /utf-8.
 */

#ifndef LMMS_GUI_PITCHCRAFT_DIALOG_H
#define LMMS_GUI_PITCHCRAFT_DIALOG_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "PitchCraftCanvas.h"
#include "PitchCraftDsp.h"

#include <QWidget>

#include <array>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFrame;
class QLabel;
class QPushButton;
class QSlider;

namespace lmms::gui
{

class PitchCraftDialog : public QWidget
{
	Q_OBJECT
public:
	explicit PitchCraftDialog(pitchcraft::PitchCraftDsp* dsp, QWidget* parent = nullptr);

private slots:
	void onCaptureDemo();
	void onAlgorithmChanged(int index);
	void onToolModeSelected(int index);
	void onNoteAssignmentToggled(bool checked);
	void onGhostToggle(bool checked);
	void onDarkModeToggle(bool checked);
	void onUndo();
	void onRedo();
	void onSwitchA();
	void onSwitchB();
	void onExportMidi();
	void onBlobSelected(std::uint32_t blobId);
	void onBlobSplit(std::uint32_t blobId, std::size_t samplePos);
	void onInspectorEdited();
	void onSnapModeChanged(int index);
	void onTuningChanged(double hz);
	void onScaleEdited();
	void onAutoDetectKey();
	void onSoundEditorEdited();
	void onMacroCorrectPitch();
	void onMacroQuantizeTime();
	void onMacroLevelNotes();
	void onMacroSibilantBalance();
	void onToggleScalePanel(bool checked);
	void onToggleSoundPanel(bool checked);
	void onResetAll();
	void onOctaveUp();
	void onOctaveDown();
	void onToggleOvertone();

private:
	void applyTheme();
	void syncInspectorFromBlob(std::uint32_t blobId);
	void updateKeyLabel();

	pitchcraft::PitchCraftDsp* m_dsp = nullptr;
	PitchCraftCanvas* m_canvas = nullptr;
	bool m_updatingUi = false;
	bool m_darkMode = true;

	pitchcraft::EngineSnapshot m_slotA{};
	pitchcraft::EngineSnapshot m_slotB{};
	bool m_activeIsA = true;

	// Top toolbar
	QComboBox* m_algoCombo = nullptr;
	QComboBox* m_toolCombo = nullptr;
	QPushButton* m_assignBtn = nullptr;
	QPushButton* m_ghostBtn = nullptr;
	QPushButton* m_darkBtn = nullptr;
	QPushButton* m_scaleToggleBtn = nullptr;
	QPushButton* m_soundToggleBtn = nullptr;
	QPushButton* m_undoBtn = nullptr;
	QPushButton* m_redoBtn = nullptr;
	QPushButton* m_slotABtn = nullptr;
	QPushButton* m_slotBBtn = nullptr;
	QLabel* m_statusLabel = nullptr;

	// Numeric Note Inspector bar
	QFrame* m_inspectorBar = nullptr;
	QLabel* m_inspPitchNote = nullptr;
	QDoubleSpinBox* m_inspCents = nullptr;
	QDoubleSpinBox* m_inspDrift = nullptr;
	QDoubleSpinBox* m_inspMod = nullptr;
	QDoubleSpinBox* m_inspFormant = nullptr;
	QDoubleSpinBox* m_inspAmp = nullptr;
	QDoubleSpinBox* m_inspFade = nullptr;
	QDoubleSpinBox* m_inspSib = nullptr;
	QDoubleSpinBox* m_inspAttack = nullptr;
	QDoubleSpinBox* m_inspStartMs = nullptr;
	QDoubleSpinBox* m_inspLenMs = nullptr;
	QComboBox* m_snapCombo = nullptr;

	// Toggleable Scale & Tuning Editor panel
	QFrame* m_scalePanel = nullptr;
	QComboBox* m_rootCombo = nullptr;
	QComboBox* m_scaleCombo = nullptr;
	QDoubleSpinBox* m_tuningSpin = nullptr;
	std::array<QCheckBox*, 12> m_scaleChecks{};
	QLabel* m_keyPill = nullptr;

	// Toggleable Sound Editor panel
	QFrame* m_soundPanel = nullptr;
	std::array<QSlider*, 12> m_harmSliders{};
	QSlider* m_synthSlider = nullptr;
	QSlider* m_envSlider = nullptr;
	QSlider* m_emphasisSlider = nullptr;
	QSlider* m_dynamicsSlider = nullptr;
	QSlider* m_airSlider = nullptr;
	QSlider* m_lowContourSlider = nullptr;
	QSlider* m_highContourSlider = nullptr;
};

} // namespace lmms::gui

#endif // LMMS_GUI_PITCHCRAFT_DIALOG_H

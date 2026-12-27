/*
 * SpectralQ4Dialog.h - Pro-Q 4 inspired Qt UI for SpectralQ4 (clean-room original)
 *
 * Distinct visual theme: matte obsidian/graphite canvas, crisp slate panels,
 * cyan/teal spectrum & active curve, warm amber/coral dynamic/spectral & solo accents.
 */

#ifndef LMMS_GUI_SPECTRALQ4_DIALOG_H
#define LMMS_GUI_SPECTRALQ4_DIALOG_H

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include "EffectControlDialog.h"
#include "SpectralQ4Dsp.h"

#include <QFrame>
#include <QPointF>
#include <QWidget>

#include <set>
#include <vector>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QTimer;

namespace lmms
{
class SpectralQ4Controls;
class SpectralQ4Effect;
}

namespace lmms::gui
{

class SpectralQ4Meter : public QWidget
{
	Q_OBJECT
public:
	explicit SpectralQ4Meter(SpectralQ4Effect* effect, QWidget* parent = nullptr);
	QSize sizeHint() const override { return QSize(26, 28); }

protected:
	void paintEvent(QPaintEvent* event) override;

private:
	SpectralQ4Effect* m_effect = nullptr;
};

class SpectralQ4Canvas : public QWidget
{
	Q_OBJECT
public:
	explicit SpectralQ4Canvas(SpectralQ4Effect* effect, QWidget* parent = nullptr);

	void setSelectedBands(const std::set<int>& indices, int primary);
	int primaryBand() const { return m_primaryBand; }
	const std::set<int>& selectedBands() const { return m_selectedBands; }

	void setSketchMode(bool enabled);
	bool sketchMode() const { return m_sketchMode; }

	void setPianoVisible(bool visible);
	bool pianoVisible() const { return m_pianoVisible; }

	void setNoteSnap(bool enabled);
	bool noteSnap() const { return m_noteSnap; }

	void setDisplayRangeDb(double rangeDb); // 0 = Auto (6/12/18/30)
	double displayRangeDb() const { return m_fixedRangeDb; }

	double effectiveRangeDb() const { return m_effectiveRangeDb; }
	QPointF bandToCanvasPos(int bandIndex) const;

signals:
	void selectionChanged(int primaryBand);
	void bandModified(int bandIndex, const spectralq4::BandParams& params, bool commitUndo);
	void bandCreateRequested(double freqHz, double gainDb);
	void bandDeleteRequested(int bandIndex);
	void sketchFinished(const std::vector<double>& freqsHz, const std::vector<double>& gainsDb);
	void beforeUserMutation();

protected:
	void paintEvent(QPaintEvent* event) override;
	void mousePressEvent(QMouseEvent* event) override;
	void mouseMoveEvent(QMouseEvent* event) override;
	void mouseReleaseEvent(QMouseEvent* event) override;
	void mouseDoubleClickEvent(QMouseEvent* event) override;
	void wheelEvent(QWheelEvent* event) override;
	void contextMenuEvent(QContextMenuEvent* event) override;

private:
	QRectF plotRect() const;
	QRectF pianoRect() const;
	double xToFreq(double x) const;
	double freqToX(double freqHz) const;
	double yToGain(double y) const;
	double gainToY(double gainDb) const;
	double specDbToY(double db) const;
	int hitTestBand(const QPointF& pos) const;
	void updateAutoRange();
	void drawPianoStrip(QPainter& p, const QRectF& rect) const;
	void showBandContextMenu(int bandIndex, const QPoint& globalPos);

	SpectralQ4Effect* m_effect = nullptr;
	std::set<int> m_selectedBands;
	int m_primaryBand = -1;
	int m_draggingBand = -1;
	int m_hoveredBand = -1;
	bool m_dragMutated = false;
	bool m_sketchMode = false;
	bool m_isSketching = false;
	bool m_pianoVisible = true;
	bool m_noteSnap = false;
	double m_fixedRangeDb = 0.0; // 0 = Auto
	double m_effectiveRangeDb = 12.0;
	QPointF m_lastDragPos;
	std::vector<QPointF> m_sketchPoints;
};

class SpectralQ4Dialog : public EffectControlDialog
{
	Q_OBJECT
public:
	explicit SpectralQ4Dialog(SpectralQ4Controls* controls);
	~SpectralQ4Dialog() override = default;

protected:
	void resizeEvent(QResizeEvent* event) override;

private slots:
	void onSelectionChanged(int primaryBand);
	void onBandModified(int bandIndex, const spectralq4::BandParams& params, bool commitUndo);
	void onBandCreateRequested(double freqHz, double gainDb);
	void onBandDeleteRequested(int bandIndex);
	void onSketchFinished(const std::vector<double>& freqsHz, const std::vector<double>& gainsDb);
	void onPushUndoState();

	void onUndo();
	void onRedo();
	void onSwitchA();
	void onSwitchB();
	void onCopyAB();
	void onPresetActivated(int index);
	void onToggleMatchPanel();
	void onCaptureRef();
	void onApplyMatch();
	void onToggleExpanded();

	void onHudChanged();
	void onHudSoloToggled(bool checked);
	void onHudMuteToggled(bool checked);
	void onHudDeleteClicked();

	void onGlobalChanged();
	void onRangeChanged(int index);
	void onTiltChanged(int index);
	void onRefreshTimer();

private:
	void applyTheme();
	void syncHudFromBand(int bandIndex);
	void positionFloatingHud();
	void syncGlobalControlsFromDsp();
	void updateHistoryButtons();
	void updateMatchReadout();
	void loadSnapshot(const spectralq4::DspSnapshot& snap);

	SpectralQ4Effect* m_effect = nullptr;
	SpectralQ4Canvas* m_canvas = nullptr;
	SpectralQ4Meter* m_meter = nullptr;
	QTimer* m_refreshTimer = nullptr;
	bool m_updatingUi = false;
	bool m_expanded = false;

	// Undo/Redo & A/B state
	std::vector<spectralq4::DspSnapshot> m_undoStack;
	std::vector<spectralq4::DspSnapshot> m_redoStack;
	spectralq4::DspSnapshot m_slotA{};
	spectralq4::DspSnapshot m_slotB{};
	bool m_activeSlotIsA = true;

	// Top bar controls
	QPushButton* m_undoBtn = nullptr;
	QPushButton* m_redoBtn = nullptr;
	QPushButton* m_slotABtn = nullptr;
	QPushButton* m_slotBBtn = nullptr;
	QPushButton* m_copyABBtn = nullptr;
	QComboBox* m_presetCombo = nullptr;
	QPushButton* m_sketchBtn = nullptr;
	QPushButton* m_pianoBtn = nullptr;
	QPushButton* m_snapBtn = nullptr;
	QPushButton* m_matchPanelBtn = nullptr;
	QPushButton* m_expandBtn = nullptr;

	// Collapsible Instance List / EQ Match drawer
	QFrame* m_matchDrawer = nullptr;
	QPushButton* m_captureRefBtn = nullptr;
	QPushButton* m_applyMatchBtn = nullptr;
	QLabel* m_matchStatusLabel = nullptr;
	QLabel* m_maskingLabel = nullptr;

	// Floating band HUD panel
	QFrame* m_hudPanel = nullptr;
	QLabel* m_hudTitleLabel = nullptr;
	QPushButton* m_hudSoloBtn = nullptr;
	QPushButton* m_hudMuteBtn = nullptr;
	QPushButton* m_hudDeleteBtn = nullptr;
	QComboBox* m_hudShapeCombo = nullptr;
	QComboBox* m_hudSlopeCombo = nullptr;
	QComboBox* m_hudPlacementCombo = nullptr;
	QDoubleSpinBox* m_hudFreqSpin = nullptr;
	QDoubleSpinBox* m_hudGainSpin = nullptr;
	QDoubleSpinBox* m_hudQSpin = nullptr;
	QCheckBox* m_hudDynCheck = nullptr;
	QDoubleSpinBox* m_hudDynRangeSpin = nullptr;
	QCheckBox* m_hudAutoThreshCheck = nullptr;
	QDoubleSpinBox* m_hudThreshSpin = nullptr;
	QDoubleSpinBox* m_hudAttackSpin = nullptr;
	QDoubleSpinBox* m_hudReleaseSpin = nullptr;
	QCheckBox* m_hudSpecCheck = nullptr;
	QDoubleSpinBox* m_hudSpecAmtSpin = nullptr;
	QDoubleSpinBox* m_hudSpecDensitySpin = nullptr;

	// Bottom bar controls
	QComboBox* m_modeCombo = nullptr;
	QComboBox* m_linResCombo = nullptr;
	QComboBox* m_charCombo = nullptr;
	QComboBox* m_rangeCombo = nullptr;
	QCheckBox* m_preCheck = nullptr;
	QCheckBox* m_postCheck = nullptr;
	QCheckBox* m_freezeCheck = nullptr;
	QComboBox* m_tiltCombo = nullptr;
	QCheckBox* m_maskCheck = nullptr;
	QCheckBox* m_autoGainCheck = nullptr;
	QDoubleSpinBox* m_gainScaleSpin = nullptr;
	QCheckBox* m_phaseInvCheck = nullptr;
	QDoubleSpinBox* m_outGainSpin = nullptr;
	QDoubleSpinBox* m_outPanSpin = nullptr;
	QPushButton* m_bypassBtn = nullptr;
};

} // namespace lmms::gui

#endif // LMMS_GUI_SPECTRALQ4_DIALOG_H

/*
 * PitchCraftCanvas.h - Authentic Melodyne 5-inspired precision blob editor canvas
 *
 * Default theme: matte obsidian/graphite dark canvas matching SpectralQ4
 * with translucent terracotta / amber-orange / coral note blobs, inner waveform envelope,
 * and crisp pitch-trace curve. Includes optional light-mode toggle.
 * Pure ASCII string literals for Windows 10 MSVC without /utf-8.
 */

#ifndef LMMS_GUI_PITCHCRAFT_CANVAS_H
#define LMMS_GUI_PITCHCRAFT_CANVAS_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "PitchCraftDsp.h"

#include <QWidget>

#include <cstdint>

namespace lmms::gui
{

enum class PitchCraftToolMode : int
{
	Smart = 0,
	PitchCenter,
	PitchMod,
	PitchDrift,
	Formant,
	AmpGain,
	AmpFade,
	AmpSibilance,
	TimingMove,
	TimingHandle,
	TimingAttack,
	SeparationSplit,
	SeparationType
};

class PitchCraftCanvas : public QWidget
{
	Q_OBJECT
public:
	explicit PitchCraftCanvas(pitchcraft::PitchCraftDsp* dsp, QWidget* parent = nullptr);

	void setToolMode(PitchCraftToolMode mode);
	PitchCraftToolMode toolMode() const { return m_mode; }

	void setNoteAssignmentMode(bool enabled);
	bool noteAssignmentMode() const { return m_assignmentMode; }

	void setShowReferenceGhosts(bool enabled);
	bool showReferenceGhosts() const { return m_showReferenceGhosts; }

	void setDarkMode(bool enabled);
	bool darkMode() const { return m_darkMode; }

	void setSelectedBlob(std::uint32_t blobId);
	std::uint32_t selectedBlobId() const { return m_selectedBlobId; }

signals:
	void blobSelected(std::uint32_t blobId);
	void blobEdited(std::uint32_t blobId);
	void blobSplitRequested(std::uint32_t blobId, std::size_t samplePos);

protected:
	void paintEvent(QPaintEvent* event) override;
	void mousePressEvent(QMouseEvent* event) override;
	void mouseMoveEvent(QMouseEvent* event) override;
	void mouseReleaseEvent(QMouseEvent* event) override;

private:
	QRectF plotRect() const;
	double sampleToX(std::size_t samplePos) const;
	std::size_t xToSample(double x) const;
	double midiToY(double midiNote) const;
	double yToMidi(double y) const;
	std::uint32_t hitTestBlob(const QPointF& pos) const;

	void paintPianoRuler(QPainter& p, const QRectF& area) const;
	void paintReferenceGhosts(QPainter& p, const QRectF& area) const;
	void paintBlob(QPainter& p, const pitchcraft::NoteBlob& b, bool selected) const;

	pitchcraft::PitchCraftDsp* m_dsp = nullptr;
	PitchCraftToolMode m_mode = PitchCraftToolMode::Smart;
	bool m_assignmentMode = false;
	bool m_showReferenceGhosts = true;
	bool m_darkMode = true;
	std::uint32_t m_selectedBlobId = 0;

	bool m_dragging = false;
	QPointF m_dragStartPos;
	int m_dragStartMidi = 60;
	double m_dragStartVal = 0.0;
	std::int64_t m_dragStartOffset = 0;
	int m_minMidi = 40;
	int m_maxMidi = 84;
};

} // namespace lmms::gui

#endif // LMMS_GUI_PITCHCRAFT_CANVAS_H

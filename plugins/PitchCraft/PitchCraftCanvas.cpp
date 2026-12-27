/*
 * PitchCraftCanvas.cpp - Authentic Melodyne 5-inspired precision blob editor canvas
 *
 * Pure ASCII string literals for Windows 10 MSVC without /utf-8.
 */

#include "PitchCraftCanvas.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>

#include <algorithm>
#include <cmath>

namespace lmms::gui
{

namespace
{

constexpr double kRulerWidth = 56.0;
constexpr double kTopPadding = 18.0;

bool isBlackKey(int midi)
{
	const int pc = ((midi % 12) + 12) % 12;
	return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
}

} // namespace

PitchCraftCanvas::PitchCraftCanvas(pitchcraft::PitchCraftDsp* dsp, QWidget* parent)
	: QWidget(parent)
	, m_dsp(dsp)
{
	setMinimumSize(640, 340);
	setMouseTracking(true);
}

void PitchCraftCanvas::setToolMode(PitchCraftToolMode mode)
{
	m_mode = mode;
	update();
}

void PitchCraftCanvas::setNoteAssignmentMode(bool enabled)
{
	m_assignmentMode = enabled;
	update();
}

void PitchCraftCanvas::setShowReferenceGhosts(bool enabled)
{
	m_showReferenceGhosts = enabled;
	update();
}

void PitchCraftCanvas::setDarkMode(bool enabled)
{
	m_darkMode = enabled;
	update();
}

void PitchCraftCanvas::setSelectedBlob(std::uint32_t blobId)
{
	m_selectedBlobId = blobId;
	update();
}

QRectF PitchCraftCanvas::plotRect() const
{
	return QRectF(kRulerWidth, kTopPadding,
		std::max(1.0, static_cast<double>(width()) - kRulerWidth - 8.0),
		std::max(1.0, static_cast<double>(height()) - kTopPadding - 8.0));
}

double PitchCraftCanvas::sampleToX(std::size_t samplePos) const
{
	const QRectF r = plotRect();
	const std::size_t total = (m_dsp && !m_dsp->capturedBuffer().empty()) ? m_dsp->capturedBuffer().size() : 48000;
	const double frac = static_cast<double>(samplePos) / static_cast<double>(total);
	return r.left() + frac * r.width();
}

std::size_t PitchCraftCanvas::xToSample(double x) const
{
	const QRectF r = plotRect();
	const std::size_t total = (m_dsp && !m_dsp->capturedBuffer().empty()) ? m_dsp->capturedBuffer().size() : 48000;
	const double frac = std::max(0.0, std::min(1.0, (x - r.left()) / std::max(1.0, r.width())));
	return static_cast<std::size_t>(std::llround(frac * static_cast<double>(total)));
}

double PitchCraftCanvas::midiToY(double midiNote) const
{
	const QRectF r = plotRect();
	const double span = static_cast<double>(m_maxMidi - m_minMidi);
	const double frac = (static_cast<double>(m_maxMidi) - midiNote) / span;
	return r.top() + frac * r.height();
}

double PitchCraftCanvas::yToMidi(double y) const
{
	const QRectF r = plotRect();
	const double span = static_cast<double>(m_maxMidi - m_minMidi);
	const double frac = (y - r.top()) / std::max(1.0, r.height());
	return static_cast<double>(m_maxMidi) - frac * span;
}

std::uint32_t PitchCraftCanvas::hitTestBlob(const QPointF& pos) const
{
	if (!m_dsp)
	{
		return 0;
	}
	const double rowH = std::max(10.0, plotRect().height() / static_cast<double>(m_maxMidi - m_minMidi));
	for (const auto& b : m_dsp->blobs())
	{
		const std::int64_t adjStart = static_cast<std::int64_t>(b.startSample) + b.startOffsetSamples;
		const double x0 = sampleToX(static_cast<std::size_t>(std::max<std::int64_t>(0, adjStart)));
		const double x1 = sampleToX(static_cast<std::size_t>(std::max<std::int64_t>(0, adjStart) + static_cast<std::int64_t>((b.endSample - b.startSample) * b.timeStretch)));
		const double yc = midiToY(static_cast<double>(b.targetMidiNote) + b.fineCents / 100.0);
		const QRectF box(x0, yc - rowH * 0.55, std::max(10.0, x1 - x0), rowH * 1.1);
		if (box.contains(pos))
		{
			return b.id;
		}
	}
	return 0;
}

void PitchCraftCanvas::paintPianoRuler(QPainter& p, const QRectF& area) const
{
	const double rowH = area.height() / static_cast<double>(m_maxMidi - m_minMidi);
	p.fillRect(QRectF(0, 0, kRulerWidth, height()), m_darkMode ? QColor("#25272B") : QColor("#D5D2CC"));

	QFont f = p.font();
	f.setPixelSize(9);
	p.setFont(f);

	for (int m = m_minMidi; m <= m_maxMidi; ++m)
	{
		const double yTop = midiToY(m + 0.5);
		const bool black = isBlackKey(m);
		const bool inScale = m_dsp ? m_dsp->isPitchClassInActiveScale(m) : true;
		const bool inChord = m_dsp ? m_dsp->isPitchClassInActiveChord(m) : false;

		QRectF keyRect(2.0, yTop, kRulerWidth - 4.0, std::max(2.0, rowH));
		if (black)
		{
			p.fillRect(keyRect, m_darkMode ? QColor("#1D1F23") : QColor("#4A4844"));
		}
		else
		{
			QColor whiteCol = m_darkMode ? QColor("#3A3D43") : QColor("#F5F3EF");
			if (inChord && m_dsp && m_dsp->snapMode() == pitchcraft::SnapMode::Chord)
			{
				whiteCol = m_darkMode ? QColor("#5B4333") : QColor("#F7DFCD");
			}
			else if (inScale && m_dsp && m_dsp->scale() != pitchcraft::ScaleType::Chromatic)
			{
				whiteCol = m_darkMode ? QColor("#3E474C") : QColor("#ECEBE6");
			}
			p.fillRect(keyRect, whiteCol);
		}

		p.setPen(m_darkMode ? QColor("#2A2D32") : QColor("#BDB9B2"));
		p.drawRect(keyRect);

		if (m % 12 == 0)
		{
			p.setPen(m_darkMode ? QColor("#E2E0DC") : QColor("#383633"));
			p.drawText(keyRect.adjusted(0, 0, -4, 0), Qt::AlignRight | Qt::AlignVCenter,
				QString::fromStdString(pitchcraft::PitchCraftDsp::midiNoteName(m)));
		}
	}

	// Tuning badge at top of ruler
	if (m_dsp)
	{
		p.setPen(m_darkMode ? QColor("#C8C5BF") : QColor("#4B4945"));
		p.drawText(QRectF(2, 1, kRulerWidth - 4, kTopPadding - 2), Qt::AlignCenter,
			QString::number(m_dsp->masterTuningHz(), 'f', 0) + "Hz");
	}
}

void PitchCraftCanvas::paintReferenceGhosts(QPainter& p, const QRectF& area) const
{
	if (!m_dsp || !m_showReferenceGhosts)
	{
		return;
	}
	const double rowH = std::max(8.0, area.height() / static_cast<double>(m_maxMidi - m_minMidi));
	for (const auto& rt : m_dsp->referenceTracks())
	{
		if (!rt.visible)
		{
			continue;
		}
		for (const auto& b : rt.blobs)
		{
			const double x0 = sampleToX(b.startSample);
			const double x1 = sampleToX(b.endSample);
			const double yc = midiToY(static_cast<double>(b.targetMidiNote));
			QRectF rect(x0, yc - rowH * 0.38, std::max(8.0, x1 - x0), rowH * 0.76);
			p.setBrush(QColor(92, 130, 168, m_darkMode ? 75 : 55));
			p.setPen(QPen(QColor(70, 102, 138, 120), 1.0, Qt::DashLine));
			p.drawRoundedRect(rect, 3.0, 3.0);
		}
	}
}

void PitchCraftCanvas::paintBlob(QPainter& p, const pitchcraft::NoteBlob& b, bool selected) const
{
	const QRectF r = plotRect();
	const double rowH = std::max(10.0, r.height() / static_cast<double>(m_maxMidi - m_minMidi));
	const std::int64_t adjStart = static_cast<std::int64_t>(b.startSample) + b.startOffsetSamples;
	const std::size_t s0 = static_cast<std::size_t>(std::max<std::int64_t>(0, adjStart));
	const std::size_t dur = static_cast<std::size_t>(std::max<double>(1.0, static_cast<double>(b.endSample - b.startSample) * b.timeStretch));
	const double x0 = sampleToX(s0);
	const double x1 = sampleToX(s0 + dur);
	const double w = std::max(12.0, x1 - x0);
	const double yc = midiToY(static_cast<double>(b.targetMidiNote) + b.fineCents / 100.0);
	const double h = rowH * 0.92;
	QRectF blobRect(x0, yc - h * 0.5, w, h);

	// Classic Melodyne-inspired translucent terracotta / orange-amber palette
	QColor fill(222, 118, 56, 178);
	QColor outline(96, 44, 18, 220);
	if (b.isOvertone)
	{
		fill = QColor(145, 145, 145, 95);
		outline = QColor(90, 90, 90, 170);
	}
	else if (b.muted)
	{
		fill = QColor(160, 154, 148, 95);
		outline = QColor(110, 105, 100, 180);
	}
	else if (b.isSibilant)
	{
		fill = QColor(218, 162, 68, 165);
		outline = QColor(112, 78, 22, 210);
	}
	else if (b.isPercussive)
	{
		fill = QColor(196, 104, 72, 165);
		outline = QColor(88, 42, 28, 210);
	}

	if (selected)
	{
		fill = fill.lighter(112);
		fill.setAlpha(215);
		outline = m_darkMode ? QColor("#FFF0E2") : QColor("#2B1206");
	}

	// Main rounded blob body
	QPainterPath body;
	body.addRoundedRect(blobRect, h * 0.42, h * 0.42);
	p.setBrush(fill);
	p.setPen(QPen(outline, selected ? 1.8 : 1.0, b.isOvertone ? Qt::DashLine : Qt::SolidLine));
	p.drawPath(body);

	// Realistic inner waveform envelope silhouette
	if (!b.waveformEnvelope.empty())
	{
		p.save();
		p.setClipPath(body);
		QPainterPath envPath;
		const std::size_t n = b.waveformEnvelope.size();
		const double envAmp = h * 0.40 * std::pow(10.0, std::max(-12.0, std::min(12.0, b.gainDb)) / 40.0);
		envPath.moveTo(x0, yc);
		for (std::size_t i = 0; i < n; ++i)
		{
			const double px = x0 + (static_cast<double>(i) / static_cast<double>(std::max<std::size_t>(1, n - 1))) * w;
			envPath.lineTo(px, yc - b.waveformEnvelope[i] * envAmp);
		}
		for (std::size_t i = n; i > 0; --i)
		{
			const std::size_t idx = i - 1;
			const double px = x0 + (static_cast<double>(idx) / static_cast<double>(std::max<std::size_t>(1, n - 1))) * w;
			envPath.lineTo(px, yc + b.waveformEnvelope[idx] * envAmp);
		}
		envPath.closeSubpath();
		p.setBrush(QColor(255, 232, 210, selected ? 115 : 85));
		p.setPen(Qt::NoPen);
		p.drawPath(envPath);
		p.restore();
	}

	// Sharp black/crimson pitch-trace curve inside blob
	if (!b.pitchTraceCents.empty())
	{
		QPainterPath trace;
		const std::size_t n = b.pitchTraceCents.size();
		for (std::size_t i = 0; i < n; ++i)
		{
			const double frac = (n > 1) ? (static_cast<double>(i) / static_cast<double>(n - 1)) : 0.0;
			const double px = x0 + frac * w;
			const double relCents = (b.pitchTraceCents[i] - b.detectedCentsOffset) * (b.pitchModPercent / 100.0);
			const double py = midiToY(static_cast<double>(b.targetMidiNote) + (b.fineCents + relCents) / 100.0);
			if (i == 0)
			{
				trace.moveTo(px, py);
			}
			else
			{
				trace.lineTo(px, py);
			}
		}
		p.setPen(QPen(selected ? QColor("#FDE68A") : (m_darkMode ? QColor("#FFD8BE") : QColor("#1F1A17")), selected ? 1.8 : 1.35));
		p.setBrush(Qt::NoBrush);
		p.drawPath(trace);
	}

	// Time handle anchors inside blob
	for (const auto& th : b.timeHandles)
	{
		const double hx = x0 + th.normalizedPos * w;
		p.setPen(QPen(QColor("#1E293B"), 1.2));
		p.drawLine(QPointF(hx, blobRect.top() + 1.0), QPointF(hx, blobRect.bottom() - 1.0));
		p.setBrush(QColor("#FFFFFF"));
		p.drawEllipse(QPointF(hx, yc), 2.5, 2.5);
	}

	// Separation indicator (soft vs hard)
	if (b.separationType == pitchcraft::SeparationType::Soft)
	{
		p.setPen(QPen(QColor("#7C2D12"), 1.2, Qt::DotLine));
		p.drawLine(QPointF(x0 + 1.5, blobRect.top()), QPointF(x0 + 1.5, blobRect.bottom()));
	}
}

void PitchCraftCanvas::paintEvent(QPaintEvent* /*event*/)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);

	// Warm light-gray / brushed silver-stone workspace (or optional dark mode)
	p.fillRect(rect(), m_darkMode ? QColor("#14161A") : QColor("#DFDCD5"));
	const QRectF r = plotRect();

	// Top timeline bar
	p.fillRect(QRectF(r.left(), 0, r.width() + 8.0, kTopPadding), m_darkMode ? QColor("#282B30") : QColor("#CFCBC3"));
	p.setPen(m_darkMode ? QColor("#B8B5AE") : QColor("#4A4844"));
	QFont tf = p.font();
	tf.setPixelSize(9);
	p.setFont(tf);
	for (int beat = 0; beat <= 16; ++beat)
	{
		const double bx = r.left() + (static_cast<double>(beat) / 16.0) * r.width();
		p.setPen(m_darkMode ? QColor("#353940") : QColor("#C4C0B8"));
		p.drawLine(QPointF(bx, kTopPadding), QPointF(bx, r.bottom()));
		if (beat % 4 == 0)
		{
			p.setPen(m_darkMode ? QColor("#D6D3CE") : QColor("#3D3B37"));
			p.drawText(QRectF(bx + 2, 1, 28, kTopPadding - 2), Qt::AlignLeft | Qt::AlignVCenter,
				QString::number(1 + beat / 4));
		}
	}

	// Horizontal semitone lanes shaded by active Key/Scale/Chord
	const double rowH = r.height() / static_cast<double>(m_maxMidi - m_minMidi);
	for (int m = m_minMidi; m <= m_maxMidi; ++m)
	{
		const double yTop = midiToY(m + 0.5);
		const bool inScale = m_dsp ? m_dsp->isPitchClassInActiveScale(m) : true;
		const bool inChord = m_dsp ? m_dsp->isPitchClassInActiveChord(m) : false;

		QColor laneColor;
		if (m_darkMode)
		{
			laneColor = inScale ? QColor("#20242B") : QColor("#181B20");
			if (inChord && m_dsp && m_dsp->snapMode() == pitchcraft::SnapMode::Chord)
			{
				laneColor = QColor("#312A24");
			}
		}
		else
		{
			laneColor = inScale ? QColor("#EEECE7") : QColor("#DDDBD5");
			if (inChord && m_dsp && m_dsp->snapMode() == pitchcraft::SnapMode::Chord)
			{
				laneColor = QColor("#F5E8DC");
			}
		}

		p.fillRect(QRectF(r.left(), yTop, r.width(), std::max(1.0, rowH)), laneColor);
		p.setPen(m_darkMode ? QColor("#2F3338") : QColor("#CECAC2"));
		p.drawLine(QPointF(r.left(), yTop + rowH), QPointF(r.right(), yTop + rowH));
	}

	// Vertical piano ruler
	paintPianoRuler(p, r);

	// Ghost reference overlay
	paintReferenceGhosts(p, r);

	// Note Assignment Mode tint banner
	if (m_assignmentMode)
	{
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(217, 119, 6, m_darkMode ? 32 : 24));
		p.drawRect(r);
		p.setPen(m_darkMode ? QColor("#FDBA74") : QColor("#9A3412"));
		p.drawText(r.adjusted(8, 4, -8, -4), Qt::AlignRight | Qt::AlignTop, "NOTE ASSIGNMENT MODE");
	}

	// Sharp black/red transition connectors between adjacent blobs
	if (m_dsp && m_dsp->blobs().size() > 1)
	{
		p.setPen(QPen(m_darkMode ? QColor(240, 120, 80, 150) : QColor(65, 36, 22, 140), 1.1));
		const auto& blobs = m_dsp->blobs();
		for (std::size_t i = 0; i + 1 < blobs.size(); ++i)
		{
			const auto& a = blobs[i];
			const auto& b = blobs[i + 1];
			if (a.muted || b.muted || a.isOvertone || b.isOvertone)
			{
				continue;
			}
			const double ax1 = sampleToX(static_cast<std::size_t>(std::max<std::int64_t>(0, static_cast<std::int64_t>(a.endSample) + a.startOffsetSamples)));
			const double bx0 = sampleToX(static_cast<std::size_t>(std::max<std::int64_t>(0, static_cast<std::int64_t>(b.startSample) + b.startOffsetSamples)));
			if (bx0 - ax1 < r.width() * 0.08)
			{
				const double ay = midiToY(static_cast<double>(a.targetMidiNote) + a.fineCents / 100.0);
				const double by = midiToY(static_cast<double>(b.targetMidiNote) + b.fineCents / 100.0);
				p.drawLine(QPointF(ax1, ay), QPointF(bx0, by));
			}
		}
	}

	// Render note blobs
	if (m_dsp)
	{
		for (const auto& b : m_dsp->blobs())
		{
			paintBlob(p, b, b.id == m_selectedBlobId);
		}
	}
}

void PitchCraftCanvas::mousePressEvent(QMouseEvent* event)
{
	if (!m_dsp || event->button() != Qt::LeftButton)
	{
		return;
	}
	const QPointF pos = event->position();
	const std::uint32_t hit = hitTestBlob(pos);
	if (hit == 0)
	{
		m_selectedBlobId = 0;
		emit blobSelected(0);
		update();
		return;
	}

	m_selectedBlobId = hit;
	emit blobSelected(hit);

	if (m_mode == PitchCraftToolMode::SeparationSplit)
	{
		emit blobSplitRequested(hit, xToSample(pos.x()));
		return;
	}

	if (const auto* b = m_dsp->findBlob(hit))
	{
		if (m_mode == PitchCraftToolMode::SeparationType)
		{
			m_dsp->pushUndo();
			const auto nextType = (b->separationType == pitchcraft::SeparationType::Hard)
				? pitchcraft::SeparationType::Soft
				: pitchcraft::SeparationType::Hard;
			m_dsp->setBlobSeparationType(hit, nextType);
			emit blobEdited(hit);
			update();
			return;
		}
		if (m_mode == PitchCraftToolMode::TimingHandle)
		{
			m_dsp->pushUndo();
			const double s = static_cast<double>(xToSample(pos.x()));
			const double norm = (b->endSample > b->startSample)
				? ((s - static_cast<double>(b->startSample)) / static_cast<double>(b->endSample - b->startSample))
				: 0.5;
			m_dsp->addTimeHandle(hit, norm, 0);
			emit blobEdited(hit);
			update();
			return;
		}

		m_dsp->pushUndo();
		m_dragging = true;
		m_dragStartPos = pos;
		m_dragStartMidi = b->targetMidiNote;
		m_dragStartOffset = b->startOffsetSamples;
		switch (m_mode)
		{
		case PitchCraftToolMode::PitchMod: m_dragStartVal = b->pitchModPercent; break;
		case PitchCraftToolMode::PitchDrift: m_dragStartVal = b->pitchDriftPercent; break;
		case PitchCraftToolMode::Formant: m_dragStartVal = b->formantShiftSemi; break;
		case PitchCraftToolMode::AmpGain: m_dragStartVal = b->gainDb; break;
		case PitchCraftToolMode::AmpFade: m_dragStartVal = b->fadeInMs; break;
		case PitchCraftToolMode::AmpSibilance: m_dragStartVal = b->sibilanceDb; break;
		case PitchCraftToolMode::TimingAttack: m_dragStartVal = b->attackSpeed; break;
		default: m_dragStartVal = 0.0; break;
		}
	}
	update();
}

void PitchCraftCanvas::mouseMoveEvent(QMouseEvent* event)
{
	if (!m_dragging || !m_dsp || m_selectedBlobId == 0)
	{
		return;
	}
	const QPointF pos = event->position();
	const double dy = m_dragStartPos.y() - pos.y();
	const double dx = pos.x() - m_dragStartPos.x();
	const auto* b = m_dsp->findBlob(m_selectedBlobId);
	if (!b)
	{
		return;
	}

	switch (m_mode)
	{
	case PitchCraftToolMode::Smart:
	case PitchCraftToolMode::PitchCenter:
	{
		const int newMidi = static_cast<int>(std::llround(yToMidi(pos.y())));
		const bool snap = (m_dsp->snapMode() != pitchcraft::SnapMode::NoSnap);
		m_dsp->setBlobPitchCenter(m_selectedBlobId, newMidi, 0.0, snap);
		break;
	}
	case PitchCraftToolMode::PitchMod:
		m_dsp->setBlobModulation(m_selectedBlobId, m_dragStartVal + dy * 1.2);
		break;
	case PitchCraftToolMode::PitchDrift:
		m_dsp->setBlobDrift(m_selectedBlobId, m_dragStartVal + dy * 1.2);
		break;
	case PitchCraftToolMode::Formant:
		m_dsp->setBlobFormant(m_selectedBlobId, m_dragStartVal + dy * 0.08);
		break;
	case PitchCraftToolMode::AmpGain:
		m_dsp->setBlobAmplitude(m_selectedBlobId, m_dragStartVal + dy * 0.15, b->muted, b->sibilanceDb);
		break;
	case PitchCraftToolMode::AmpFade:
		m_dsp->setBlobFadeAndTransition(m_selectedBlobId, m_dragStartVal + dx * 0.8, b->fadeOutMs, b->transitionSlope);
		break;
	case PitchCraftToolMode::AmpSibilance:
		m_dsp->setBlobAmplitude(m_selectedBlobId, b->gainDb, b->muted, m_dragStartVal + dy * 0.15);
		break;
	case PitchCraftToolMode::TimingMove:
	{
		const std::int64_t deltaSamples = static_cast<std::int64_t>(xToSample(pos.x())) - static_cast<std::int64_t>(xToSample(m_dragStartPos.x()));
		m_dsp->setBlobTiming(m_selectedBlobId, m_dragStartOffset + deltaSamples, b->attackSpeed, b->timeStretch);
		break;
	}
	case PitchCraftToolMode::TimingAttack:
		m_dsp->setBlobTiming(m_selectedBlobId, b->startOffsetSamples, m_dragStartVal + dy * 0.02, b->timeStretch);
		break;
	default:
		break;
	}

	emit blobEdited(m_selectedBlobId);
	update();
}

void PitchCraftCanvas::mouseReleaseEvent(QMouseEvent* /*event*/)
{
	m_dragging = false;
}

} // namespace lmms::gui

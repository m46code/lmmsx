/*
 * SpectralQ4Dialog.cpp - Pro-Q 4 inspired Qt UI for SpectralQ4 (clean-room original)
 *
 * Theme: matte obsidian/graphite canvas, crisp slate panels, cyan/teal spectrum & active curve,
 * warm amber/coral dynamic/spectral & solo highlights.
 * Pure ASCII string literals in tr(...) for MSVC Windows 10 compatibility without /utf-8.
 */

#include "SpectralQ4Dialog.h"
#include "SpectralQ4Controls.h"
#include "SpectralQ4Effect.h"

#include <QAction>
#include <QActionGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRadialGradient>
#include <QResizeEvent>
#include <QTimer>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace lmms::gui
{

namespace
{
constexpr double kMinFreqHz = 20.0;
constexpr double kMaxFreqHz = 20000.0;
constexpr double kMinSpecDb = -90.0;
constexpr double kMaxSpecDb = 0.0;
constexpr double kPianoStripHeight = 22.0;

// Theme palette: Matte Obsidian / Slate + Cyan/Teal + Warm Amber/Coral
const QColor kBgObsidian(14, 17, 22);
const QColor kBgCanvasEdge(10, 12, 16);
const QColor kPanelSlate(24, 29, 38);
const QColor kGridMajor(44, 52, 66);
const QColor kGridMinor(28, 34, 44);
const QColor kTextPrimary(226, 232, 240);
const QColor kTextMuted(138, 152, 172);
const QColor kAccentCyan(42, 209, 201);
const QColor kAccentTeal(26, 148, 150);
const QColor kAccentAmber(242, 159, 75);
const QColor kAccentCoral(240, 106, 94);

bool isBlackKey(int midiNote)
{
	const int pc = ((midiNote % 12) + 12) % 12;
	return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
}

QColor placementColor(spectralq4::StereoPlacement p)
{
	switch (p)
	{
	case spectralq4::StereoPlacement::Left:  return QColor(96, 185, 255);
	case spectralq4::StereoPlacement::Right: return QColor(240, 118, 128);
	case spectralq4::StereoPlacement::Mid:   return QColor(42, 209, 201);
	case spectralq4::StereoPlacement::Side:  return QColor(242, 159, 75);
	case spectralq4::StereoPlacement::Stereo:
	default: return kAccentCyan;
	}
}
} // namespace

// ============================================================================
// SpectralQ4Meter - Live stereo output peak meter
// ============================================================================

SpectralQ4Meter::SpectralQ4Meter(SpectralQ4Effect* effect, QWidget* parent)
	: QWidget(parent)
	, m_effect(effect)
{
	setFixedSize(26, 28);
}

void SpectralQ4Meter::paintEvent(QPaintEvent* /*event*/)
{
	QPainter p(this);
	p.fillRect(rect(), QColor(12, 15, 20));
	p.setPen(QColor(46, 54, 68));
	p.drawRect(rect().adjusted(0, 0, -1, -1));

	const double lDb = std::clamp(m_effect->dsp().outputPeakLeftDb(), -60.0, 6.0);
	const double rDb = std::clamp(m_effect->dsp().outputPeakRightDb(), -60.0, 6.0);
	const double h = static_cast<double>(height() - 4);

	auto drawBar = [&](int x, double db)
	{
		const double norm = (db + 60.0) / 66.0;
		const double barH = std::max(0.0, h * norm);
		QColor col = kAccentCyan;
		if (db > 0.0) { col = kAccentCoral; }
		else if (db > -6.0) { col = kAccentAmber; }
		p.fillRect(QRectF(x, 2.0 + (h - barH), 8.0, barH), col);
	};

	drawBar(4, lDb);
	drawBar(14, rDb);
}

// ============================================================================
// SpectralQ4Canvas - Interactive EQ Curve, Dual FFT, Piano Strip & Sketch
// ============================================================================

SpectralQ4Canvas::SpectralQ4Canvas(SpectralQ4Effect* effect, QWidget* parent)
	: QWidget(parent)
	, m_effect(effect)
{
	setMinimumSize(640, 320);
	setMouseTracking(true);
	setFocusPolicy(Qt::StrongFocus);
}

void SpectralQ4Canvas::setSelectedBands(const std::set<int>& indices, int primary)
{
	m_selectedBands = indices;
	m_primaryBand = primary;
	update();
}

void SpectralQ4Canvas::setSketchMode(bool enabled)
{
	m_sketchMode = enabled;
	setCursor(enabled ? Qt::CrossCursor : Qt::ArrowCursor);
	m_sketchPoints.clear();
	update();
}

void SpectralQ4Canvas::setPianoVisible(bool visible)
{
	m_pianoVisible = visible;
	update();
}

void SpectralQ4Canvas::setNoteSnap(bool enabled)
{
	m_noteSnap = enabled;
}

void SpectralQ4Canvas::setDisplayRangeDb(double rangeDb)
{
	m_fixedRangeDb = rangeDb;
	updateAutoRange();
	update();
}

QRectF SpectralQ4Canvas::plotRect() const
{
	const double bottomPad = m_pianoVisible ? (kPianoStripHeight + 18.0) : 22.0;
	return QRectF(42.0, 14.0, std::max(100.0, width() - 56.0), std::max(100.0, height() - 14.0 - bottomPad));
}

QRectF SpectralQ4Canvas::pianoRect() const
{
	const QRectF r = plotRect();
	return QRectF(r.left(), r.bottom() + 18.0, r.width(), kPianoStripHeight);
}

double SpectralQ4Canvas::xToFreq(double x) const
{
	const QRectF r = plotRect();
	const double t = std::clamp((x - r.left()) / std::max(1.0, r.width()), 0.0, 1.0);
	return kMinFreqHz * std::pow(kMaxFreqHz / kMinFreqHz, t);
}

double SpectralQ4Canvas::freqToX(double freqHz) const
{
	const QRectF r = plotRect();
	const double f = std::clamp(freqHz, kMinFreqHz, kMaxFreqHz);
	const double t = std::log(f / kMinFreqHz) / std::log(kMaxFreqHz / kMinFreqHz);
	return r.left() + t * r.width();
}

double SpectralQ4Canvas::yToGain(double y) const
{
	const QRectF r = plotRect();
	const double t = std::clamp((y - r.top()) / std::max(1.0, r.height()), 0.0, 1.0);
	return m_effectiveRangeDb * (1.0 - 2.0 * t);
}

double SpectralQ4Canvas::gainToY(double gainDb) const
{
	const QRectF r = plotRect();
	const double g = std::clamp(gainDb, -m_effectiveRangeDb, m_effectiveRangeDb);
	const double t = 0.5 * (1.0 - g / std::max(1.0, m_effectiveRangeDb));
	return r.top() + t * r.height();
}

double SpectralQ4Canvas::specDbToY(double db) const
{
	const QRectF r = plotRect();
	const double clamped = std::clamp(db, kMinSpecDb, kMaxSpecDb);
	const double t = (kMaxSpecDb - clamped) / (kMaxSpecDb - kMinSpecDb);
	return r.top() + t * r.height();
}

QPointF SpectralQ4Canvas::bandToCanvasPos(int bandIndex) const
{
	if (bandIndex < 0 || static_cast<std::size_t>(bandIndex) >= spectralq4::kMaxBands)
	{
		return plotRect().center();
	}
	const auto& b = m_effect->dsp().bandParams(static_cast<std::size_t>(bandIndex));
	return QPointF(freqToX(b.freqHz), gainToY(b.gainDb));
}

int SpectralQ4Canvas::hitTestBand(const QPointF& pos) const
{
	double bestDist = 14.0;
	int bestIdx = -1;
	for (std::size_t i = 0; i < spectralq4::kMaxBands; ++i)
	{
		const auto& b = m_effect->dsp().bandParams(i);
		if (!b.enabled) { continue; }
		const double bx = freqToX(b.freqHz);
		const double by = gainToY(b.gainDb);
		const double d = std::hypot(pos.x() - bx, pos.y() - by);
		if (d < bestDist)
		{
			bestDist = d;
			bestIdx = static_cast<int>(i);
		}
	}
	return bestIdx;
}

void SpectralQ4Canvas::updateAutoRange()
{
	if (m_fixedRangeDb > 0.0)
	{
		m_effectiveRangeDb = m_fixedRangeDb;
		return;
	}
	double maxAbsGain = 4.0;
	for (std::size_t i = 0; i < spectralq4::kMaxBands; ++i)
	{
		const auto& b = m_effect->dsp().bandParams(i);
		if (!b.enabled) { continue; }
		maxAbsGain = std::max(maxAbsGain, std::abs(b.gainDb));
		if (b.dynamicEnabled)
		{
			maxAbsGain = std::max(maxAbsGain, std::abs(b.gainDb + b.dynamicRangeDb));
		}
	}
	if (maxAbsGain <= 5.5) { m_effectiveRangeDb = 6.0; }
	else if (maxAbsGain <= 11.0) { m_effectiveRangeDb = 12.0; }
	else if (maxAbsGain <= 17.0) { m_effectiveRangeDb = 18.0; }
	else { m_effectiveRangeDb = 30.0; }
}

void SpectralQ4Canvas::drawPianoStrip(QPainter& p, const QRectF& rect) const
{
	// Render MIDI notes 24 (C1) .. 120 (C9) aligned to logarithmic frequency axis
	p.fillRect(rect, QColor(18, 22, 29));
	const int startNote = 21; // A0 (~27.5 Hz)
	const int endNote = 127;

	// White keys
	for (int n = startNote; n <= endNote; ++n)
	{
		if (isBlackKey(n)) { continue; }
		const double fLo = spectralq4::SpectralQ4Dsp::midiNoteToFreq(n) * std::pow(2.0, -0.5 / 12.0);
		const double fHi = spectralq4::SpectralQ4Dsp::midiNoteToFreq(n) * std::pow(2.0, 0.5 / 12.0);
		const double x0 = freqToX(fLo);
		const double x1 = freqToX(fHi);
		if (x1 <= rect.left() || x0 >= rect.right()) { continue; }
		const QRectF keyR(std::max(rect.left(), x0), rect.top(), std::min(rect.right(), x1) - std::max(rect.left(), x0), rect.height());
		p.fillRect(keyR, QColor(36, 43, 55));
		p.setPen(QColor(20, 24, 31));
		p.drawRect(keyR);
		if (n % 12 == 0 && keyR.width() > 14.0)
		{
			p.setPen(kTextMuted);
			p.drawText(keyR.adjusted(1, 0, -1, -1), Qt::AlignBottom | Qt::AlignHCenter,
				QString("C%1").arg((n / 12) - 1));
		}
	}

	// Black keys
	for (int n = startNote; n <= endNote; ++n)
	{
		if (!isBlackKey(n)) { continue; }
		const double fLo = spectralq4::SpectralQ4Dsp::midiNoteToFreq(n) * std::pow(2.0, -0.35 / 12.0);
		const double fHi = spectralq4::SpectralQ4Dsp::midiNoteToFreq(n) * std::pow(2.0, 0.35 / 12.0);
		const double x0 = freqToX(fLo);
		const double x1 = freqToX(fHi);
		if (x1 <= rect.left() || x0 >= rect.right()) { continue; }
		const QRectF keyR(std::max(rect.left(), x0), rect.top(), std::min(rect.right(), x1) - std::max(rect.left(), x0), rect.height() * 0.6);
		p.fillRect(keyR, QColor(12, 15, 20));
	}

	// Highlight selected band pitch on piano strip
	if (m_primaryBand >= 0 && static_cast<std::size_t>(m_primaryBand) < spectralq4::kMaxBands)
	{
		const auto& b = m_effect->dsp().bandParams(static_cast<std::size_t>(m_primaryBand));
		if (b.enabled)
		{
			const double x = freqToX(b.freqHz);
			p.setPen(QPen(kAccentAmber, 2.0));
			p.drawLine(QPointF(x, rect.top()), QPointF(x, rect.bottom()));
		}
	}
}

void SpectralQ4Canvas::paintEvent(QPaintEvent* /*event*/)
{
	updateAutoRange();
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);

	// Matte obsidian backdrop with subtle radial depth
	QRadialGradient bgGrad(plotRect().center(), width() * 0.72);
	bgGrad.setColorAt(0.0, QColor(20, 25, 34));
	bgGrad.setColorAt(1.0, kBgCanvasEdge);
	p.fillRect(rect(), bgGrad);

	const QRectF r = plotRect();
	p.fillRect(r, kBgObsidian);

	// Vertical logarithmic frequency grid
	const std::vector<double> majorFreqs = {20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000};
	const std::vector<double> minorFreqs = {30, 40, 60, 70, 80, 90, 300, 400, 600, 700, 800, 900, 3000, 4000, 6000, 7000, 8000, 9000, 15000};

	QFont smallFont = font();
	smallFont.setPointSize(8);
	p.setFont(smallFont);

	p.setPen(QPen(kGridMinor, 1.0));
	for (double f : minorFreqs)
	{
		const double x = freqToX(f);
		p.drawLine(QPointF(x, r.top()), QPointF(x, r.bottom()));
	}
	for (double f : majorFreqs)
	{
		const double x = freqToX(f);
		p.setPen(QPen(kGridMajor, 1.0));
		p.drawLine(QPointF(x, r.top()), QPointF(x, r.bottom()));
		p.setPen(kTextMuted);
		const QString label = (f >= 1000.0) ? QString("%1k").arg(f / 1000.0, 0, 'g', 2) : QString::number(static_cast<int>(f));
		p.drawText(QRectF(x - 18.0, r.bottom() + 2.0, 36.0, 14.0), Qt::AlignCenter, label);
	}

	// Horizontal dB grid
	const double step = (m_effectiveRangeDb <= 6.0) ? 3.0 : (m_effectiveRangeDb <= 12.0 ? 3.0 : 6.0);
	for (double db = -m_effectiveRangeDb; db <= m_effectiveRangeDb + 0.01; db += step)
	{
		const double y = gainToY(db);
		p.setPen(QPen(std::abs(db) < 0.01 ? QColor(72, 86, 108) : kGridMajor, std::abs(db) < 0.01 ? 1.2 : 0.8));
		p.drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
		p.setPen(kTextMuted);
		p.drawText(QRectF(2.0, y - 7.0, 36.0, 14.0), Qt::AlignRight | Qt::AlignVCenter,
			QString("%1%2").arg(db > 0 ? "+" : "").arg(static_cast<int>(std::round(db))));
	}

	const auto& dsp = m_effect->dsp();
	const auto& g = dsp.globalParams();

	p.save();
	p.setClipRect(r);

	// Dual Pre/Post FFT Analyzer
	auto buildSpectrumPath = [&](const std::array<float, spectralq4::kSpectrumBins>& spec)
	{
		QPainterPath path;
		bool started = false;
		for (std::size_t i = 1; i < spectralq4::kSpectrumBins; ++i)
		{
			const double freq = dsp.binToFreqHz(i);
			if (freq < kMinFreqHz || freq > kMaxFreqHz) { continue; }
			const double x = freqToX(freq);
			const double y = specDbToY(static_cast<double>(spec[i]));
			if (!started)
			{
				path.moveTo(x, r.bottom());
				path.lineTo(x, y);
				started = true;
			}
			else
			{
				path.lineTo(x, y);
			}
		}
		if (started)
		{
			path.lineTo(r.right(), r.bottom());
			path.closeSubpath();
		}
		return path;
	};

	if (g.analyzerShowPre)
	{
		const QPainterPath prePath = buildSpectrumPath(dsp.preSpectrumDb());
		p.fillPath(prePath, QColor(92, 114, 142, 42));
		p.setPen(QPen(QColor(112, 138, 168, 110), 1.0));
		p.drawPath(prePath);
	}

	if (g.analyzerShowPost)
	{
		const QPainterPath postPath = buildSpectrumPath(dsp.postSpectrumDb());
		QLinearGradient specGrad(0, r.top(), 0, r.bottom());
		specGrad.setColorAt(0.0, QColor(42, 209, 201, 105));
		specGrad.setColorAt(1.0, QColor(20, 96, 104, 12));
		p.fillPath(postPath, specGrad);
		p.setPen(QPen(QColor(42, 209, 201, 165), 1.25));
		p.drawPath(postPath);
	}

	// Reference spectrum overlay (EQ Match)
	if (dsp.hasReferenceSpectrum())
	{
		QPainterPath refPath;
		bool started = false;
		const auto& ref = dsp.refSpectrumDb();
		for (std::size_t i = 1; i < spectralq4::kSpectrumBins; ++i)
		{
			const double f = dsp.binToFreqHz(i);
			if (f < kMinFreqHz || f > kMaxFreqHz) { continue; }
			const QPointF pt(freqToX(f), specDbToY(static_cast<double>(ref[i])));
			if (!started) { refPath.moveTo(pt); started = true; }
			else { refPath.lineTo(pt); }
		}
		p.setPen(QPen(QColor(242, 159, 75, 190), 1.3, Qt::DashLine));
		p.drawPath(refPath);
	}

	// Collision / Masking highlight overlay (amber-coral vertical glow where energy peaks cluster)
	if (g.collisionHighlight)
	{
		const auto& post = dsp.postSpectrumDb();
		const auto& ref = dsp.refSpectrumDb();
		const bool hasRef = dsp.hasReferenceSpectrum();
		for (std::size_t i = 2; i < spectralq4::kSpectrumBins; i += 2)
		{
			const double f = dsp.binToFreqHz(i);
			if (f < kMinFreqHz || f > kMaxFreqHz) { continue; }
			const double pVal = static_cast<double>(post[i]);
			const double severity = hasRef
				? std::clamp((std::min(pVal, static_cast<double>(ref[i])) + 52.0) / 38.0, 0.0, 1.0)
				: std::clamp((pVal + 24.0) / 24.0, 0.0, 1.0);
			if (severity > 0.22)
			{
				const double x = freqToX(f);
				QLinearGradient mg(0, r.top(), 0, r.bottom());
				mg.setColorAt(0.0, QColor(240, 106, 94, static_cast<int>(severity * 75)));
				mg.setColorAt(1.0, QColor(240, 106, 94, 0));
				p.fillRect(QRectF(x - 2.0, r.top(), 4.0, r.height()), mg);
			}
		}
	}

	// Active selected band shaded fill
	if (m_primaryBand >= 0 && static_cast<std::size_t>(m_primaryBand) < spectralq4::kMaxBands)
	{
		const auto& b = dsp.bandParams(static_cast<std::size_t>(m_primaryBand));
		if (b.enabled)
		{
			QPainterPath bandFill;
			const int samples = 180;
			const double zeroY = gainToY(0.0);
			bandFill.moveTo(r.left(), zeroY);
			for (int s = 0; s <= samples; ++s)
			{
				const double x = r.left() + r.width() * (static_cast<double>(s) / samples);
				const double f = xToFreq(x);
				const double mag = dsp.computeBandMagnitudeDb(static_cast<std::size_t>(m_primaryBand), f, true);
				bandFill.lineTo(x, gainToY(mag));
			}
			bandFill.lineTo(r.right(), zeroY);
			bandFill.closeSubpath();
			QColor fc = (b.dynamicEnabled || b.spectralEnabled || b.solo) ? kAccentAmber : placementColor(b.placement);
			fc.setAlpha(48);
			p.fillPath(bandFill, fc);
		}
	}

	// Composite EQ response curve (bright cyan/teal)
	QPainterPath curvePath;
	QPainterPath curveFill;
	const int samples = 260;
	const double zeroY = gainToY(0.0);
	curveFill.moveTo(r.left(), zeroY);
	for (int s = 0; s <= samples; ++s)
	{
		const double x = r.left() + r.width() * (static_cast<double>(s) / samples);
		const double f = xToFreq(x);
		const double mag = dsp.computeCompositeMagnitudeDb(f, true);
		const double y = gainToY(mag);
		if (s == 0) { curvePath.moveTo(x, y); }
		else { curvePath.lineTo(x, y); }
		curveFill.lineTo(x, y);
	}
	curveFill.lineTo(r.right(), zeroY);
	curveFill.closeSubpath();

	p.fillPath(curveFill, QColor(42, 209, 201, 22));
	p.setPen(QPen(kAccentCyan, 2.3));
	p.drawPath(curvePath);

	// EQ Sketch freehand overlay
	if (m_sketchMode && m_sketchPoints.size() >= 2)
	{
		QPainterPath sk;
		sk.moveTo(m_sketchPoints.front());
		for (std::size_t i = 1; i < m_sketchPoints.size(); ++i)
		{
			sk.lineTo(m_sketchPoints[i]);
		}
		p.setPen(QPen(kAccentCoral, 2.2, Qt::DashLine));
		p.drawPath(sk);
	}

	// Band nodes + dynamic range halos
	for (std::size_t i = 0; i < spectralq4::kMaxBands; ++i)
	{
		const auto& b = dsp.bandParams(i);
		if (!b.enabled) { continue; }
		const double x = freqToX(b.freqHz);
		const double y = gainToY(b.gainDb);
		const bool isSelected = (m_selectedBands.count(static_cast<int>(i)) > 0);
		const bool isHovered = (m_hoveredBand == static_cast<int>(i));

		QColor nodeCol = placementColor(b.placement);
		if (b.muted) { nodeCol = QColor(98, 108, 122); }
		else if (b.solo) { nodeCol = kAccentCoral; }
		else if (b.spectralEnabled || b.dynamicEnabled) { nodeCol = kAccentAmber; }

		// Dynamic range outer indicator & real-time gain line
		if (b.dynamicEnabled && std::abs(b.dynamicRangeDb) > 0.05)
		{
			const double ry = gainToY(b.gainDb + b.dynamicRangeDb);
			p.setPen(QPen(kAccentAmber, 1.6, Qt::DotLine));
			p.drawLine(QPointF(x, y), QPointF(x, ry));
			p.setPen(QPen(kAccentAmber, 1.6));
			p.drawArc(QRectF(x - 12.0, y - 12.0, 24.0, 24.0), 0, 360 * 16);

			const double curDyn = dsp.lastBandDynamicGainDb(i);
			if (std::abs(curDyn) > 0.05)
			{
				const double dy = gainToY(b.gainDb + curDyn);
				p.setPen(QPen(kAccentCoral, 2.6));
				p.drawLine(QPointF(x, y), QPointF(x, dy));
			}
		}

		// Node circle
		const double rad = (isSelected || isHovered) ? 9.5 : 7.5;
		p.setBrush(nodeCol);
		p.setPen(QPen(isSelected ? Qt::white : QColor(14, 17, 22), isSelected ? 2.0 : 1.3));
		p.drawEllipse(QPointF(x, y), rad, rad);

		// Numeric label inside node
		QFont nf = font();
		nf.setPointSize(7);
		nf.setBold(true);
		p.setFont(nf);
		p.setPen(QColor(12, 15, 20));
		p.drawText(QRectF(x - rad, y - rad, rad * 2.0, rad * 2.0), Qt::AlignCenter, QString::number(static_cast<int>(i) + 1));
	}

	p.restore();

	// Canvas border
	p.setPen(QPen(kGridMajor, 1.0));
	p.drawRect(r);

	// Piano display strip along bottom edge
	if (m_pianoVisible)
	{
		drawPianoStrip(p, pianoRect());
	}
}

void SpectralQ4Canvas::mousePressEvent(QMouseEvent* event)
{
	if (event->button() != Qt::LeftButton) { return; }
	const QPointF pos = event->position();

	if (m_sketchMode)
	{
		m_isSketching = true;
		m_sketchPoints.clear();
		m_sketchPoints.push_back(pos);
		update();
		return;
	}

	const int hit = hitTestBand(pos);
	if (hit >= 0)
	{
		if (event->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier))
		{
			if (m_selectedBands.count(hit) > 0 && m_selectedBands.size() > 1)
			{
				m_selectedBands.erase(hit);
				m_primaryBand = *m_selectedBands.begin();
			}
			else
			{
				m_selectedBands.insert(hit);
				m_primaryBand = hit;
			}
		}
		else
		{
			m_selectedBands.clear();
			m_selectedBands.insert(hit);
			m_primaryBand = hit;
		}
		m_draggingBand = hit;
		m_dragMutated = false;
		m_lastDragPos = pos;
		emit selectionChanged(m_primaryBand);
		update();
	}
	else
	{
		m_selectedBands.clear();
		m_primaryBand = -1;
		emit selectionChanged(-1);
		update();
	}
}

void SpectralQ4Canvas::mouseMoveEvent(QMouseEvent* event)
{
	const QPointF pos = event->position();
	if (m_isSketching)
	{
		m_sketchPoints.push_back(pos);
		update();
		return;
	}

	if (m_draggingBand >= 0 && static_cast<std::size_t>(m_draggingBand) < spectralq4::kMaxBands)
	{
		if (!m_dragMutated)
		{
			emit beforeUserMutation();
			m_dragMutated = true;
		}
		const auto& prev = m_effect->dsp().bandParams(static_cast<std::size_t>(m_draggingBand));
		double newFreq = xToFreq(pos.x());
		if (m_noteSnap)
		{
			newFreq = spectralq4::SpectralQ4Dsp::snapFreqToMidiNote(newFreq);
		}
		const double newGain = yToGain(pos.y());
		const double freqRatio = newFreq / std::max(20.0, prev.freqHz);
		const double gainDelta = newGain - prev.gainDb;

		// Apply to all multi-selected bands
		for (int idx : m_selectedBands)
		{
			auto b = m_effect->dsp().bandParams(static_cast<std::size_t>(idx));
			if (idx == m_draggingBand)
			{
				b.freqHz = newFreq;
				b.gainDb = newGain;
			}
			else
			{
				b.freqHz = std::clamp(b.freqHz * freqRatio, kMinFreqHz, kMaxFreqHz);
				b.gainDb = std::clamp(b.gainDb + gainDelta, -30.0, 30.0);
			}
			emit bandModified(idx, b, false);
		}
		m_lastDragPos = pos;
		update();
		return;
	}

	const int h = hitTestBand(pos);
	if (h != m_hoveredBand)
	{
		m_hoveredBand = h;
		setCursor(m_sketchMode ? Qt::CrossCursor : (h >= 0 ? Qt::OpenHandCursor : Qt::ArrowCursor));
		update();
	}
}

void SpectralQ4Canvas::mouseReleaseEvent(QMouseEvent* event)
{
	if (event->button() != Qt::LeftButton) { return; }

	if (m_isSketching)
	{
		m_isSketching = false;
		if (m_sketchPoints.size() >= 3)
		{
			std::vector<double> freqs;
			std::vector<double> gains;
			freqs.reserve(m_sketchPoints.size());
			gains.reserve(m_sketchPoints.size());
			for (const QPointF& pt : m_sketchPoints)
			{
				freqs.push_back(xToFreq(pt.x()));
				gains.push_back(yToGain(pt.y()));
			}
			emit beforeUserMutation();
			emit sketchFinished(freqs, gains);
		}
		m_sketchPoints.clear();
		update();
		return;
	}

	m_draggingBand = -1;
	m_dragMutated = false;
}

void SpectralQ4Canvas::mouseDoubleClickEvent(QMouseEvent* event)
{
	if (event->button() != Qt::LeftButton || m_sketchMode) { return; }
	const QPointF pos = event->position();
	const int hit = hitTestBand(pos);
	if (hit >= 0)
	{
		emit beforeUserMutation();
		emit bandDeleteRequested(hit);
	}
	else if (plotRect().contains(pos))
	{
		emit beforeUserMutation();
		double f = xToFreq(pos.x());
		if (m_noteSnap) { f = spectralq4::SpectralQ4Dsp::snapFreqToMidiNote(f); }
		emit bandCreateRequested(f, yToGain(pos.y()));
	}
}

void SpectralQ4Canvas::wheelEvent(QWheelEvent* event)
{
	const int target = (m_hoveredBand >= 0) ? m_hoveredBand : m_primaryBand;
	if (target >= 0 && static_cast<std::size_t>(target) < spectralq4::kMaxBands)
	{
		emit beforeUserMutation();
		const double delta = event->angleDelta().y() / 120.0;
		const double factor = std::pow(1.12, delta);
		for (int idx : m_selectedBands)
		{
			auto b = m_effect->dsp().bandParams(static_cast<std::size_t>(idx));
			b.q = std::clamp(b.q * factor, 0.1, 24.0);
			emit bandModified(idx, b, false);
		}
		if (m_selectedBands.count(target) == 0)
		{
			auto b = m_effect->dsp().bandParams(static_cast<std::size_t>(target));
			b.q = std::clamp(b.q * factor, 0.1, 24.0);
			emit bandModified(target, b, false);
		}
		event->accept();
		update();
	}
}

void SpectralQ4Canvas::contextMenuEvent(QContextMenuEvent* event)
{
	const int hit = hitTestBand(event->pos());
	if (hit >= 0)
	{
		m_selectedBands.clear();
		m_selectedBands.insert(hit);
		m_primaryBand = hit;
		emit selectionChanged(hit);
		showBandContextMenu(hit, event->globalPos());
	}
}

void SpectralQ4Canvas::showBandContextMenu(int bandIndex, const QPoint& globalPos)
{
	const auto b = m_effect->dsp().bandParams(static_cast<std::size_t>(bandIndex));
	QMenu menu(this);
	menu.setStyleSheet(
		"QMenu { background-color: #181D26; color: #E2E8F0; border: 1px solid #2C3442; }"
		"QMenu::item:selected { background-color: #2AD1C9; color: #0E1116; }");

	QMenu* shapeMenu = menu.addMenu(tr("Shape"));
	for (int s = 0; s <= static_cast<int>(spectralq4::FilterShape::AllPass); ++s)
	{
		auto shape = static_cast<spectralq4::FilterShape>(s);
		QAction* a = shapeMenu->addAction(QString::fromLatin1(spectralq4::SpectralQ4Dsp::shapeName(shape)));
		a->setCheckable(true);
		a->setChecked(b.shape == shape);
		connect(a, &QAction::triggered, this, [this, bandIndex, shape]() {
			emit beforeUserMutation();
			auto nb = m_effect->dsp().bandParams(static_cast<std::size_t>(bandIndex));
			nb.shape = shape;
			emit bandModified(bandIndex, nb, false);
		});
	}

	QMenu* slopeMenu = menu.addMenu(tr("Slope"));
	for (int sl = 0; sl <= static_cast<int>(spectralq4::Slope::Brickwall); ++sl)
	{
		auto slope = static_cast<spectralq4::Slope>(sl);
		QAction* a = slopeMenu->addAction(QString::fromLatin1(spectralq4::SpectralQ4Dsp::slopeName(slope)));
		a->setCheckable(true);
		a->setChecked(b.slope == slope);
		connect(a, &QAction::triggered, this, [this, bandIndex, slope]() {
			emit beforeUserMutation();
			auto nb = m_effect->dsp().bandParams(static_cast<std::size_t>(bandIndex));
			nb.slope = slope;
			emit bandModified(bandIndex, nb, false);
		});
	}

	QMenu* stMenu = menu.addMenu(tr("Stereo Placement"));
	for (int pl = 0; pl <= static_cast<int>(spectralq4::StereoPlacement::Side); ++pl)
	{
		auto placement = static_cast<spectralq4::StereoPlacement>(pl);
		QAction* a = stMenu->addAction(QString::fromLatin1(spectralq4::SpectralQ4Dsp::placementName(placement)));
		a->setCheckable(true);
		a->setChecked(b.placement == placement);
		connect(a, &QAction::triggered, this, [this, bandIndex, placement]() {
			emit beforeUserMutation();
			auto nb = m_effect->dsp().bandParams(static_cast<std::size_t>(bandIndex));
			nb.placement = placement;
			emit bandModified(bandIndex, nb, false);
		});
	}

	menu.addSeparator();
	QAction* dynAct = menu.addAction(tr("Dynamic EQ"));
	dynAct->setCheckable(true);
	dynAct->setChecked(b.dynamicEnabled);
	connect(dynAct, &QAction::triggered, this, [this, bandIndex](bool checked) {
		emit beforeUserMutation();
		auto nb = m_effect->dsp().bandParams(static_cast<std::size_t>(bandIndex));
		nb.dynamicEnabled = checked;
		if (checked && std::abs(nb.dynamicRangeDb) < 0.1) { nb.dynamicRangeDb = -6.0; }
		emit bandModified(bandIndex, nb, false);
	});

	QAction* specAct = menu.addAction(tr("Spectral Dynamics"));
	specAct->setCheckable(true);
	specAct->setChecked(b.spectralEnabled);
	connect(specAct, &QAction::triggered, this, [this, bandIndex](bool checked) {
		emit beforeUserMutation();
		auto nb = m_effect->dsp().bandParams(static_cast<std::size_t>(bandIndex));
		nb.spectralEnabled = checked;
		emit bandModified(bandIndex, nb, false);
	});

	menu.addSeparator();
	QAction* soloAct = menu.addAction(tr("Solo Band"));
	soloAct->setCheckable(true);
	soloAct->setChecked(b.solo);
	connect(soloAct, &QAction::triggered, this, [this, bandIndex](bool checked) {
		emit beforeUserMutation();
		auto nb = m_effect->dsp().bandParams(static_cast<std::size_t>(bandIndex));
		nb.solo = checked;
		emit bandModified(bandIndex, nb, false);
	});

	QAction* muteAct = menu.addAction(tr("Bypass Band"));
	muteAct->setCheckable(true);
	muteAct->setChecked(b.muted);
	connect(muteAct, &QAction::triggered, this, [this, bandIndex](bool checked) {
		emit beforeUserMutation();
		auto nb = m_effect->dsp().bandParams(static_cast<std::size_t>(bandIndex));
		nb.muted = checked;
		emit bandModified(bandIndex, nb, false);
	});

	QAction* delAct = menu.addAction(tr("Delete Band"));
	connect(delAct, &QAction::triggered, this, [this, bandIndex]() {
		emit beforeUserMutation();
		emit bandDeleteRequested(bandIndex);
	});

	menu.exec(globalPos);
}

// ============================================================================
// SpectralQ4Dialog - Full Pro-Q 4 style interface
// ============================================================================

SpectralQ4Dialog::SpectralQ4Dialog(SpectralQ4Controls* controls)
	: EffectControlDialog(controls)
	, m_effect(controls->effect())
{
	setWindowTitle(tr("SpectralQ4 - Dynamic & Spectral Mastering EQ"));
	applyTheme();

	m_slotA = m_effect->captureSnapshot();
	m_slotB = m_slotA;

	auto* rootLayout = new QVBoxLayout(this);
	rootLayout->setContentsMargins(8, 6, 8, 6);
	rootLayout->setSpacing(6);

	// ------------------------------------------------------------------------
	// TOP BAR: Brand | Undo/Redo | A/B + Copy | Presets | Sketch/Piano/Snap | Match | Expand
	// ------------------------------------------------------------------------
	auto* topBar = new QHBoxLayout();
	topBar->setSpacing(5);

	auto* brandLabel = new QLabel(tr("SPECTRALQ4"));
	brandLabel->setStyleSheet("color: #2AD1C9; font-weight: bold; font-size: 12px; letter-spacing: 1px; padding-right: 6px;");
	topBar->addWidget(brandLabel);

	m_undoBtn = new QPushButton(tr("Undo"));
	m_redoBtn = new QPushButton(tr("Redo"));
	m_undoBtn->setFixedWidth(48);
	m_redoBtn->setFixedWidth(48);
	topBar->addWidget(m_undoBtn);
	topBar->addWidget(m_redoBtn);

	m_slotABtn = new QPushButton(tr("A"));
	m_slotBBtn = new QPushButton(tr("B"));
	m_copyABBtn = new QPushButton(tr("Copy"));
	m_slotABtn->setCheckable(true);
	m_slotBBtn->setCheckable(true);
	m_slotABtn->setChecked(true);
	m_slotABtn->setFixedWidth(28);
	m_slotBBtn->setFixedWidth(28);
	m_copyABBtn->setFixedWidth(44);
	topBar->addWidget(m_slotABtn);
	topBar->addWidget(m_slotBBtn);
	topBar->addWidget(m_copyABBtn);

	m_presetCombo = new QComboBox();
	for (int i = 0; i <= static_cast<int>(spectralq4::QuickPreset::MasteringTilt); ++i)
	{
		m_presetCombo->addItem(QString::fromLatin1(spectralq4::SpectralQ4Dsp::presetName(static_cast<spectralq4::QuickPreset>(i))));
	}
	m_presetCombo->setMinimumWidth(145);
	topBar->addWidget(m_presetCombo);

	topBar->addStretch(1);

	m_sketchBtn = new QPushButton(tr("EQ Sketch"));
	m_sketchBtn->setCheckable(true);
	topBar->addWidget(m_sketchBtn);

	m_pianoBtn = new QPushButton(tr("Piano"));
	m_pianoBtn->setCheckable(true);
	m_pianoBtn->setChecked(true);
	topBar->addWidget(m_pianoBtn);

	m_snapBtn = new QPushButton(tr("Snap"));
	m_snapBtn->setCheckable(true);
	topBar->addWidget(m_snapBtn);

	m_matchPanelBtn = new QPushButton(tr("Match / List"));
	m_matchPanelBtn->setCheckable(true);
	topBar->addWidget(m_matchPanelBtn);

	m_expandBtn = new QPushButton(tr("Expand"));
	topBar->addWidget(m_expandBtn);

	rootLayout->addLayout(topBar);

	// ------------------------------------------------------------------------
	// COLLAPSIBLE INSTANCE LIST / EQ MATCH DRAWER
	// ------------------------------------------------------------------------
	m_matchDrawer = new QFrame();
	m_matchDrawer->setObjectName("slatePanel");
	auto* matchLayout = new QHBoxLayout(m_matchDrawer);
	matchLayout->setContentsMargins(8, 4, 8, 4);
	matchLayout->setSpacing(8);

	m_captureRefBtn = new QPushButton(tr("Capture Ref Spectrum"));
	m_applyMatchBtn = new QPushButton(tr("EQ Match (8 Bands)"));
	m_matchStatusLabel = new QLabel(tr("Ref: none"));
	m_maskingLabel = new QLabel(tr("Masking: --"));
	m_matchStatusLabel->setStyleSheet("color: #F29F4B;");
	m_maskingLabel->setStyleSheet("color: #2AD1C9;");

	matchLayout->addWidget(new QLabel(tr("EQ Match / Masking:")));
	matchLayout->addWidget(m_captureRefBtn);
	matchLayout->addWidget(m_applyMatchBtn);
	matchLayout->addWidget(m_matchStatusLabel);
	matchLayout->addStretch(1);
	matchLayout->addWidget(m_maskingLabel);
	m_matchDrawer->setVisible(false);
	rootLayout->addWidget(m_matchDrawer);

	// ------------------------------------------------------------------------
	// FULL-WIDTH INTERACTIVE EQ CANVAS + FLOATING BAND HUD
	// ------------------------------------------------------------------------
	m_canvas = new SpectralQ4Canvas(m_effect, this);
	rootLayout->addWidget(m_canvas, 1);

	m_hudPanel = new QFrame(m_canvas);
	m_hudPanel->setObjectName("hudPanel");
	m_hudPanel->setVisible(false);
	auto* hudLayout = new QGridLayout(m_hudPanel);
	hudLayout->setContentsMargins(8, 6, 8, 6);
	hudLayout->setHorizontalSpacing(6);
	hudLayout->setVerticalSpacing(4);

	m_hudTitleLabel = new QLabel(tr("Band #1"));
	m_hudTitleLabel->setStyleSheet("color: #2AD1C9; font-weight: bold;");
	m_hudSoloBtn = new QPushButton(tr("Solo"));
	m_hudSoloBtn->setCheckable(true);
	m_hudMuteBtn = new QPushButton(tr("Mute"));
	m_hudMuteBtn->setCheckable(true);
	m_hudDeleteBtn = new QPushButton(tr("Del"));
	m_hudSoloBtn->setFixedWidth(40);
	m_hudMuteBtn->setFixedWidth(42);
	m_hudDeleteBtn->setFixedWidth(34);

	hudLayout->addWidget(m_hudTitleLabel, 0, 0, 1, 2);
	hudLayout->addWidget(m_hudSoloBtn, 0, 2);
	hudLayout->addWidget(m_hudMuteBtn, 0, 3);
	hudLayout->addWidget(m_hudDeleteBtn, 0, 4);

	m_hudShapeCombo = new QComboBox();
	for (int s = 0; s <= static_cast<int>(spectralq4::FilterShape::AllPass); ++s)
	{
		m_hudShapeCombo->addItem(QString::fromLatin1(spectralq4::SpectralQ4Dsp::shapeName(static_cast<spectralq4::FilterShape>(s))));
	}
	m_hudSlopeCombo = new QComboBox();
	for (int sl = 0; sl <= static_cast<int>(spectralq4::Slope::Brickwall); ++sl)
	{
		m_hudSlopeCombo->addItem(QString::fromLatin1(spectralq4::SpectralQ4Dsp::slopeName(static_cast<spectralq4::Slope>(sl))));
	}
	m_hudPlacementCombo = new QComboBox();
	for (int pl = 0; pl <= static_cast<int>(spectralq4::StereoPlacement::Side); ++pl)
	{
		m_hudPlacementCombo->addItem(QString::fromLatin1(spectralq4::SpectralQ4Dsp::placementName(static_cast<spectralq4::StereoPlacement>(pl))));
	}

	hudLayout->addWidget(m_hudShapeCombo, 1, 0, 1, 2);
	hudLayout->addWidget(m_hudSlopeCombo, 1, 2, 1, 2);
	hudLayout->addWidget(m_hudPlacementCombo, 1, 4);

	m_hudFreqSpin = new QDoubleSpinBox();
	m_hudFreqSpin->setRange(20.0, 20000.0);
	m_hudFreqSpin->setSuffix(" Hz");
	m_hudFreqSpin->setDecimals(1);

	m_hudGainSpin = new QDoubleSpinBox();
	m_hudGainSpin->setRange(-30.0, 30.0);
	m_hudGainSpin->setSuffix(" dB");
	m_hudGainSpin->setSingleStep(0.5);

	m_hudQSpin = new QDoubleSpinBox();
	m_hudQSpin->setRange(0.1, 24.0);
	m_hudQSpin->setPrefix("Q ");
	m_hudQSpin->setSingleStep(0.1);

	hudLayout->addWidget(m_hudFreqSpin, 2, 0, 1, 2);
	hudLayout->addWidget(m_hudGainSpin, 2, 2, 1, 2);
	hudLayout->addWidget(m_hudQSpin, 2, 4);

	m_hudDynCheck = new QCheckBox(tr("Dyn"));
	m_hudDynRangeSpin = new QDoubleSpinBox();
	m_hudDynRangeSpin->setRange(-30.0, 30.0);
	m_hudDynRangeSpin->setSuffix(" dB");
	m_hudAutoThreshCheck = new QCheckBox(tr("Auto"));
	m_hudThreshSpin = new QDoubleSpinBox();
	m_hudThreshSpin->setRange(-60.0, 0.0);
	m_hudThreshSpin->setSuffix(" dB");

	hudLayout->addWidget(m_hudDynCheck, 3, 0);
	hudLayout->addWidget(m_hudDynRangeSpin, 3, 1, 1, 2);
	hudLayout->addWidget(m_hudAutoThreshCheck, 3, 3);
	hudLayout->addWidget(m_hudThreshSpin, 3, 4);

	m_hudAttackSpin = new QDoubleSpinBox();
	m_hudAttackSpin->setRange(0.5, 250.0);
	m_hudAttackSpin->setPrefix("A ");
	m_hudAttackSpin->setSuffix(" ms");
	m_hudReleaseSpin = new QDoubleSpinBox();
	m_hudReleaseSpin->setRange(5.0, 2000.0);
	m_hudReleaseSpin->setPrefix("R ");
	m_hudReleaseSpin->setSuffix(" ms");

	m_hudSpecCheck = new QCheckBox(tr("Spec"));
	m_hudSpecAmtSpin = new QDoubleSpinBox();
	m_hudSpecAmtSpin->setRange(0.0, 1.0);
	m_hudSpecAmtSpin->setSingleStep(0.05);
	m_hudSpecAmtSpin->setPrefix("Amt ");
	m_hudSpecDensitySpin = new QDoubleSpinBox();
	m_hudSpecDensitySpin->setRange(0.0, 1.0);
	m_hudSpecDensitySpin->setSingleStep(0.05);
	m_hudSpecDensitySpin->setPrefix("Den ");

	hudLayout->addWidget(m_hudAttackSpin, 4, 0, 1, 2);
	hudLayout->addWidget(m_hudReleaseSpin, 4, 2, 1, 2);
	hudLayout->addWidget(m_hudSpecCheck, 4, 4);
	hudLayout->addWidget(m_hudSpecAmtSpin, 5, 0, 1, 2);
	hudLayout->addWidget(m_hudSpecDensitySpin, 5, 2, 1, 3);
	m_hudPanel->adjustSize();

	// ------------------------------------------------------------------------
	// BOTTOM BAR: Mode + LinRes | Character | Range/Analyzer | AutoGain | Scale | Inv | Out/Pan + Meter | Bypass
	// ------------------------------------------------------------------------
	auto* bottomBar = new QHBoxLayout();
	bottomBar->setSpacing(5);

	m_modeCombo = new QComboBox();
	for (int m = 0; m <= static_cast<int>(spectralq4::ProcessingMode::LinearPhase); ++m)
	{
		m_modeCombo->addItem(QString::fromLatin1(spectralq4::SpectralQ4Dsp::modeName(static_cast<spectralq4::ProcessingMode>(m))));
	}
	bottomBar->addWidget(m_modeCombo);

	m_linResCombo = new QComboBox();
	for (int r = 0; r <= static_cast<int>(spectralq4::LinearPhaseResolution::Maximum); ++r)
	{
		m_linResCombo->addItem(QString::fromLatin1(spectralq4::SpectralQ4Dsp::linearResName(static_cast<spectralq4::LinearPhaseResolution>(r))));
	}
	bottomBar->addWidget(m_linResCombo);

	m_charCombo = new QComboBox();
	for (int c = 0; c <= static_cast<int>(spectralq4::CharacterMode::Warm); ++c)
	{
		m_charCombo->addItem(QString::fromLatin1(spectralq4::SpectralQ4Dsp::characterName(static_cast<spectralq4::CharacterMode>(c))));
	}
	bottomBar->addWidget(m_charCombo);

	m_rangeCombo = new QComboBox();
	m_rangeCombo->addItems({tr("Auto dB"), tr("+/-6 dB"), tr("+/-12 dB"), tr("+/-18 dB"), tr("+/-30 dB")});
	bottomBar->addWidget(m_rangeCombo);

	m_preCheck = new QCheckBox(tr("Pre"));
	m_postCheck = new QCheckBox(tr("Post"));
	m_freezeCheck = new QCheckBox(tr("Frz"));
	m_maskCheck = new QCheckBox(tr("Mask"));
	m_tiltCombo = new QComboBox();
	m_tiltCombo->addItems({tr("0 dB/o"), tr("3 dB/o"), tr("4.5 dB/o")});
	m_tiltCombo->setCurrentIndex(2);
	bottomBar->addWidget(m_preCheck);
	bottomBar->addWidget(m_postCheck);
	bottomBar->addWidget(m_freezeCheck);
	bottomBar->addWidget(m_tiltCombo);
	bottomBar->addWidget(m_maskCheck);

	bottomBar->addStretch(1);

	m_autoGainCheck = new QCheckBox(tr("AutoG"));
	m_gainScaleSpin = new QDoubleSpinBox();
	m_gainScaleSpin->setRange(0.0, 200.0);
	m_gainScaleSpin->setValue(100.0);
	m_gainScaleSpin->setSuffix("%");
	m_gainScaleSpin->setFixedWidth(64);
	m_phaseInvCheck = new QCheckBox(tr("Inv"));

	m_outGainSpin = new QDoubleSpinBox();
	m_outGainSpin->setRange(-36.0, 36.0);
	m_outGainSpin->setSuffix(" dB");
	m_outGainSpin->setFixedWidth(72);

	m_outPanSpin = new QDoubleSpinBox();
	m_outPanSpin->setRange(-100.0, 100.0);
	m_outPanSpin->setPrefix("P ");
	m_outPanSpin->setFixedWidth(64);

	m_meter = new SpectralQ4Meter(m_effect, this);
	m_bypassBtn = new QPushButton(tr("Bypass"));
	m_bypassBtn->setCheckable(true);

	bottomBar->addWidget(m_autoGainCheck);
	bottomBar->addWidget(m_gainScaleSpin);
	bottomBar->addWidget(m_phaseInvCheck);
	bottomBar->addWidget(m_outGainSpin);
	bottomBar->addWidget(m_outPanSpin);
	bottomBar->addWidget(m_meter);
	bottomBar->addWidget(m_bypassBtn);

	rootLayout->addLayout(bottomBar);

	// ------------------------------------------------------------------------
	// Signal connections
	// ------------------------------------------------------------------------
	connect(m_canvas, &SpectralQ4Canvas::selectionChanged, this, &SpectralQ4Dialog::onSelectionChanged);
	connect(m_canvas, &SpectralQ4Canvas::bandModified, this, &SpectralQ4Dialog::onBandModified);
	connect(m_canvas, &SpectralQ4Canvas::bandCreateRequested, this, &SpectralQ4Dialog::onBandCreateRequested);
	connect(m_canvas, &SpectralQ4Canvas::bandDeleteRequested, this, &SpectralQ4Dialog::onBandDeleteRequested);
	connect(m_canvas, &SpectralQ4Canvas::sketchFinished, this, &SpectralQ4Dialog::onSketchFinished);
	connect(m_canvas, &SpectralQ4Canvas::beforeUserMutation, this, &SpectralQ4Dialog::onPushUndoState);

	connect(m_undoBtn, &QPushButton::clicked, this, &SpectralQ4Dialog::onUndo);
	connect(m_redoBtn, &QPushButton::clicked, this, &SpectralQ4Dialog::onRedo);
	connect(m_slotABtn, &QPushButton::clicked, this, &SpectralQ4Dialog::onSwitchA);
	connect(m_slotBBtn, &QPushButton::clicked, this, &SpectralQ4Dialog::onSwitchB);
	connect(m_copyABBtn, &QPushButton::clicked, this, &SpectralQ4Dialog::onCopyAB);
	connect(m_presetCombo, QOverload<int>::of(&QComboBox::activated), this, &SpectralQ4Dialog::onPresetActivated);
	connect(m_sketchBtn, &QPushButton::toggled, m_canvas, &SpectralQ4Canvas::setSketchMode);
	connect(m_pianoBtn, &QPushButton::toggled, m_canvas, &SpectralQ4Canvas::setPianoVisible);
	connect(m_snapBtn, &QPushButton::toggled, m_canvas, &SpectralQ4Canvas::setNoteSnap);
	connect(m_matchPanelBtn, &QPushButton::toggled, this, &SpectralQ4Dialog::onToggleMatchPanel);
	connect(m_captureRefBtn, &QPushButton::clicked, this, &SpectralQ4Dialog::onCaptureRef);
	connect(m_applyMatchBtn, &QPushButton::clicked, this, &SpectralQ4Dialog::onApplyMatch);
	connect(m_expandBtn, &QPushButton::clicked, this, &SpectralQ4Dialog::onToggleExpanded);

	// Floating HUD connections
	connect(m_hudSoloBtn, &QPushButton::toggled, this, &SpectralQ4Dialog::onHudSoloToggled);
	connect(m_hudMuteBtn, &QPushButton::toggled, this, &SpectralQ4Dialog::onHudMuteToggled);
	connect(m_hudDeleteBtn, &QPushButton::clicked, this, &SpectralQ4Dialog::onHudDeleteClicked);
	connect(m_hudShapeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SpectralQ4Dialog::onHudChanged);
	connect(m_hudSlopeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SpectralQ4Dialog::onHudChanged);
	connect(m_hudPlacementCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SpectralQ4Dialog::onHudChanged);
	connect(m_hudFreqSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &SpectralQ4Dialog::onHudChanged);
	connect(m_hudGainSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &SpectralQ4Dialog::onHudChanged);
	connect(m_hudQSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &SpectralQ4Dialog::onHudChanged);
	connect(m_hudDynCheck, &QCheckBox::toggled, this, &SpectralQ4Dialog::onHudChanged);
	connect(m_hudDynRangeSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &SpectralQ4Dialog::onHudChanged);
	connect(m_hudAutoThreshCheck, &QCheckBox::toggled, this, &SpectralQ4Dialog::onHudChanged);
	connect(m_hudThreshSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &SpectralQ4Dialog::onHudChanged);
	connect(m_hudAttackSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &SpectralQ4Dialog::onHudChanged);
	connect(m_hudReleaseSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &SpectralQ4Dialog::onHudChanged);
	connect(m_hudSpecCheck, &QCheckBox::toggled, this, &SpectralQ4Dialog::onHudChanged);
	connect(m_hudSpecAmtSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &SpectralQ4Dialog::onHudChanged);
	connect(m_hudSpecDensitySpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &SpectralQ4Dialog::onHudChanged);

	// Bottom bar connections
	connect(m_modeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SpectralQ4Dialog::onGlobalChanged);
	connect(m_linResCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SpectralQ4Dialog::onGlobalChanged);
	connect(m_charCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SpectralQ4Dialog::onGlobalChanged);
	connect(m_rangeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SpectralQ4Dialog::onRangeChanged);
	connect(m_preCheck, &QCheckBox::toggled, this, &SpectralQ4Dialog::onGlobalChanged);
	connect(m_postCheck, &QCheckBox::toggled, this, &SpectralQ4Dialog::onGlobalChanged);
	connect(m_freezeCheck, &QCheckBox::toggled, this, &SpectralQ4Dialog::onGlobalChanged);
	connect(m_tiltCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SpectralQ4Dialog::onTiltChanged);
	connect(m_maskCheck, &QCheckBox::toggled, this, &SpectralQ4Dialog::onGlobalChanged);
	connect(m_autoGainCheck, &QCheckBox::toggled, this, &SpectralQ4Dialog::onGlobalChanged);
	connect(m_gainScaleSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &SpectralQ4Dialog::onGlobalChanged);
	connect(m_phaseInvCheck, &QCheckBox::toggled, this, &SpectralQ4Dialog::onGlobalChanged);
	connect(m_outGainSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &SpectralQ4Dialog::onGlobalChanged);
	connect(m_outPanSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &SpectralQ4Dialog::onGlobalChanged);
	connect(m_bypassBtn, &QPushButton::toggled, this, &SpectralQ4Dialog::onGlobalChanged);

	syncGlobalControlsFromDsp();
	updateHistoryButtons();

	m_refreshTimer = new QTimer(this);
	connect(m_refreshTimer, &QTimer::timeout, this, &SpectralQ4Dialog::onRefreshTimer);
	m_refreshTimer->start(33); // ~30 fps analyzer & meters

	resize(960, 520);
}

void SpectralQ4Dialog::applyTheme()
{
	setStyleSheet(
		"QWidget { background-color: #12161D; color: #E2E8F0; font-size: 11px; }"
		"QFrame#slatePanel { background-color: #181D26; border: 1px solid #2C3442; border-radius: 5px; }"
		"QFrame#hudPanel { background-color: rgba(24, 29, 38, 236); border: 1px solid #2AD1C9; border-radius: 6px; }"
		"QPushButton { background-color: #1D2430; border: 1px solid #303949; border-radius: 4px; padding: 3px 8px; color: #E2E8F0; }"
		"QPushButton:hover { border-color: #2AD1C9; }"
		"QPushButton:checked { background-color: #2AD1C9; color: #0E1116; font-weight: bold; border-color: #2AD1C9; }"
		"QComboBox, QDoubleSpinBox { background-color: #181D26; border: 1px solid #2E3746; border-radius: 3px; padding: 2px 4px; color: #E2E8F0; }"
		"QComboBox:hover, QDoubleSpinBox:hover { border-color: #2AD1C9; }"
		"QCheckBox::indicator { width: 12px; height: 12px; border: 1px solid #3A4558; border-radius: 2px; background-color: #181D26; }"
		"QCheckBox::indicator:checked { background-color: #F29F4B; border-color: #F29F4B; }");
}

void SpectralQ4Dialog::resizeEvent(QResizeEvent* event)
{
	EffectControlDialog::resizeEvent(event);
	positionFloatingHud();
}

void SpectralQ4Dialog::onPushUndoState()
{
	m_undoStack.push_back(m_effect->captureSnapshot());
	if (m_undoStack.size() > 50)
	{
		m_undoStack.erase(m_undoStack.begin());
	}
	m_redoStack.clear();
	updateHistoryButtons();
}

void SpectralQ4Dialog::loadSnapshot(const spectralq4::DspSnapshot& snap)
{
	m_effect->restoreSnapshot(snap);
	syncGlobalControlsFromDsp();
	const int p = m_canvas->primaryBand();
	if (p >= 0 && m_effect->dsp().bandParams(static_cast<std::size_t>(p)).enabled)
	{
		syncHudFromBand(p);
	}
	else
	{
		m_hudPanel->setVisible(false);
	}
	m_canvas->update();
}

void SpectralQ4Dialog::onUndo()
{
	if (m_undoStack.empty()) { return; }
	m_redoStack.push_back(m_effect->captureSnapshot());
	const auto prev = m_undoStack.back();
	m_undoStack.pop_back();
	loadSnapshot(prev);
	updateHistoryButtons();
}

void SpectralQ4Dialog::onRedo()
{
	if (m_redoStack.empty()) { return; }
	m_undoStack.push_back(m_effect->captureSnapshot());
	const auto next = m_redoStack.back();
	m_redoStack.pop_back();
	loadSnapshot(next);
	updateHistoryButtons();
}

void SpectralQ4Dialog::onSwitchA()
{
	if (m_activeSlotIsA) { return; }
	m_slotB = m_effect->captureSnapshot();
	m_activeSlotIsA = true;
	m_slotABtn->setChecked(true);
	m_slotBBtn->setChecked(false);
	loadSnapshot(m_slotA);
}

void SpectralQ4Dialog::onSwitchB()
{
	if (!m_activeSlotIsA) { return; }
	m_slotA = m_effect->captureSnapshot();
	m_activeSlotIsA = false;
	m_slotABtn->setChecked(false);
	m_slotBBtn->setChecked(true);
	loadSnapshot(m_slotB);
}

void SpectralQ4Dialog::onCopyAB()
{
	const auto cur = m_effect->captureSnapshot();
	if (m_activeSlotIsA) { m_slotB = cur; }
	else { m_slotA = cur; }
}

void SpectralQ4Dialog::onPresetActivated(int index)
{
	onPushUndoState();
	m_effect->applyPreset(static_cast<spectralq4::QuickPreset>(index));
	syncGlobalControlsFromDsp();
	m_canvas->setSelectedBands({}, -1);
	m_hudPanel->setVisible(false);
	m_canvas->update();
}

void SpectralQ4Dialog::onToggleMatchPanel()
{
	m_matchDrawer->setVisible(m_matchPanelBtn->isChecked());
	updateMatchReadout();
}

void SpectralQ4Dialog::onCaptureRef()
{
	m_effect->captureReferenceSpectrum();
	updateMatchReadout();
	m_canvas->update();
}

void SpectralQ4Dialog::onApplyMatch()
{
	if (!m_effect->dsp().hasReferenceSpectrum()) { return; }
	onPushUndoState();
	m_effect->matchToReferenceSpectrum(8);
	m_canvas->update();
}

void SpectralQ4Dialog::onToggleExpanded()
{
	m_expanded = !m_expanded;
	m_expandBtn->setText(m_expanded ? tr("Compact") : tr("Expand"));
	resize(m_expanded ? 1220 : 960, m_expanded ? 680 : 520);
}

void SpectralQ4Dialog::onSelectionChanged(int primaryBand)
{
	if (primaryBand >= 0 && static_cast<std::size_t>(primaryBand) < spectralq4::kMaxBands
		&& m_effect->dsp().bandParams(static_cast<std::size_t>(primaryBand)).enabled)
	{
		syncHudFromBand(primaryBand);
		m_hudPanel->setVisible(true);
		positionFloatingHud();
	}
	else
	{
		m_hudPanel->setVisible(false);
	}
}

void SpectralQ4Dialog::onBandModified(int bandIndex, const spectralq4::BandParams& params, bool commitUndo)
{
	if (commitUndo) { onPushUndoState(); }
	m_effect->syncBandToDsp(static_cast<std::size_t>(bandIndex), params);
	if (bandIndex == m_canvas->primaryBand())
	{
		syncHudFromBand(bandIndex);
		positionFloatingHud();
	}
}

void SpectralQ4Dialog::onBandCreateRequested(double freqHz, double gainDb)
{
	for (std::size_t i = 0; i < spectralq4::kMaxBands; ++i)
	{
		if (!m_effect->dsp().bandParams(i).enabled)
		{
			spectralq4::BandParams b;
			b.enabled = true;
			b.freqHz = freqHz;
			b.gainDb = gainDb;
			b.q = 1.0;
			b.shape = (freqHz < 45.0) ? spectralq4::FilterShape::LowCut
				: (freqHz > 16000.0 ? spectralq4::FilterShape::HighCut : spectralq4::FilterShape::Bell);
			m_effect->syncBandToDsp(i, b);
			m_canvas->setSelectedBands({static_cast<int>(i)}, static_cast<int>(i));
			syncHudFromBand(static_cast<int>(i));
			m_hudPanel->setVisible(true);
			positionFloatingHud();
			m_canvas->update();
			return;
		}
	}
}

void SpectralQ4Dialog::onBandDeleteRequested(int bandIndex)
{
	if (bandIndex < 0 || static_cast<std::size_t>(bandIndex) >= spectralq4::kMaxBands) { return; }
	spectralq4::BandParams off;
	off.enabled = false;
	m_effect->syncBandToDsp(static_cast<std::size_t>(bandIndex), off);
	m_canvas->setSelectedBands({}, -1);
	m_hudPanel->setVisible(false);
	m_canvas->update();
}

void SpectralQ4Dialog::onSketchFinished(const std::vector<double>& freqsHz, const std::vector<double>& gainsDb)
{
	m_effect->fitSketchCurve(freqsHz, gainsDb);
	m_sketchBtn->setChecked(false);
	m_canvas->setSelectedBands({}, -1);
	m_hudPanel->setVisible(false);
	m_canvas->update();
}

void SpectralQ4Dialog::onHudChanged()
{
	if (m_updatingUi) { return; }
	const int idx = m_canvas->primaryBand();
	if (idx < 0 || static_cast<std::size_t>(idx) >= spectralq4::kMaxBands) { return; }

	onPushUndoState();
	auto b = m_effect->dsp().bandParams(static_cast<std::size_t>(idx));
	b.shape = static_cast<spectralq4::FilterShape>(m_hudShapeCombo->currentIndex());
	b.slope = static_cast<spectralq4::Slope>(m_hudSlopeCombo->currentIndex());
	b.placement = static_cast<spectralq4::StereoPlacement>(m_hudPlacementCombo->currentIndex());
	b.freqHz = m_hudFreqSpin->value();
	b.gainDb = m_hudGainSpin->value();
	b.q = m_hudQSpin->value();
	b.dynamicEnabled = m_hudDynCheck->isChecked();
	b.dynamicRangeDb = m_hudDynRangeSpin->value();
	b.dynamicAutoThreshold = m_hudAutoThreshCheck->isChecked();
	b.dynamicThresholdDb = m_hudThreshSpin->value();
	b.attackMs = m_hudAttackSpin->value();
	b.releaseMs = m_hudReleaseSpin->value();
	b.spectralEnabled = m_hudSpecCheck->isChecked();
	b.spectralAmount = m_hudSpecAmtSpin->value();
	b.spectralDensity = m_hudSpecDensitySpin->value();
	m_effect->syncBandToDsp(static_cast<std::size_t>(idx), b);
	positionFloatingHud();
	m_canvas->update();
}

void SpectralQ4Dialog::onHudSoloToggled(bool checked)
{
	if (m_updatingUi) { return; }
	const int idx = m_canvas->primaryBand();
	if (idx < 0) { return; }
	onPushUndoState();
	auto b = m_effect->dsp().bandParams(static_cast<std::size_t>(idx));
	b.solo = checked;
	m_effect->syncBandToDsp(static_cast<std::size_t>(idx), b);
	m_canvas->update();
}

void SpectralQ4Dialog::onHudMuteToggled(bool checked)
{
	if (m_updatingUi) { return; }
	const int idx = m_canvas->primaryBand();
	if (idx < 0) { return; }
	onPushUndoState();
	auto b = m_effect->dsp().bandParams(static_cast<std::size_t>(idx));
	b.muted = checked;
	m_effect->syncBandToDsp(static_cast<std::size_t>(idx), b);
	m_canvas->update();
}

void SpectralQ4Dialog::onHudDeleteClicked()
{
	const int idx = m_canvas->primaryBand();
	if (idx < 0) { return; }
	onPushUndoState();
	onBandDeleteRequested(idx);
}

void SpectralQ4Dialog::onGlobalChanged()
{
	if (m_updatingUi) { return; }
	auto g = m_effect->dsp().globalParams();
	g.mode = static_cast<spectralq4::ProcessingMode>(m_modeCombo->currentIndex());
	g.linearPhaseRes = static_cast<spectralq4::LinearPhaseResolution>(m_linResCombo->currentIndex());
	g.character = static_cast<spectralq4::CharacterMode>(m_charCombo->currentIndex());
	g.analyzerShowPre = m_preCheck->isChecked();
	g.analyzerShowPost = m_postCheck->isChecked();
	g.analyzerFreeze = m_freezeCheck->isChecked();
	g.collisionHighlight = m_maskCheck->isChecked();
	g.autoGain = m_autoGainCheck->isChecked();
	g.gainScale = m_gainScaleSpin->value() / 100.0;
	g.phaseInvert = m_phaseInvCheck->isChecked();
	g.outputGainDb = m_outGainSpin->value();
	g.outputPan = m_outPanSpin->value() / 100.0;
	g.bypassed = m_bypassBtn->isChecked();
	m_linResCombo->setEnabled(g.mode == spectralq4::ProcessingMode::LinearPhase);
	m_effect->syncGlobalToDsp(g);
	m_canvas->update();
}

void SpectralQ4Dialog::onRangeChanged(int index)
{
	switch (index)
	{
	case 1: m_canvas->setDisplayRangeDb(6.0); break;
	case 2: m_canvas->setDisplayRangeDb(12.0); break;
	case 3: m_canvas->setDisplayRangeDb(18.0); break;
	case 4: m_canvas->setDisplayRangeDb(30.0); break;
	case 0:
	default: m_canvas->setDisplayRangeDb(0.0); break;
	}
	positionFloatingHud();
}

void SpectralQ4Dialog::onTiltChanged(int index)
{
	if (m_updatingUi) { return; }
	auto g = m_effect->dsp().globalParams();
	g.analyzerTiltDbPerOct = (index == 0) ? 0.0 : (index == 1 ? 3.0 : 4.5);
	m_effect->syncGlobalToDsp(g);
}

void SpectralQ4Dialog::onRefreshTimer()
{
	m_canvas->update();
	m_meter->update();
	if (m_matchDrawer->isVisible())
	{
		updateMatchReadout();
	}
}

void SpectralQ4Dialog::syncHudFromBand(int bandIndex)
{
	if (bandIndex < 0 || static_cast<std::size_t>(bandIndex) >= spectralq4::kMaxBands) { return; }
	m_updatingUi = true;
	const auto& b = m_effect->dsp().bandParams(static_cast<std::size_t>(bandIndex));
	m_hudTitleLabel->setText(tr("Band #%1").arg(bandIndex + 1));
	m_hudSoloBtn->setChecked(b.solo);
	m_hudMuteBtn->setChecked(b.muted);
	m_hudShapeCombo->setCurrentIndex(static_cast<int>(b.shape));
	m_hudSlopeCombo->setCurrentIndex(static_cast<int>(b.slope));
	m_hudPlacementCombo->setCurrentIndex(static_cast<int>(b.placement));
	m_hudFreqSpin->setValue(b.freqHz);
	m_hudGainSpin->setValue(b.gainDb);
	m_hudQSpin->setValue(b.q);
	m_hudDynCheck->setChecked(b.dynamicEnabled);
	m_hudDynRangeSpin->setValue(b.dynamicRangeDb);
	m_hudAutoThreshCheck->setChecked(b.dynamicAutoThreshold);
	m_hudThreshSpin->setValue(b.dynamicThresholdDb);
	m_hudAttackSpin->setValue(b.attackMs);
	m_hudReleaseSpin->setValue(b.releaseMs);
	m_hudSpecCheck->setChecked(b.spectralEnabled);
	m_hudSpecAmtSpin->setValue(b.spectralAmount);
	m_hudSpecDensitySpin->setValue(b.spectralDensity);
	m_updatingUi = false;
}

void SpectralQ4Dialog::positionFloatingHud()
{
	if (!m_hudPanel->isVisible()) { return; }
	const int idx = m_canvas->primaryBand();
	if (idx < 0) { return; }
	const QPointF pt = m_canvas->bandToCanvasPos(idx);
	const int w = m_hudPanel->width();
	const int h = m_hudPanel->height();
	int x = static_cast<int>(pt.x() - w / 2);
	int y = static_cast<int>(pt.y() + 18);
	if (y + h > m_canvas->height() - 44)
	{
		y = static_cast<int>(pt.y() - h - 18);
	}
	x = std::clamp(x, 48, std::max(48, m_canvas->width() - w - 16));
	y = std::clamp(y, 16, std::max(16, m_canvas->height() - h - 44));
	m_hudPanel->move(x, y);
}

void SpectralQ4Dialog::syncGlobalControlsFromDsp()
{
	m_updatingUi = true;
	const auto& g = m_effect->dsp().globalParams();
	m_modeCombo->setCurrentIndex(static_cast<int>(g.mode));
	m_linResCombo->setCurrentIndex(static_cast<int>(g.linearPhaseRes));
	m_linResCombo->setEnabled(g.mode == spectralq4::ProcessingMode::LinearPhase);
	m_charCombo->setCurrentIndex(static_cast<int>(g.character));
	m_preCheck->setChecked(g.analyzerShowPre);
	m_postCheck->setChecked(g.analyzerShowPost);
	m_freezeCheck->setChecked(g.analyzerFreeze);
	m_maskCheck->setChecked(g.collisionHighlight);
	m_tiltCombo->setCurrentIndex(g.analyzerTiltDbPerOct < 1.0 ? 0 : (g.analyzerTiltDbPerOct < 4.0 ? 1 : 2));
	m_autoGainCheck->setChecked(g.autoGain);
	m_gainScaleSpin->setValue(g.gainScale * 100.0);
	m_phaseInvCheck->setChecked(g.phaseInvert);
	m_outGainSpin->setValue(g.outputGainDb);
	m_outPanSpin->setValue(g.outputPan * 100.0);
	m_bypassBtn->setChecked(g.bypassed);
	m_updatingUi = false;
}

void SpectralQ4Dialog::updateHistoryButtons()
{
	m_undoBtn->setEnabled(!m_undoStack.empty());
	m_redoBtn->setEnabled(!m_redoStack.empty());
}

void SpectralQ4Dialog::updateMatchReadout()
{
	const auto& dsp = m_effect->dsp();
	const bool hasRef = dsp.hasReferenceSpectrum();
	m_matchStatusLabel->setText(hasRef ? tr("Ref: captured") : tr("Ref: none"));
	m_applyMatchBtn->setEnabled(hasRef);
	if (hasRef)
	{
		const double mask = spectralq4::SpectralQ4Dsp::computeMaskingIndex(dsp.postSpectrumDb(), dsp.refSpectrumDb());
		m_maskingLabel->setText(tr("Masking: %1%").arg(static_cast<int>(std::round(mask * 100.0))));
	}
	else
	{
		m_maskingLabel->setText(tr("Masking: --"));
	}
}

} // namespace lmms::gui

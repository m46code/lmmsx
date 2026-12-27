/*
 * PlaylistWidget.cpp - FL Studio-style Playlist & Picker Panel implementation
 *
 * Clean-room original C++17 / Qt; dark matte obsidian/slate theme.
 * Pure ASCII string literals for Windows 10 MSVC without /utf-8.
 */

#include "PlaylistWidget.h"

#include <QColor>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QMessageBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSplitter>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace lmms::gui
{

namespace
{

constexpr double kTrackHeaderW = 164.0;
constexpr double kTimelineH = 26.0;
constexpr double kClipHeaderH = 14.0;

QColor rgbToColor(std::uint32_t rgb)
{
	return QColor(
		static_cast<int>((rgb >> 16) & 0xFFu),
		static_cast<int>((rgb >> 8) & 0xFFu),
		static_cast<int>(rgb & 0xFFu));
}

std::uint32_t nextPaletteColor(std::uint32_t seed)
{
	static const std::uint32_t kPalette[] = {
		0x2AD1C9, 0xF59E0B, 0xE2703A, 0x60A5FA,
		0xA78BFA, 0x34D399, 0xF472B6, 0xFB7185
	};
	return kPalette[seed % (sizeof(kPalette) / sizeof(kPalette[0]))];
}

} // namespace

// ============================================================================
// PlaylistCanvas
// ============================================================================

PlaylistCanvas::PlaylistCanvas(studio::PatternManager* patterns, studio::FlexibleRouting* routing, QWidget* parent)
	: QWidget(parent)
	, m_patterns(patterns)
	, m_routing(routing)
{
	setMinimumSize(620, 360);
	setMouseTracking(true);
}

void PlaylistCanvas::setTool(studio::PlaylistTool tool)
{
	m_tool = tool;
	update();
}

void PlaylistCanvas::setSnapMode(studio::PlaylistSnapMode snap)
{
	m_snap = snap;
	update();
}

void PlaylistCanvas::setPixelsPerBar(double px)
{
	m_pixelsPerBar = std::max(40.0, std::min(320.0, px));
	update();
}

void PlaylistCanvas::selectClips(const std::vector<std::uint32_t>& clipIds)
{
	m_selectedClips = clipIds;
	emit clipSelectionChanged();
	update();
}

double PlaylistCanvas::trackTopY(std::size_t trackIndex) const
{
	double y = kTimelineH;
	if (!m_patterns) { return y; }
	const auto& tracks = m_patterns->tracks();
	for (std::size_t i = 0; i < trackIndex && i < tracks.size(); ++i)
	{
		y += tracks[i].collapsed ? 24.0 : static_cast<double>(tracks[i].heightPx);
	}
	return y;
}

std::uint32_t PlaylistCanvas::hitTestClip(const QPointF& pos, std::uint32_t* outTrackId, bool* outHeaderMenu) const
{
	if (!m_patterns || pos.x() < kTrackHeaderW || pos.y() < kTimelineH)
	{
		return 0;
	}
	const auto& tracks = m_patterns->tracks();
	for (std::size_t ti = 0; ti < tracks.size(); ++ti)
	{
		const double y0 = trackTopY(ti);
		const double h = tracks[ti].collapsed ? 24.0 : static_cast<double>(tracks[ti].heightPx);
		if (pos.y() < y0 || pos.y() > y0 + h) { continue; }
		if (outTrackId) { *outTrackId = tracks[ti].trackId; }
		for (const auto& c : m_patterns->clips())
		{
			if (c.trackId != tracks[ti].trackId) { continue; }
			const double x0 = kTrackHeaderW + c.startBar * m_pixelsPerBar;
			const double w = std::max(18.0, c.lengthBars * m_pixelsPerBar);
			QRectF r(x0, y0 + 2.0, w, h - 4.0);
			if (r.contains(pos))
			{
				if (outHeaderMenu)
				{
					*outHeaderMenu = (pos.x() <= x0 + 16.0 && pos.y() <= y0 + 2.0 + kClipHeaderH);
				}
				return c.clipId;
			}
		}
		return 0;
	}
	return 0;
}

void PlaylistCanvas::paintEvent(QPaintEvent* /*event*/)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);

	// Matte obsidian/graphite background
	p.fillRect(rect(), QColor("#14161A"));

	// Top bar ruler
	p.fillRect(QRectF(0, 0, width(), kTimelineH), QColor("#1E2229"));
	p.setPen(QColor("#333A46"));
	p.drawLine(QPointF(0, kTimelineH), QPointF(width(), kTimelineH));

	const int maxBars = static_cast<int>(std::ceil((width() - kTrackHeaderW) / m_pixelsPerBar)) + 1;
	QFont f = p.font();
	f.setPixelSize(10);
	p.setFont(f);

	for (int bar = 0; bar <= maxBars; ++bar)
	{
		const double x = kTrackHeaderW + bar * m_pixelsPerBar;
		p.setPen(QColor("#282F3A"));
		p.drawLine(QPointF(x, kTimelineH), QPointF(x, height()));
		p.setPen(QColor("#9CA3AF"));
		p.drawText(QRectF(x + 4, 2, 32, kTimelineH - 4), Qt::AlignLeft | Qt::AlignVCenter,
			QString::number(bar + 1));
	}

	if (!m_patterns) { return; }

	// Tracks (free-placement + Reaper-style folder indent)
	const auto& tracks = m_patterns->tracks();
	for (std::size_t ti = 0; ti < tracks.size(); ++ti)
	{
		const auto& tr = tracks[ti];
		const double y0 = trackTopY(ti);
		const double h = tr.collapsed ? 24.0 : static_cast<double>(tr.heightPx);
		const int indent = tr.folderDepth * 12;

		// Row alternating background
		p.fillRect(QRectF(kTrackHeaderW, y0, width() - kTrackHeaderW, h),
			(ti % 2 == 0) ? QColor("#181B21") : QColor("#15181D"));
		p.setPen(QColor("#252B36"));
		p.drawLine(QPointF(0, y0 + h), QPointF(width(), y0 + h));

		// Track header
		p.fillRect(QRectF(0, y0, kTrackHeaderW, h), QColor("#1E2229"));
		p.fillRect(QRectF(static_cast<double>(indent), y0 + 1.0, 5.0, h - 2.0), rgbToColor(tr.colorRgb));

		// Lock indicator
		if (tr.locked)
		{
			p.setPen(QColor("#F59E0B"));
			p.drawText(QRectF(kTrackHeaderW - 44, y0, 18, h), Qt::AlignCenter, "L");
		}

		// Green Mute LED (amber when solo)
		QColor ledCol = tr.solo ? QColor("#F59E0B") : (tr.muted ? QColor("#374151") : QColor("#22C55E"));
		p.setBrush(ledCol);
		p.setPen(QPen(QColor("#111318"), 1.0));
		p.drawEllipse(QPointF(kTrackHeaderW - 16.0, y0 + h * 0.5), 5.0, 5.0);

		// 1-to-1 Mixer channel badge & sub-lane indicator
		bool isSubLane = false;
		std::uint32_t mxId = tr.trackId;
		if (m_routing)
		{
			if (const auto* rt = m_routing->findTrack(tr.trackId))
			{
				isSubLane = rt->isSubTrack;
				mxId = rt->mixerChannelId;
			}
		}
		const double subIndent = isSubLane ? 14.0 : 0.0;
		if (isSubLane)
		{
			p.setPen(QColor("#38BDF8"));
			p.drawText(QRectF(8.0 + indent, y0, 12.0, h), Qt::AlignCenter, "L");
		}
		p.setPen(tr.muted ? QColor("#6B7280") : QColor("#E5E7EB"));
		p.drawText(QRectF(10.0 + indent + subIndent, y0, kTrackHeaderW - 88.0 - indent - subIndent, h),
			Qt::AlignLeft | Qt::AlignVCenter, QString::fromStdString(tr.name));
		p.setPen(QColor("#64748B"));
		p.drawText(QRectF(kTrackHeaderW - 80.0, y0, 32.0, h),
			Qt::AlignRight | Qt::AlignVCenter, QString("M%1").arg(mxId));

		// Clips on this track
		for (const auto& c : m_patterns->clips())
		{
			if (c.trackId != tr.trackId) { continue; }
			const auto* pat = m_patterns->findPattern(c.patternId);
			if (!pat) { continue; }

			const double x0 = kTrackHeaderW + c.startBar * m_pixelsPerBar;
			const double w = std::max(18.0, c.lengthBars * m_pixelsPerBar);
			QRectF clipRect(x0, y0 + 2.0, w, h - 4.0);
			const QColor baseCol = (c.colorRgb != 0) ? rgbToColor(c.colorRgb) : rgbToColor(pat->colorRgb);
			const bool isSel = (std::find(m_selectedClips.begin(), m_selectedClips.end(), c.clipId) != m_selectedClips.end());

			// Rounded clip body (translucent dark-tinted)
			QPainterPath clipPath;
			clipPath.addRoundedRect(clipRect, 4.0, 4.0);
			QColor bodyCol = baseCol.darker(260);
			bodyCol.setAlpha(c.muted ? 90 : 185);
			p.setBrush(bodyCol);
			p.setPen(QPen(isSel ? QColor("#FDE68A") : baseCol.darker(120), isSel ? 1.8 : 1.0));
			p.drawPath(clipPath);

			// Solid colored top title bar strip
			p.save();
			p.setClipPath(clipPath);
			QRectF hdrRect(x0, y0 + 2.0, w, kClipHeaderH);
			QColor hdrCol = baseCol;
			hdrCol.setAlpha(c.muted ? 110 : 230);
			p.fillRect(hdrRect, hdrCol);

			// Clip menu icon (top-left chevron/dot)
			p.setPen(QColor("#0F172A"));
			p.drawText(QRectF(x0 + 3, y0 + 2, 10, kClipHeaderH), Qt::AlignCenter, "v");

			// Title text
			p.setPen(QColor("#0F172A"));
			p.drawText(QRectF(x0 + 14, y0 + 2, std::max(4.0, w - 16), kClipHeaderH),
				Qt::AlignLeft | Qt::AlignVCenter, QString::fromStdString(pat->name));

			// Miniature preview inside body
			const double by0 = y0 + 2.0 + kClipHeaderH + 2.0;
			const double bh = std::max(4.0, h - 8.0 - kClipHeaderH);
			if (pat->category == studio::PatternCategory::Pattern)
			{
				// Miniature MIDI / step bars
				p.setBrush(baseCol.lighter(135));
				p.setPen(Qt::NoPen);
				const std::size_t nSteps = std::max<std::uint32_t>(1, pat->stepCount);
				for (std::size_t li = 0; li < pat->lanes.size(); ++li)
				{
					const double ly = by0 + (static_cast<double>(li) / std::max<std::size_t>(1, pat->lanes.size())) * bh;
					for (std::size_t si = 0; si < pat->lanes[li].steps.size(); ++si)
					{
						if (!pat->lanes[li].steps[si].active) { continue; }
						const double sx = x0 + (static_cast<double>(si) / static_cast<double>(nSteps)) * w;
						p.drawRect(QRectF(sx, ly, std::max(2.0, w / static_cast<double>(nSteps) - 1.0), 3.0));
					}
				}
			}
			else if (pat->category == studio::PatternCategory::Audio)
			{
				// Miniature audio waveform silhouette
				p.setPen(QPen(baseCol.lighter(140), 1.0));
				const double cy = by0 + bh * 0.5;
				for (int i = 0; i < static_cast<int>(w); i += 3)
				{
					const double env = std::abs(std::sin(static_cast<double>(i) * 0.17 + static_cast<double>(c.clipId)));
					p.drawLine(QPointF(x0 + i, cy - env * bh * 0.42), QPointF(x0 + i, cy + env * bh * 0.42));
				}
			}
			else
			{
				// Miniature automation curve
				QPainterPath ap;
				ap.moveTo(x0, by0 + bh * 0.8);
				ap.cubicTo(x0 + w * 0.3, by0 + bh * 0.15, x0 + w * 0.7, by0 + bh * 0.85, x0 + w, by0 + bh * 0.2);
				p.setPen(QPen(baseCol.lighter(145), 1.5));
				p.setBrush(Qt::NoBrush);
				p.drawPath(ap);
			}
			p.restore();
		}
	}
}

void PlaylistCanvas::mousePressEvent(QMouseEvent* event)
{
	if (!m_patterns) { return; }
	const QPointF pos = event->position();

	// Track header LED / Mute / Solo click
	if (pos.x() < kTrackHeaderW && pos.y() >= kTimelineH)
	{
		const auto& tracks = m_patterns->tracks();
		for (std::size_t ti = 0; ti < tracks.size(); ++ti)
		{
			const double y0 = trackTopY(ti);
			const double h = tracks[ti].collapsed ? 24.0 : static_cast<double>(tracks[ti].heightPx);
			if (pos.y() >= y0 && pos.y() <= y0 + h)
			{
				if (event->button() == Qt::RightButton && pos.x() >= kTrackHeaderW - 28.0)
				{
					m_patterns->setTrackSolo(tracks[ti].trackId, !tracks[ti].solo);
				}
				else if (event->button() == Qt::LeftButton && pos.x() >= kTrackHeaderW - 28.0)
				{
					m_patterns->setTrackMuted(tracks[ti].trackId, !tracks[ti].muted);
				}
				else if (event->button() == Qt::RightButton)
				{
					showTrackMenu(tracks[ti].trackId, event->globalPosition().toPoint());
				}
				update();
				return;
			}
		}
		return;
	}

	if (event->button() != Qt::LeftButton) { return; }

	std::uint32_t trackId = 0;
	bool headerMenu = false;
	const std::uint32_t hitClip = hitTestClip(pos, &trackId, &headerMenu);

	if (hitClip != 0 && headerMenu)
	{
		showClipMenu(hitClip, event->globalPosition().toPoint());
		return;
	}

	if (m_tool == studio::PlaylistTool::Delete && hitClip != 0)
	{
		m_patterns->removeClip(hitClip);
		emit patternsModified();
		update();
		return;
	}
	if (m_tool == studio::PlaylistTool::Mute && hitClip != 0)
	{
		if (auto* c = m_patterns->findClip(hitClip))
		{
			m_patterns->setClipMuted(hitClip, !c->muted);
		}
		update();
		return;
	}
	if (m_tool == studio::PlaylistTool::Slice && hitClip != 0)
	{
		const double splitBar = studio::PatternManager::snapBar((pos.x() - kTrackHeaderW) / m_pixelsPerBar, m_snap);
		m_patterns->sliceClip(hitClip, splitBar);
		emit patternsModified();
		update();
		return;
	}
	if (m_tool == studio::PlaylistTool::Zoom)
	{
		setPixelsPerBar(m_pixelsPerBar * 1.25);
		return;
	}

	if (hitClip != 0)
	{
		selectClips({hitClip});
		return;
	}

	// Draw / Paint active pattern onto free-placement track
	if ((m_tool == studio::PlaylistTool::Draw || m_tool == studio::PlaylistTool::Paint) && pos.x() >= kTrackHeaderW && pos.y() >= kTimelineH)
	{
		const auto& tracks = m_patterns->tracks();
		for (std::size_t ti = 0; ti < tracks.size(); ++ti)
		{
			const double y0 = trackTopY(ti);
			const double h = tracks[ti].collapsed ? 24.0 : static_cast<double>(tracks[ti].heightPx);
			if (pos.y() >= y0 && pos.y() <= y0 + h && !tracks[ti].locked)
			{
				const double startBar = studio::PatternManager::snapBar((pos.x() - kTrackHeaderW) / m_pixelsPerBar, m_snap);
				const std::uint32_t newClip = m_patterns->addClip(m_patterns->activePatternId(), tracks[ti].trackId, startBar, 1.0);
				if (newClip != 0)
				{
					selectClips({newClip});
					emit patternsModified();
				}
				update();
				return;
			}
		}
	}
}

void PlaylistCanvas::contextMenuEvent(QContextMenuEvent* event)
{
	std::uint32_t trackId = 0;
	const std::uint32_t hitClip = hitTestClip(event->pos(), &trackId, nullptr);
	if (hitClip != 0)
	{
		showClipMenu(hitClip, event->globalPos());
	}
	else if (trackId != 0)
	{
		showTrackMenu(trackId, event->globalPos());
	}
}

void PlaylistCanvas::showClipMenu(std::uint32_t clipId, const QPoint& globalPos)
{
	if (!m_patterns) { return; }
	QMenu menu(this);
	QAction* aUnique = menu.addAction("Make Unique");
	QAction* aChop = menu.addAction("Chop (Slice 1/2)");
	QAction* aPitchUp = menu.addAction("Pitch +1 st");
	QAction* aPitchDn = menu.addAction("Pitch -1 st");
	QAction* aColor = menu.addAction("Random Color");
	QAction* aDel = menu.addAction("Delete Clip");

	QAction* chosen = menu.exec(globalPos);
	if (!chosen) { return; }
	if (chosen == aUnique)
	{
		m_patterns->makeUniqueClip(clipId);
		emit patternsModified();
	}
	else if (chosen == aChop)
	{
		if (auto* c = m_patterns->findClip(clipId))
		{
			m_patterns->sliceClip(clipId, c->startBar + c->lengthBars * 0.5);
		}
		emit patternsModified();
	}
	else if (chosen == aPitchUp)
	{
		if (auto* c = m_patterns->findClip(clipId))
		{
			m_patterns->setClipPitch(clipId, c->pitchSemi + 1);
		}
	}
	else if (chosen == aPitchDn)
	{
		if (auto* c = m_patterns->findClip(clipId))
		{
			m_patterns->setClipPitch(clipId, c->pitchSemi - 1);
		}
	}
	else if (chosen == aColor)
	{
		m_patterns->setClipColor(clipId, nextPaletteColor(clipId + 3));
	}
	else if (chosen == aDel)
	{
		m_patterns->removeClip(clipId);
		emit patternsModified();
	}
	update();
}

void PlaylistCanvas::showTrackMenu(std::uint32_t trackId, const QPoint& globalPos)
{
	if (!m_patterns) { return; }
	auto* tr = m_patterns->findTrack(trackId);
	if (!tr) { return; }

	studio::UniversalTrack* rt = m_routing ? m_routing->findTrack(trackId) : nullptr;
	const bool isSub = (rt && rt->isSubTrack);
	const bool lanesCollapsed = (rt && rt->lanesCollapsed);
	const std::uint32_t mxChannelId = rt ? rt->mixerChannelId : trackId;

	QMenu menu(this);
	QAction* aAddLane = menu.addAction("Add Track (Same Mixer Channel)");
	QAction* aRemoveLane = isSub ? menu.addAction("Remove Sub-Track") : nullptr;
	QAction* aCollapseLanes = (!isSub && m_routing)
		? menu.addAction(lanesCollapsed ? "Expand Lanes" : "Collapse Lanes")
		: nullptr;
	QAction* aOpenFx = menu.addAction("FX Chain...");
	menu.addSeparator();
	QAction* aRename = menu.addAction(isSub ? "Rename Lane" : "Rename Track");
	QAction* aLock = menu.addAction(tr->locked ? "Unlock Track" : "Lock Track");
	QAction* aCollapse = menu.addAction(tr->collapsed ? "Expand Track" : "Collapse Track");
	QAction* aIndentIn = menu.addAction("Indent Folder (+)");
	QAction* aIndentOut = menu.addAction("Unindent Folder (-)");
	QAction* aColor = menu.addAction("Cycle Track Color");

	QAction* chosen = menu.exec(globalPos);
	if (!chosen) { return; }
	if (chosen == aAddLane)
	{
		std::string laneName = tr->name + " Lane";
		if (m_routing)
		{
			const std::uint32_t subId = m_routing->addSubTrack(mxChannelId);
			if (const auto* sub = m_routing->findTrack(subId))
			{
				laneName = sub->name;
			}
		}
		const std::uint32_t patTrackId = m_patterns->addTrack(laneName, tr->colorRgb);
		m_patterns->setTrackFolderDepth(patTrackId, tr->folderDepth + 1);
		emit patternsModified();
	}
	else if (aRemoveLane && chosen == aRemoveLane)
	{
		if (m_routing)
		{
			m_routing->removeSubTrack(trackId);
		}
		emit patternsModified();
	}
	else if (aCollapseLanes && chosen == aCollapseLanes)
	{
		if (m_routing)
		{
			m_routing->setLanesCollapsed(trackId, !lanesCollapsed);
		}
	}
	else if (chosen == aOpenFx)
	{
		emit fxRequested(mxChannelId);
	}
	else if (chosen == aRename)
	{
		bool ok = false;
		const QString name = QInputDialog::getText(this, isSub ? "Rename Lane" : "Rename Track",
			"Name:", QLineEdit::Normal, QString::fromStdString(tr->name), &ok);
		if (ok && !name.isEmpty())
		{
			m_patterns->renameTrack(trackId, name.toStdString());
			if (m_routing)
			{
				if (isSub) { m_routing->renameSubTrack(trackId, name.toStdString()); }
				else { m_routing->renameTrack(trackId, name.toStdString()); }
			}
		}
	}
	else if (chosen == aLock) { m_patterns->setTrackLocked(trackId, !tr->locked); }
	else if (chosen == aCollapse) { m_patterns->setTrackCollapsed(trackId, !tr->collapsed); }
	else if (chosen == aIndentIn) { m_patterns->setTrackFolderDepth(trackId, tr->folderDepth + 1); }
	else if (chosen == aIndentOut) { m_patterns->setTrackFolderDepth(trackId, tr->folderDepth - 1); }
	else if (chosen == aColor)
	{
		const std::uint32_t newCol = nextPaletteColor(trackId + static_cast<std::uint32_t>(tr->colorRgb));
		m_patterns->setTrackColor(trackId, newCol);
		if (m_routing) { m_routing->setTrackColor(trackId, newCol); }
	}
	update();
}

// ============================================================================
// PlaylistWidget
// ============================================================================

PlaylistWidget::PlaylistWidget(studio::PatternManager* patterns,
	studio::FlexibleRouting* routing,
	QWidget* parent)
	: QWidget(parent)
	, m_patterns(patterns)
	, m_routing(routing)
{
	setWindowTitle("Playlist & Pattern Picker");
	resize(1080, 620);

	auto* root = new QVBoxLayout(this);
	root->setContentsMargins(6, 6, 6, 6);
	root->setSpacing(4);

	// === FL-Style Top Toolbar ===
	auto* toolbar = new QFrame(this);
	toolbar->setObjectName("plToolbar");
	auto* tb = new QHBoxLayout(toolbar);
	tb->setContentsMargins(6, 4, 6, 4);
	tb->setSpacing(4);

	m_patBtn = new QPushButton("PAT");
	m_songBtn = new QPushButton("SONG");
	m_patBtn->setCheckable(true);
	m_songBtn->setCheckable(true);
	m_songBtn->setChecked(true);
	connect(m_patBtn, &QPushButton::clicked, this, [this]() { onPatSongToggle(false); });
	connect(m_songBtn, &QPushButton::clicked, this, [this]() { onPatSongToggle(true); });
	tb->addWidget(m_patBtn);
	tb->addWidget(m_songBtn);

	m_patternCombo = new QComboBox();
	m_patternCombo->setMinimumWidth(120);
	connect(m_patternCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PlaylistWidget::onPatternComboChanged);
	tb->addWidget(m_patternCombo);

	auto* addPatTop = new QPushButton("+");
	addPatTop->setMaximumWidth(28);
	connect(addPatTop, &QPushButton::clicked, this, &PlaylistWidget::onAddPattern);
	tb->addWidget(addPatTop);

	// Tool buttons: P, B, D, T, S, C, E, Z, Y
	const char* toolCodes[9] = {"P", "B", "D", "T", "S", "C", "E", "Z", "Y"};
	const char* toolTips[9] = {
		"Draw (P)", "Paint (B)", "Delete (D)", "Mute (T)",
		"Slip (S)", "Slice (C)", "Select (E)", "Zoom (Z)", "Playback (Y)"
	};
	for (int i = 0; i < 9; ++i)
	{
		auto* btn = new QPushButton(toolCodes[i]);
		btn->setToolTip(toolTips[i]);
		btn->setMaximumWidth(28);
		connect(btn, &QPushButton::clicked, this, [this, i]() { onToolClicked(i); });
		tb->addWidget(btn);
	}

	m_snapCombo = new QComboBox();
	m_snapCombo->addItems({"Line", "Cell", "None", "Bar", "1/4 Beat", "1/8 Beat", "1/16 Step", "Step"});
	connect(m_snapCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PlaylistWidget::onSnapChanged);
	tb->addWidget(new QLabel("Snap:"));
	tb->addWidget(m_snapCombo);
	tb->addStretch(1);

	root->addWidget(toolbar);

	// === Splitter: Left Picker Panel + Main Playlist Canvas ===
	auto* splitter = new QSplitter(Qt::Horizontal, this);

	auto* pickerFrame = new QFrame();
	pickerFrame->setObjectName("plPicker");
	pickerFrame->setMinimumWidth(200);
	pickerFrame->setMaximumWidth(280);
	auto* pfLay = new QVBoxLayout(pickerFrame);
	pfLay->setContentsMargins(4, 4, 4, 4);
	pfLay->setSpacing(4);

	auto* catRow = new QHBoxLayout();
	m_catPatternsBtn = new QPushButton("Patterns");
	m_catAudioBtn = new QPushButton("Audio");
	m_catAutoBtn = new QPushButton("Auto");
	for (auto* b : {m_catPatternsBtn, m_catAudioBtn, m_catAutoBtn})
	{
		b->setCheckable(true);
		catRow->addWidget(b);
	}
	m_catPatternsBtn->setChecked(true);
	connect(m_catPatternsBtn, &QPushButton::clicked, this, [this]() { onCategoryChanged(0); });
	connect(m_catAudioBtn, &QPushButton::clicked, this, [this]() { onCategoryChanged(1); });
	connect(m_catAutoBtn, &QPushButton::clicked, this, [this]() { onCategoryChanged(2); });
	pfLay->addLayout(catRow);

	auto* searchRow = new QHBoxLayout();
	m_searchEdit = new QLineEdit();
	m_searchEdit->setPlaceholderText("Filter clips...");
	connect(m_searchEdit, &QLineEdit::textChanged, this, &PlaylistWidget::refreshPicker);
	auto* addPickerBtn = new QPushButton("+");
	addPickerBtn->setMaximumWidth(26);
	connect(addPickerBtn, &QPushButton::clicked, this, &PlaylistWidget::onAddPattern);
	searchRow->addWidget(m_searchEdit, 1);
	searchRow->addWidget(addPickerBtn);
	pfLay->addLayout(searchRow);

	m_pickerList = new QListWidget();
	m_pickerList->setSelectionMode(QAbstractItemView::ExtendedSelection);
	m_pickerList->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(m_pickerList, &QListWidget::customContextMenuRequested, this, &PlaylistWidget::onPickerContextMenu);
	pfLay->addWidget(m_pickerList, 1);

	splitter->addWidget(pickerFrame);

	m_canvas = new PlaylistCanvas(m_patterns, m_routing, this);
	connect(m_canvas, &PlaylistCanvas::fxRequested, this, &PlaylistWidget::fxRequested);
	connect(m_canvas, &PlaylistCanvas::patternsModified, this, &PlaylistWidget::refreshPicker);
	connect(m_canvas, &PlaylistCanvas::patternsModified, this, &PlaylistWidget::refreshPatternCombo);
	splitter->addWidget(m_canvas);
	splitter->setStretchFactor(1, 1);

	root->addWidget(splitter, 1);

	applyTheme();
	refreshPatternCombo();
	refreshPicker();
}

void PlaylistWidget::applyTheme()
{
	setStyleSheet(
		"QWidget { background: #14161A; color: #E5E7EB; font-size: 11px; }"
		"QFrame#plToolbar, QFrame#plPicker { background: #1E2229; border: 1px solid #333A46; border-radius: 3px; }"
		"QPushButton { background: #282E38; border: 1px solid #3F4756; border-radius: 3px; padding: 3px 6px; color: #E5E7EB; }"
		"QPushButton:checked { background: #2AD1C9; border-color: #2AD1C9; color: #0E1318; font-weight: bold; }"
		"QComboBox, QLineEdit, QListWidget { background: #15181D; border: 1px solid #3F4756; border-radius: 2px; color: #E5E7EB; }"
	);
}

void PlaylistWidget::refreshPicker()
{
	if (!m_patterns) { return; }
	m_pickerList->clear();
	const std::string query = m_searchEdit->text().toStdString();
	for (const auto& p : m_patterns->filteredPatterns(m_activeCategory, query))
	{
		const bool used = m_patterns->isPatternUsedInPlaylist(p.id);
		auto* item = new QListWidgetItem(QString::fromStdString(p.name));
		item->setData(Qt::UserRole, static_cast<unsigned int>(p.id));
		QColor col = rgbToColor(p.colorRgb);
		if (!used)
		{
			col.setAlpha(135);
			item->setForeground(QColor("#6B7280")); // Unused-clip dimming
		}
		else
		{
			item->setForeground(col.lighter(135));
		}
		m_pickerList->addItem(item);
	}
}

void PlaylistWidget::refreshPatternCombo()
{
	if (!m_patterns) { return; }
	m_patternCombo->blockSignals(true);
	m_patternCombo->clear();
	int activeIdx = 0;
	const auto ordered = m_patterns->orderedPatterns();
	for (std::size_t i = 0; i < ordered.size(); ++i)
	{
		m_patternCombo->addItem(QString::fromStdString(ordered[i].name), static_cast<unsigned int>(ordered[i].id));
		if (ordered[i].id == m_patterns->activePatternId())
		{
			activeIdx = static_cast<int>(i);
		}
	}
	m_patternCombo->setCurrentIndex(activeIdx);
	m_patternCombo->blockSignals(false);
}

void PlaylistWidget::onCategoryChanged(int catIndex)
{
	m_activeCategory = static_cast<studio::PatternCategory>(catIndex);
	m_catPatternsBtn->setChecked(catIndex == 0);
	m_catAudioBtn->setChecked(catIndex == 1);
	m_catAutoBtn->setChecked(catIndex == 2);
	refreshPicker();
}

void PlaylistWidget::onAddPattern()
{
	if (!m_patterns) { return; }
	const std::uint32_t col = nextPaletteColor(static_cast<std::uint32_t>(m_patterns->patternCount()));
	const std::uint32_t id = m_patterns->createPatternWithCategory("", m_activeCategory, 16, col);
	m_patterns->setActivePattern(id);
	emit activePatternChanged(id);
	refreshPatternCombo();
	refreshPicker();
}

void PlaylistWidget::onClonePattern()
{
	if (!m_patterns) { return; }
	const std::uint32_t id = m_patterns->clonePattern(m_patterns->activePatternId());
	if (id != 0)
	{
		m_patterns->setActivePattern(id);
		refreshPatternCombo();
		refreshPicker();
	}
}

void PlaylistWidget::onPickerContextMenu(const QPoint& pos)
{
	if (!m_patterns) { return; }
	QListWidgetItem* item = m_pickerList->itemAt(pos);
	if (!item) { return; }
	const std::uint32_t pid = item->data(Qt::UserRole).toUInt();

	QMenu menu(this);
	QAction* aRename = menu.addAction("Rename");
	QAction* aColor = menu.addAction("Random Color");
	QAction* aClone = menu.addAction("Clone");
	QAction* aSplit = menu.addAction("Split by Channel");
	QAction* aSelect = menu.addAction("Select in Playlist");
	QAction* aDelete = menu.addAction("Delete");

	QAction* chosen = menu.exec(m_pickerList->mapToGlobal(pos));
	if (!chosen) { return; }

	if (chosen == aRename)
	{
		bool ok = false;
		const QString name = QInputDialog::getText(this, "Rename", "Name:", QLineEdit::Normal, item->text(), &ok);
		if (ok && !name.isEmpty())
		{
			m_patterns->renamePattern(pid, name.toStdString());
		}
	}
	else if (chosen == aColor)
	{
		m_patterns->setPatternColor(pid, nextPaletteColor(pid + 5));
	}
	else if (chosen == aClone)
	{
		m_patterns->clonePattern(pid);
	}
	else if (chosen == aSplit)
	{
		m_patterns->splitByChannel(pid);
	}
	else if (chosen == aSelect)
	{
		m_canvas->selectClips(m_patterns->clipsUsingPattern(pid));
	}
	else if (chosen == aDelete)
	{
		m_patterns->deletePattern(pid);
	}
	refreshPatternCombo();
	refreshPicker();
	m_canvas->update();
}

void PlaylistWidget::onToolClicked(int toolIndex)
{
	m_canvas->setTool(static_cast<studio::PlaylistTool>(toolIndex));
}

void PlaylistWidget::onSnapChanged(int snapIndex)
{
	m_canvas->setSnapMode(static_cast<studio::PlaylistSnapMode>(snapIndex));
}

void PlaylistWidget::onPatSongToggle(bool songMode)
{
	m_songMode = songMode;
	m_patBtn->setChecked(!songMode);
	m_songBtn->setChecked(songMode);
	emit transportModeChanged(songMode);
}

void PlaylistWidget::onPatternComboChanged(int idx)
{
	if (!m_patterns || idx < 0) { return; }
	const std::uint32_t pid = m_patternCombo->itemData(idx).toUInt();
	m_patterns->setActivePattern(pid);
	emit activePatternChanged(pid);
}

} // namespace lmms::gui

void PlaylistWidget::showMixerChannelContextMenu(std::uint32_t channelId, const QPoint& globalPos)
{
	if (!m_routing) { return; }
	const std::uint32_t primaryId = m_routing->primaryTrackForChannel(channelId);
	if (primaryId == 0) { return; }
	if (m_canvas)
	{
		m_canvas->showTrackMenu(primaryId, globalPos);
	}
}

void PlaylistWidget::toggleAutomationLanesView(std::uint32_t trackId)
{
	if (trackId != 0)
	{
		m_activeTrackId = trackId;
	}
	else if (m_activeTrackId == 0 && m_patterns && !m_patterns->tracks().empty())
	{
		m_activeTrackId = m_patterns->tracks().front().trackId;
	}
	m_automationLanesViewOpen = !m_automationLanesViewOpen;
	if (m_automation && m_activeTrackId != 0)
	{
		for (std::uint32_t lid : m_automation->lanesForTrack(m_activeTrackId))
		{
			m_automation->setLaneVisible(lid, m_automationLanesViewOpen);
		}
	}
	if (m_canvas) { m_canvas->update(); }
}

void PlaylistWidget::showAutomationCommandMenu(const QPoint& globalPos)
{
	if (!m_automation || m_activeTrackId == 0) { return; }
	const auto selected = m_automation->selectedLanesForTrack(m_activeTrackId);
	const std::uint32_t primaryLane = !selected.empty()
		? selected.front()
		: (m_automation->lanesForTrack(m_activeTrackId).empty()
			? 0
			: m_automation->lanesForTrack(m_activeTrackId).front());

	QMenu menu(this);
	menu.setStyleSheet(
		"QMenu { background-color: #1E2229; color: #E5E7EB; border: 1px solid #333A46; }"
		"QMenu::item:selected { background-color: #0E7490; color: #FFFFFF; }");

	QMenu* mergeMenu = menu.addMenu("Merge");
	QAction* aMergeLatest = mergeMenu->addAction("Replace Latest");
	QAction* aMergeAvg = mergeMenu->addAction("Average");
	QAction* aMergeSum = mergeMenu->addAction("Sum (Clamp)");
	QAction* aMergeMax = mergeMenu->addAction("Max");
	QAction* aMergeMin = mergeMenu->addAction("Min");
	mergeMenu->setEnabled(selected.size() >= 2);

	QAction* aSplit = menu.addAction("Split at Playhead");
	QAction* aThin = menu.addAction("Thin / Simplify Points");
	QAction* aQuant = menu.addAction("Quantize Points (1/16)");
	QAction* aInvert = menu.addAction("Invert Curve");
	QAction* aReverse = menu.addAction("Reverse Curve");
	QAction* aScale = menu.addAction("Scale / Remap Range...");
	QAction* aSmooth = menu.addAction("Smooth / Flatten Tension");
	QAction* aConvert = menu.addAction("Convert to FL Automation Clip");
	menu.addSeparator();
	QAction* aDup = menu.addAction("Duplicate Lane");
	QAction* aMute = menu.addAction("Mute / Bypass Lane");
	QAction* aClear = menu.addAction("Clear Points");
	QAction* aDelete = menu.addAction("Delete Lane");
	QAction* aRename = menu.addAction("Rename Lane...");
	QAction* aClean = menu.addAction("Clean Empty Lanes");

	QAction* chosen = menu.exec(globalPos);
	if (!chosen) { return; }

	auto runMerge = [&](studio::AutomationMergeMode mode) {
		std::string err;
		if (m_automation->mergeInlineLanes(selected, mode, &err) == 0 && !err.empty())
		{
			QMessageBox::warning(this, "Merge Lanes", QString::fromStdString(err));
		}
	};

	if (chosen == aMergeLatest) { runMerge(studio::AutomationMergeMode::ReplaceLatest); }
	else if (chosen == aMergeAvg) { runMerge(studio::AutomationMergeMode::Average); }
	else if (chosen == aMergeSum) { runMerge(studio::AutomationMergeMode::SumClamp); }
	else if (chosen == aMergeMax) { runMerge(studio::AutomationMergeMode::Max); }
	else if (chosen == aMergeMin) { runMerge(studio::AutomationMergeMode::Min); }
	else if (chosen == aSplit && primaryLane != 0)
	{
		bool ok = false;
		const double bar = QInputDialog::getDouble(this, "Split at Playhead", "Bar:", 1.0, 0.0, 999.0, 2, &ok);
		if (ok) { m_automation->splitInlineLaneAtPlayhead(primaryLane, bar); }
	}
	else if (chosen == aThin && primaryLane != 0) { m_automation->thinInlineLane(primaryLane, 0.01); }
	else if (chosen == aQuant && primaryLane != 0) { m_automation->quantizeInlineLane(primaryLane, 0.0625); }
	else if (chosen == aInvert && primaryLane != 0) { m_automation->invertInlineLane(primaryLane); }
	else if (chosen == aReverse && primaryLane != 0) { m_automation->reverseInlineLane(primaryLane); }
	else if (chosen == aScale && primaryLane != 0)
	{
		bool ok1 = false, ok2 = false;
		const double lo = QInputDialog::getDouble(this, "Scale / Remap Range", "Min (0..1):", 0.0, 0.0, 1.0, 2, &ok1);
		const double hi = ok1 ? QInputDialog::getDouble(this, "Scale / Remap Range", "Max (0..1):", 1.0, 0.0, 1.0, 2, &ok2) : 1.0;
		if (ok1 && ok2) { m_automation->scaleRemapInlineLane(primaryLane, lo, hi); }
	}
	else if (chosen == aSmooth && primaryLane != 0) { m_automation->smoothInlineLane(primaryLane, 0.5); }
	else if (chosen == aConvert && primaryLane != 0)
	{
		m_automation->convertInlineLaneToAutomationClip(primaryLane, m_patterns);
		refreshPicker();
	}
	else if (chosen == aDup && primaryLane != 0) { m_automation->duplicateInlineLane(primaryLane); }
	else if (chosen == aMute && primaryLane != 0)
	{
		if (const auto* l = m_automation->findInlineLane(primaryLane))
		{
			m_automation->setLaneMuted(primaryLane, !l->muted);
		}
	}
	else if (chosen == aClear && primaryLane != 0) { m_automation->clearInlineLanePoints(primaryLane); }
	else if (chosen == aDelete && primaryLane != 0) { m_automation->deleteInlineLane(primaryLane); }
	else if (chosen == aRename && primaryLane != 0)
	{
		if (const auto* l = m_automation->findInlineLane(primaryLane))
		{
			bool ok = false;
			const QString n = QInputDialog::getText(this, "Rename Lane", "Lane name:", QLineEdit::Normal,
				QString::fromStdString(l->laneName), &ok);
			if (ok && !n.isEmpty()) { m_automation->renameInlineLane(primaryLane, n.toStdString()); }
		}
	}
	else if (chosen == aClean) { m_automation->cleanEmptyLanes(m_activeTrackId); }

	if (m_canvas) { m_canvas->update(); }
}

void PlaylistWidget::keyPressEvent(QKeyEvent* event)
{
	if (event->key() == Qt::Key_A && event->modifiers() == Qt::AltModifier)
	{
		toggleAutomationLanesView(m_activeTrackId);
		return;
	}
	if (event->key() == Qt::Key_Escape && (event->modifiers() & Qt::ShiftModifier) && m_automationLanesViewOpen)
	{
		showAutomationCommandMenu(mapToGlobal(rect().center()));
		return;
	}
	QWidget::keyPressEvent(event);
}

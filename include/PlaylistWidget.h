/*
 * PlaylistWidget.h - FL Studio-style Playlist & Picker Panel in dark matte obsidian/slate theme
 *
 * Combines free-placement Pattern / Audio / Automation clips with Reaper-style
 * folder grouping indent, lock, mute/solo LED, and collapsible track heights.
 * Clean-room original C++17 / Qt; zero proprietary FL Studio assets/logos/code.
 * Pure ASCII string literals for Windows 10 MSVC compatibility without /utf-8.
 */

#ifndef LMMS_GUI_PLAYLIST_WIDGET_H
#define LMMS_GUI_PLAYLIST_WIDGET_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "FlexibleRouting.h"
#include "HybridAutomation.h"
#include "PatternManager.h"

#include <QWidget>

#include <cstdint>
#include <vector>

class QComboBox;
class QLineEdit;
class QListWidget;
class QPushButton;

namespace lmms::gui
{

class PlaylistCanvas : public QWidget
{
	Q_OBJECT
public:
	explicit PlaylistCanvas(studio::PatternManager* patterns,
		studio::FlexibleRouting* routing = nullptr,
		QWidget* parent = nullptr);

	void setTool(studio::PlaylistTool tool);
	studio::PlaylistTool tool() const { return m_tool; }

	void setSnapMode(studio::PlaylistSnapMode snap);
	studio::PlaylistSnapMode snapMode() const { return m_snap; }

	void setPixelsPerBar(double px);
	double pixelsPerBar() const { return m_pixelsPerBar; }

	void selectClips(const std::vector<std::uint32_t>& clipIds);
	const std::vector<std::uint32_t>& selectedClipIds() const { return m_selectedClips; }

protected:
	void keyPressEvent(QKeyEvent* event) override;

signals:
	void clipSelectionChanged();
	void patternsModified();
	void fxRequested(std::uint32_t mixerChannelId);

protected:
	void paintEvent(QPaintEvent* event) override;
	void mousePressEvent(QMouseEvent* event) override;
	void contextMenuEvent(QContextMenuEvent* event) override;

private:
	double trackTopY(std::size_t trackIndex) const;
	std::uint32_t hitTestClip(const QPointF& pos, std::uint32_t* outTrackId = nullptr, bool* outHeaderMenu = nullptr) const;
	void showClipMenu(std::uint32_t clipId, const QPoint& globalPos);
	public:
	void showTrackMenu(std::uint32_t trackId, const QPoint& globalPos);
private:

	studio::PatternManager* m_patterns = nullptr;
	studio::FlexibleRouting* m_routing = nullptr;
	studio::PlaylistTool m_tool = studio::PlaylistTool::Draw;
	studio::PlaylistSnapMode m_snap = studio::PlaylistSnapMode::Line;
	double m_pixelsPerBar = 110.0;
	std::vector<std::uint32_t> m_selectedClips;
};

class PlaylistWidget : public QWidget
{
	Q_OBJECT
public:
	explicit PlaylistWidget(studio::PatternManager* patterns,
		studio::FlexibleRouting* routing = nullptr,
		QWidget* parent = nullptr);

	bool isSongMode() const { return m_songMode; }
	PlaylistCanvas* canvas() const { return m_canvas; }
	void showMixerChannelContextMenu(std::uint32_t channelId, const QPoint& globalPos);

	void setAutomationEngine(studio::HybridAutomationEngine* automation) { m_automation = automation; }
	void setActiveTrackId(std::uint32_t trackId) { m_activeTrackId = trackId; }
	bool isAutomationLanesViewOpen() const { return m_automationLanesViewOpen; }
	void toggleAutomationLanesView(std::uint32_t trackId = 0);
	void showAutomationCommandMenu(const QPoint& globalPos);

signals:
	void transportModeChanged(bool songMode);
	void activePatternChanged(std::uint32_t patternId);
	void fxRequested(std::uint32_t mixerChannelId);

private slots:
	void refreshPicker();
	void refreshPatternCombo();
	void onCategoryChanged(int catIndex);
	void onAddPattern();
	void onClonePattern();
	void onPickerContextMenu(const QPoint& pos);
	void onToolClicked(int toolIndex);
	void onSnapChanged(int snapIndex);
	void onPatSongToggle(bool songMode);
	void onPatternComboChanged(int idx);

private:
	void applyTheme();

	studio::PatternManager* m_patterns = nullptr;
	studio::FlexibleRouting* m_routing = nullptr;
	studio::FlexibleRouting* m_routing = nullptr;
	studio::PatternCategory m_activeCategory = studio::PatternCategory::Pattern;
	bool m_songMode = true;

	QPushButton* m_catPatternsBtn = nullptr;
	QPushButton* m_catAudioBtn = nullptr;
	QPushButton* m_catAutoBtn = nullptr;
	QLineEdit* m_searchEdit = nullptr;
	QListWidget* m_pickerList = nullptr;

	QComboBox* m_snapCombo = nullptr;
	QComboBox* m_patternCombo = nullptr;
	QPushButton* m_patBtn = nullptr;
	QPushButton* m_songBtn = nullptr;
	PlaylistCanvas* m_canvas = nullptr;
};

} // namespace lmms::gui

#endif // LMMS_GUI_PLAYLIST_WIDGET_H

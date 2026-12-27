/*
 * ChannelRackWidget.h - FL-style compact Channel Rack Qt widget
 *
 * Clean-room original C++17 / Qt widget for LMMS 1.3.0-alpha.2.
 * Pure ASCII string literals for Windows 10 MSVC compatibility without /utf-8.
 */

#ifndef LMMS_GUI_CHANNEL_RACK_WIDGET_H
#define LMMS_GUI_CHANNEL_RACK_WIDGET_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "ChannelRack.h"

#include <QWidget>

#include <cstdint>

class QComboBox;
class QPushButton;
class QSlider;
class QVBoxLayout;

namespace lmms::gui
{

class ChannelRackWidget : public QWidget
{
	Q_OBJECT
public:
	explicit ChannelRackWidget(studio::ChannelRack* rack, QWidget* parent = nullptr);
	void rebuildView();

signals:
	void openPianoRollRequested(std::uint32_t channelId);
	void patternChanged(std::uint32_t patternId);
	void mixerRouteRequested(std::uint32_t channelId, int mixerTrack);

private slots:
	void onPatternSelected(int index);
	void onNewPattern();
	void onClonePattern();
	void onSplitPattern();
	void onSwingChanged(int value);
	void onStepResChanged(int index);
	void onGraphModeChanged(int index);
	void onRouteSelectedToMixer();

private:
	void applyTheme();
	void refreshPatternCombo();

	studio::ChannelRack* m_rack = nullptr;
	QComboBox* m_patternCombo = nullptr;
	QComboBox* m_stepResCombo = nullptr;
	QComboBox* m_graphModeCombo = nullptr;
	QSlider* m_swingSlider = nullptr;
	QPushButton* m_newPatBtn = nullptr;
	QPushButton* m_clonePatBtn = nullptr;
	QPushButton* m_splitPatBtn = nullptr;
	QPushButton* m_routeMixerBtn = nullptr;
	QVBoxLayout* m_rowsLayout = nullptr;
	std::uint32_t m_selectedGraphChannel = 0;
};

} // namespace lmms::gui

#endif // LMMS_GUI_CHANNEL_RACK_WIDGET_H

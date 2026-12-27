/*
 * StudioKeymap.cpp - Central FL-style keymap implementation
 */

#include "StudioKeymap.h"

#include <algorithm>
#include <cctype>

namespace lmms::studio
{

namespace
{
std::string toLowerAscii(std::string s)
{
	for (char& c : s)
	{
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	}
	return s;
}
} // namespace

StudioKeymap::StudioKeymap()
{
	resetDefaults();
}

void StudioKeymap::resetDefaults()
{
	m_bindings = {
		{StudioActionId::TogglePlaylist,       "Global",    "F5",    "Toggle Playlist / Song Editor"},
		{StudioActionId::ToggleChannelRack,    "Global",    "F6",    "Toggle Channel Rack"},
		{StudioActionId::TogglePianoRoll,      "Global",    "F7",    "Toggle Piano Roll"},
		{StudioActionId::TogglePluginBrowser,  "Global",    "F8",    "Toggle Plugin / Media Browser"},
		{StudioActionId::ToggleMixer,          "Global",    "F9",    "Toggle Mixer"},
		{StudioActionId::RouteToNextFreeMixer, "Global",    "Ctrl+L","Route Selected Channel to Next Free Mixer Track"},

		{StudioActionId::ToolPaint,            "PianoRoll", "B",     "Paint Tool"},
		{StudioActionId::ToolDraw,             "PianoRoll", "P",     "Draw Tool"},
		{StudioActionId::ToolSlice,            "PianoRoll", "C",     "Slice Tool"},
		{StudioActionId::ToolMute,             "PianoRoll", "T",     "Mute Tool"},
		{StudioActionId::ToolSelect,           "PianoRoll", "E",     "Select Tool"},
		{StudioActionId::ToolZoom,             "PianoRoll", "Z",     "Zoom Tool"},

		{StudioActionId::HelperArpeggiator,    "PianoRoll", "Alt+A", "Arpeggiator"},
		{StudioActionId::HelperStrummer,       "PianoRoll", "Alt+S", "Strummer"},
		{StudioActionId::HelperQuantize,       "PianoRoll", "Alt+Q", "Quantize"},
		{StudioActionId::HelperRandomize,      "PianoRoll", "Alt+R", "Randomize / Humanize"},
		{StudioActionId::HelperFlip,           "PianoRoll", "Alt+Y", "Flip Notes"},
		{StudioActionId::HelperChop,           "PianoRoll", "Alt+U", "Chop / Stutter"},
		{StudioActionId::HelperScaleHighlight,       "PianoRoll",       "Alt+V",     "Scale Highlighting"},
		{StudioActionId::ToggleAutomationLanes,      "Playlist",        "Alt+A",     "Toggle Channel Automation Lanes"},
		{StudioActionId::AutomationLanesCommandMenu, "AutomationLanes", "Shift+Esc", "Automation Lanes Command Menu"}
	};
}

const KeyBinding* StudioKeymap::findByAction(StudioActionId id) const
{
	for (const auto& b : m_bindings)
	{
		if (b.action == id) { return &b; }
	}
	return nullptr;
}

const KeyBinding* StudioKeymap::findByShortcut(const std::string& context, const std::string& shortcut) const
{
	const std::string ctx = toLowerAscii(context);
	const std::string key = toLowerAscii(shortcut);
	for (const auto& b : m_bindings)
	{
		if (toLowerAscii(b.context) == ctx && toLowerAscii(b.shortcut) == key)
		{
			return &b;
		}
	}
	return nullptr;
}

bool StudioKeymap::rebind(StudioActionId id, const std::string& newShortcut)
{
	if (newShortcut.empty()) { return false; }
	for (auto& b : m_bindings)
	{
		if (b.action == id)
		{
			b.shortcut = newShortcut;
			return true;
		}
	}
	return false;
}

} // namespace lmms::studio

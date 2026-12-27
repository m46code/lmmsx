/*
 * StudioKeymap.h - Central FL-style keymap & action registry
 *
 * Clean-room original C++17 implementation for LMMS 1.3.0-alpha.2.
 * Zero Qt dependency; Windows 10 MSVC / MinGW-w64 safe.
 */

#ifndef LMMS_STUDIO_KEYMAP_H
#define LMMS_STUDIO_KEYMAP_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <string>
#include <vector>

namespace lmms::studio
{

enum class StudioActionId : int
{
	// Window toggles
	TogglePlaylist = 0,       // F5
	ToggleChannelRack,        // F6
	TogglePianoRoll,          // F7
	TogglePluginBrowser,      // F8
	ToggleMixer,              // F9
	RouteToNextFreeMixer,     // Ctrl+L

	// Piano Roll tools
	ToolPaint,                // B
	ToolDraw,                 // P
	ToolSlice,                // C
	ToolMute,                 // T
	ToolSelect,               // E
	ToolZoom,                 // Z

	// Piano Roll helpers / dialogs
	HelperArpeggiator,        // Alt+A
	HelperStrummer,           // Alt+S
	HelperQuantize,           // Alt+Q
	HelperRandomize,          // Alt+R
	HelperFlip,               // Alt+Y
	HelperChop,               // Alt+U
	HelperScaleHighlight,     // Alt+V

	// Contextual Playlist / Automation Lanes actions
	ToggleAutomationLanes,     // Alt+A (Playlist context)
	AutomationLanesCommandMenu // Shift+Esc (AutomationLanes context)
};

struct KeyBinding
{
	StudioActionId action;
	std::string context;   // "Global" or "PianoRoll"
	std::string shortcut;  // Qt portable sequence string (e.g. "F5", "Ctrl+L", "Alt+A")
	std::string label;     // Pure ASCII menu label
};

class StudioKeymap
{
public:
	StudioKeymap();

	const std::vector<KeyBinding>& bindings() const { return m_bindings; }
	const KeyBinding* findByAction(StudioActionId id) const;
	const KeyBinding* findByShortcut(const std::string& context, const std::string& shortcut) const;
	bool rebind(StudioActionId id, const std::string& newShortcut);
	void resetDefaults();

private:
	std::vector<KeyBinding> m_bindings;
};

} // namespace lmms::studio

#endif // LMMS_STUDIO_KEYMAP_H

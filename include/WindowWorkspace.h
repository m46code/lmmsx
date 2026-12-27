/*
 * WindowWorkspace.h - FL-style convenient Window Manager & Layout Presets
 *
 * Tracks floating/detached vs docked state, geometry, AlwaysOnTop, edge snapping,
 * z-order cycling (Tab), hide all floating utilities (F12), core window toggles (F5-F9),
 * built-in layout presets (Beatmaking, Arrange, Mixing, VocalTuning), and INI persistence.
 *
 * Clean-room original C++17 implementation for LMMS 1.3.0-alpha.2.
 * Zero Qt dependency; Windows 10 MSVC / MinGW-w64 safe (pure ASCII).
 */

#ifndef LMMS_WINDOW_WORKSPACE_H
#define LMMS_WINDOW_WORKSPACE_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace lmms::studio
{

enum class WorkspacePreset : int
{
	Beatmaking = 0,
	Arrange,
	Mixing,
	VocalTuning
};

struct WindowRect
{
	int x = 0;
	int y = 0;
	int w = 640;
	int h = 420;
};

struct ManagedWindowState
{
	std::string id;                // e.g. "Playlist", "ChannelRack", "PianoRoll", "Browser", "Mixer", "SpectralQ4", "PitchCraft"
	std::string title;
	bool isUtility = false;        // true for plugin/floating helper windows hidden by F12
	bool visible = false;
	bool detached = false;         // floating outside main shell
	bool alwaysOnTop = false;
	int zOrder = 0;                // higher = closer to front
	WindowRect geometry{};
};

class WindowWorkspace
{
public:
	WindowWorkspace();

	void registerWindow(const ManagedWindowState& state);
	ManagedWindowState* findWindow(const std::string& id);
	const ManagedWindowState* findWindow(const std::string& id) const;
	const std::vector<ManagedWindowState>& windows() const { return m_windows; }

	// Visibility & toggles (F5-F9 core windows, F12 hide all floating utilities)
	bool setWindowVisible(const std::string& id, bool visible);
	bool toggleWindow(const std::string& id);
	bool toggleByHotkey(const std::string& hotkey); // "F5".."F9", "F12"
	std::size_t hideAllFloatingUtilities();

	// Detached / AlwaysOnTop / Geometry
	bool setWindowDetached(const std::string& id, bool detached);
	bool setWindowAlwaysOnTop(const std::string& id, bool onTop);
	bool setWindowGeometry(const std::string& id, const WindowRect& rect);

	// Edge snapping helper (snaps rect edges to screen/workspace edges within threshold px)
	static WindowRect snapToBounds(const WindowRect& rect, const WindowRect& bounds, int snapPx = 16);

	// Z-order focus & Tab cycling across visible windows
	bool bringToFront(const std::string& id);
	std::string activeWindowId() const;
	std::string cycleActiveWindow(); // Tab

	// Built-in Workspace Layout Presets
	void applyPreset(WorkspacePreset preset);
	static const char* presetName(WorkspacePreset preset);

	// INI text persistence
	std::string saveToIni() const;
	bool loadFromIni(const std::string& iniData);

private:
	void initDefaults();
	int nextZOrder();

	std::vector<ManagedWindowState> m_windows;
	int m_zCounter = 1;
};

} // namespace lmms::studio

#endif // LMMS_WINDOW_WORKSPACE_H

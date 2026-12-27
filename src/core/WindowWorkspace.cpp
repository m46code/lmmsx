/*
 * WindowWorkspace.cpp - FL-style Window Manager implementation
 *
 * Clean-room original C++17 implementation for LMMS 1.3.0-alpha.2.
 * Pure ASCII; Windows 10 MSVC / MinGW-w64 safe.
 */

#include "WindowWorkspace.h"

#include <algorithm>
#include <cstdlib>
#include <sstream>

namespace lmms::studio
{

WindowWorkspace::WindowWorkspace()
{
	initDefaults();
}

void WindowWorkspace::initDefaults()
{
	m_windows.clear();
	m_zCounter = 1;

	registerWindow({"Playlist",    "Playlist / Song Editor", false, true,  false, false, 1, {220, 60,  1120, 560}});
	registerWindow({"ChannelRack", "Channel Rack",           false, true,  true,  false, 2, {240, 120, 680,  340}});
	registerWindow({"PianoRoll",   "Piano Roll",             false, false, true,  false, 3, {280, 100, 960,  520}});
	registerWindow({"Browser",     "Media / Plugin Browser", false, true,  false, false, 4, {0,   60,  220,  680}});
	registerWindow({"Mixer",       "Mixer",                  false, false, true,  false, 5, {220, 420, 1080, 320}});
	registerWindow({"SpectralQ4",  "SpectralQ4 EQ",          true,  false, true,  true,  6, {320, 140, 760,  420}});
	registerWindow({"PitchCraft",  "PitchCraft Editor",      true,  false, true,  true,  7, {260, 110, 880,  480}});
	registerWindow({"FxChain",     "FX Chain",               true,  false, true,  true,  8, {360, 160, 820,  460}});
	registerWindow({"ThemeTweaker","Theme Editor",           true,  false, true,  true,  9, {380, 140, 640,  480}});
	m_zCounter = 10;
}

int WindowWorkspace::nextZOrder()
{
	return ++m_zCounter;
}

void WindowWorkspace::registerWindow(const ManagedWindowState& state)
{
	if (auto* existing = findWindow(state.id))
	{
		*existing = state;
		return;
	}
	m_windows.push_back(state);
}

ManagedWindowState* WindowWorkspace::findWindow(const std::string& id)
{
	for (auto& w : m_windows)
	{
		if (w.id == id) { return &w; }
	}
	return nullptr;
}

const ManagedWindowState* WindowWorkspace::findWindow(const std::string& id) const
{
	for (const auto& w : m_windows)
	{
		if (w.id == id) { return &w; }
	}
	return nullptr;
}

bool WindowWorkspace::setWindowVisible(const std::string& id, bool visible)
{
	auto* w = findWindow(id);
	if (!w) { return false; }
	w->visible = visible;
	if (visible) { w->zOrder = nextZOrder(); }
	return true;
}

bool WindowWorkspace::toggleWindow(const std::string& id)
{
	auto* w = findWindow(id);
	if (!w) { return false; }
	w->visible = !w->visible;
	if (w->visible) { w->zOrder = nextZOrder(); }
	return true;
}

bool WindowWorkspace::toggleByHotkey(const std::string& hotkey)
{
	if (hotkey == "F5") { return toggleWindow("Playlist"); }
	if (hotkey == "F6") { return toggleWindow("ChannelRack"); }
	if (hotkey == "F7") { return toggleWindow("PianoRoll"); }
	if (hotkey == "F8") { return toggleWindow("Browser"); }
	if (hotkey == "F9") { return toggleWindow("Mixer"); }
	if (hotkey == "F12")
	{
		hideAllFloatingUtilities();
		return true;
	}
	return false;
}

std::size_t WindowWorkspace::hideAllFloatingUtilities()
{
	std::size_t count = 0;
	for (auto& w : m_windows)
	{
		if (w.visible && w.detached && w.isUtility)
		{
			w.visible = false;
			++count;
		}
	}
	return count;
}

bool WindowWorkspace::setWindowDetached(const std::string& id, bool detached)
{
	auto* w = findWindow(id);
	if (!w) { return false; }
	w->detached = detached;
	return true;
}

bool WindowWorkspace::setWindowAlwaysOnTop(const std::string& id, bool onTop)
{
	auto* w = findWindow(id);
	if (!w) { return false; }
	w->alwaysOnTop = onTop;
	return true;
}

bool WindowWorkspace::setWindowGeometry(const std::string& id, const WindowRect& rect)
{
	auto* w = findWindow(id);
	if (!w) { return false; }
	w->geometry = rect;
	return true;
}

WindowRect WindowWorkspace::snapToBounds(const WindowRect& rect, const WindowRect& bounds, int snapPx)
{
	WindowRect out = rect;
	const int thresh = std::max(0, snapPx);

	// Left / Right edge snap
	if (std::abs(out.x - bounds.x) <= thresh)
	{
		out.x = bounds.x;
	}
	else if (std::abs((out.x + out.w) - (bounds.x + bounds.w)) <= thresh)
	{
		out.x = (bounds.x + bounds.w) - out.w;
	}

	// Top / Bottom edge snap
	if (std::abs(out.y - bounds.y) <= thresh)
	{
		out.y = bounds.y;
	}
	else if (std::abs((out.y + out.h) - (bounds.y + bounds.h)) <= thresh)
	{
		out.y = (bounds.y + bounds.h) - out.h;
	}
	return out;
}

bool WindowWorkspace::bringToFront(const std::string& id)
{
	auto* w = findWindow(id);
	if (!w) { return false; }
	w->visible = true;
	w->zOrder = nextZOrder();
	return true;
}

std::string WindowWorkspace::activeWindowId() const
{
	const ManagedWindowState* best = nullptr;
	for (const auto& w : m_windows)
	{
		if (!w.visible) { continue; }
		if (!best || w.zOrder > best->zOrder)
		{
			best = &w;
		}
	}
	return best ? best->id : std::string{};
}

std::string WindowWorkspace::cycleActiveWindow()
{
	std::vector<ManagedWindowState*> visible;
	for (auto& w : m_windows)
	{
		if (w.visible) { visible.push_back(&w); }
	}
	if (visible.empty()) { return {}; }
	if (visible.size() == 1) { return visible[0]->id; }

	// Sort ascending by zOrder so frontmost is last; promote the lowest visible window to front
	std::sort(visible.begin(), visible.end(), [](const ManagedWindowState* a, const ManagedWindowState* b) {
		return a->zOrder < b->zOrder;
	});
	visible.front()->zOrder = nextZOrder();
	return visible.front()->id;
}

const char* WindowWorkspace::presetName(WorkspacePreset preset)
{
	switch (preset)
	{
	case WorkspacePreset::Beatmaking: return "Beatmaking";
	case WorkspacePreset::Arrange: return "Arrange";
	case WorkspacePreset::Mixing: return "Mixing";
	case WorkspacePreset::VocalTuning: return "VocalTuning";
	}
	return "Arrange";
}

void WindowWorkspace::applyPreset(WorkspacePreset preset)
{
	for (auto& w : m_windows)
	{
		w.visible = false;
	}
	switch (preset)
	{
	case WorkspacePreset::Beatmaking:
		setWindowVisible("Browser", true);
		setWindowVisible("ChannelRack", true);
		setWindowVisible("PianoRoll", true);
		setWindowDetached("ChannelRack", true);
		setWindowDetached("PianoRoll", true);
		break;
	case WorkspacePreset::Arrange:
		setWindowVisible("Browser", true);
		setWindowVisible("Playlist", true);
		setWindowDetached("Playlist", false);
		break;
	case WorkspacePreset::Mixing:
		setWindowVisible("Playlist", true);
		setWindowVisible("Mixer", true);
		setWindowVisible("SpectralQ4", true);
		setWindowVisible("FxChain", true);
		setWindowDetached("Mixer", true);
		break;
	case WorkspacePreset::VocalTuning:
		setWindowVisible("Playlist", true);
		setWindowVisible("PitchCraft", true);
		setWindowVisible("SpectralQ4", true);
		setWindowDetached("PitchCraft", true);
		break;
	}
}

std::string WindowWorkspace::saveToIni() const
{
	std::ostringstream oss;
	oss << "[WindowWorkspace]\n";
	oss << "version=1\n";
	oss << "zCounter=" << m_zCounter << '\n';
	for (const auto& w : m_windows)
	{
		oss << "\n[Window." << w.id << "]\n";
		oss << "title=" << w.title << '\n';
		oss << "isUtility=" << (w.isUtility ? 1 : 0) << '\n';
		oss << "visible=" << (w.visible ? 1 : 0) << '\n';
		oss << "detached=" << (w.detached ? 1 : 0) << '\n';
		oss << "alwaysOnTop=" << (w.alwaysOnTop ? 1 : 0) << '\n';
		oss << "zOrder=" << w.zOrder << '\n';
		oss << "x=" << w.geometry.x << '\n';
		oss << "y=" << w.geometry.y << '\n';
		oss << "w=" << w.geometry.w << '\n';
		oss << "h=" << w.geometry.h << '\n';
	}
	return oss.str();
}

bool WindowWorkspace::loadFromIni(const std::string& iniData)
{
	std::istringstream iss(iniData);
	std::string line;
	std::string section;
	bool sawHeader = false;
	int zCounter = 1;
	std::vector<ManagedWindowState> loaded;
	ManagedWindowState* cur = nullptr;

	while (std::getline(iss, line))
	{
		if (!line.empty() && line.back() == '\r') { line.pop_back(); }
		if (line.empty() || line[0] == ';' || line[0] == '#') { continue; }
		if (line.front() == '[' && line.back() == ']')
		{
			section = line.substr(1, line.size() - 2);
			if (section == "WindowWorkspace")
			{
				sawHeader = true;
				cur = nullptr;
			}
			else if (section.rfind("Window.", 0) == 0)
			{
				ManagedWindowState st;
				st.id = section.substr(7);
				loaded.push_back(std::move(st));
				cur = &loaded.back();
			}
			continue;
		}
		const std::size_t eq = line.find('=');
		if (eq == std::string::npos) { continue; }
		const std::string key = line.substr(0, eq);
		const std::string val = line.substr(eq + 1);
		if (section == "WindowWorkspace" && key == "zCounter")
		{
			zCounter = std::stoi(val);
		}
		else if (cur)
		{
			if (key == "title") { cur->title = val; }
			else if (key == "isUtility") { cur->isUtility = (val != "0"); }
			else if (key == "visible") { cur->visible = (val != "0"); }
			else if (key == "detached") { cur->detached = (val != "0"); }
			else if (key == "alwaysOnTop") { cur->alwaysOnTop = (val != "0"); }
			else if (key == "zOrder") { cur->zOrder = std::stoi(val); }
			else if (key == "x") { cur->geometry.x = std::stoi(val); }
			else if (key == "y") { cur->geometry.y = std::stoi(val); }
			else if (key == "w") { cur->geometry.w = std::stoi(val); }
			else if (key == "h") { cur->geometry.h = std::stoi(val); }
		}
	}

	if (!sawHeader || loaded.empty()) { return false; }
	m_zCounter = zCounter;
	m_windows = std::move(loaded);
	return true;
}

} // namespace lmms::studio

/*
 * ThemeTweaker.h - Reaper-style Theme Development Tweaker & Theme Adjuster core
 *
 * Clean-room original C++17 implementation for LMMS 1.3.0-alpha.2.
 * Zero Qt dependency; Windows 10 MSVC / MinGW-w64 safe.
 * Defaults to dark matte obsidian/slate ("Obsidian Studio") matching SpectralQ4 & PitchCraft.
 */

#ifndef LMMS_THEME_TWEAKER_H
#define LMMS_THEME_TWEAKER_H

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace lmms::studio
{

struct RgbaColor
{
	std::uint8_t r = 0;
	std::uint8_t g = 0;
	std::uint8_t b = 0;
	std::uint8_t a = 255;

	std::string toHex(bool includeAlpha = false) const;
	static bool fromHex(const std::string& hex, RgbaColor& out);
};

struct FontSlot
{
	std::string family = "Inter";
	int sizePx = 11;
	bool bold = false;
};

enum class ActiveThemeMode : int
{
	Global = 0,
	PerElement = 1
};

using ThemeMode = ActiveThemeMode;

struct GlobalColorAdjust
{
	double gamma = 1.0;        // 0.5..2.0
	double highlights = 0.0;   // -1.0..+1.0
	double midtones = 0.0;     // -1.0..+1.0
	double shadows = 0.0;      // -1.0..+1.0
	double tintHueDeg = 0.0;   // 0..360
	double tintSat = 0.0;      // 0..1.0
	// FL Studio-style Global Theme Editor macro sliders
	double hueShiftDeg = 0.0;  // -180..+180
	double saturation = 0.0;   // -1.0..+1.0
	double brightness = 0.0;   // -1.0..+1.0
	double contrast = 0.0;     // -1.0..+1.0
	double textContrast = 0.0; // -1.0..+1.0
	double metersTint = 0.0;   // -1.0..+1.0
};

struct TcpLayoutRules
{
	int headerWidthPx = 164;
	bool showMute = true;
	bool showSolo = true;
	bool showPan = true;
	bool showVol = true;
	bool showFx = true;
	bool showSend = true;
	bool showLock = true;
};

struct McpLayoutRules
{
	int stripWidthPx = 76;
	bool compactMode = false;
	bool showMeters = true;
	bool showSends = true;
	bool showFxSlots = true;
};

struct ThemeLayoutParams
{
	TcpLayoutRules tcp{};
	McpLayoutRules mcp{};
	int clipHeaderHeightPx = 14;
	double gridLineOpacity = 0.55; // 0..1
	double clipBodyOpacity = 0.72; // 0..1
	int scrollbarThicknessPx = 10;
	int uiScalePercent = 100;      // 75..200
};

struct ThemeState
{
	std::string name = "Obsidian Studio";
	std::map<std::string, RgbaColor> colors;
	std::map<std::string, FontSlot> fonts;
	GlobalColorAdjust adjust{};
	ThemeLayoutParams layout{};
};

class ThemeTweaker
{
public:
	using ChangeCallback = std::function<void(const ThemeState&)>;

	ThemeTweaker();

	// Presets
	static std::vector<std::string> builtinPresetNames();
	bool applyPreset(const std::string& presetName);
	void resetToDefault();

	// Strictly mutually exclusive theme mode (Global FL-style OR PerElement TG-style)
	void setActiveMode(ActiveThemeMode mode);
	ActiveThemeMode activeMode() const { return m_activeMode; }
	bool isGlobalMode() const { return m_activeMode == ActiveThemeMode::Global; }
	bool isPerElementMode() const { return m_activeMode == ActiveThemeMode::PerElement; }

	// Color tokens
	const std::map<std::string, RgbaColor>& colorTokens() const { return m_state.colors; }
	std::vector<std::string> searchColorTokens(const std::string& query) const;
	RgbaColor rawColor(const std::string& token) const;
	RgbaColor resolvedColor(const std::string& token) const; // Applies global gamma/shadows/midtones/highlights/tint
	bool setColorToken(const std::string& token, const RgbaColor& color, bool recordUndo = true);
	bool resetColorToken(const std::string& token);

	// Global color adjustment math
	static RgbaColor applyGlobalAdjust(const RgbaColor& c, const GlobalColorAdjust& adj);
	void setGlobalAdjust(const GlobalColorAdjust& adj, bool recordUndo = true);
	const GlobalColorAdjust& globalAdjust() const { return m_state.adjust; }

	// Font slots
	const std::map<std::string, FontSlot>& fontSlots() const { return m_state.fonts; }
	bool setFontSlot(const std::string& slot, const FontSlot& font, bool recordUndo = true);
	FontSlot fontSlot(const std::string& slot) const;

	// Theme Adjuster layout rules
	const ThemeLayoutParams& layout() const { return m_state.layout; }
	void setLayout(const ThemeLayoutParams& layout, bool recordUndo = true);

	const ThemeState& state() const { return m_state; }
	const std::string& themeName() const { return m_state.name; }
	void setThemeName(const std::string& name);

	// Undo / Redo
	void pushUndo();
	bool undo();
	bool redo();
	bool canUndo() const { return !m_undoStack.empty(); }
	bool canRedo() const { return !m_redoStack.empty(); }

	// .lmmsTheme human-readable INI serialization
	std::string exportIni() const;
	bool importIni(const std::string& iniText);

	// Live QSS stylesheet generation for all UI modules
	std::string buildGlobalQss() const;
	std::string moduleStyleSheet(const std::string& moduleName) const;
	static std::vector<std::string> supportedModuleNames();

	// Hot-reload change listener
	std::size_t addChangeListener(ChangeCallback cb);
	void clearListeners();

private:
	static ThemeState makeObsidianStudioPreset();
	static ThemeState makeReaperGraphitePreset();
	static ThemeState makeMidnightCyanPreset();
	static ThemeState makeCarbonAmberPreset();
	void notifyListeners();

	ActiveThemeMode m_activeMode = ActiveThemeMode::Global;
	ThemeState m_state;
	ThemeState m_defaultState;
	std::map<std::string, RgbaColor> m_basePresetColors;
	std::vector<ThemeState> m_undoStack;
	std::vector<ThemeState> m_redoStack;
	std::vector<ChangeCallback> m_listeners;
};

} // namespace lmms::studio

#endif // LMMS_THEME_TWEAKER_H

/*
 * ThemeTweaker.cpp - Reaper-style Theme Development Tweaker & Theme Adjuster core
 *
 * Pure ASCII string literals for Windows 10 MSVC without /utf-8.
 */

#include "ThemeTweaker.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace lmms::studio
{

namespace
{

double clampD(double v, double lo, double hi)
{
	return std::max(lo, std::min(hi, v));
}

std::string toLower(const std::string& s)
{
	std::string out = s;
	std::transform(out.begin(), out.end(), out.begin(),
		[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	return out;
}

std::string trim(const std::string& s)
{
	std::size_t a = 0;
	while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) { ++a; }
	std::size_t b = s.size();
	while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) { --b; }
	return s.substr(a, b - a);
}

RgbaColor hexOrDefault(const char* hex)
{
	RgbaColor c;
	RgbaColor::fromHex(hex, c);
	return c;
}

} // namespace

std::string RgbaColor::toHex(bool includeAlpha) const
{
	std::ostringstream oss;
	oss << '#' << std::uppercase << std::hex << std::setfill('0')
	    << std::setw(2) << static_cast<int>(r)
	    << std::setw(2) << static_cast<int>(g)
	    << std::setw(2) << static_cast<int>(b);
	if (includeAlpha)
	{
		oss << std::setw(2) << static_cast<int>(a);
	}
	return oss.str();
}

bool RgbaColor::fromHex(const std::string& hex, RgbaColor& out)
{
	std::string s = trim(hex);
	if (!s.empty() && s[0] == '#') { s = s.substr(1); }
	if (s.size() != 6 && s.size() != 8) { return false; }
	for (char ch : s)
	{
		if (!std::isxdigit(static_cast<unsigned char>(ch))) { return false; }
	}
	out.r = static_cast<std::uint8_t>(std::stoul(s.substr(0, 2), nullptr, 16));
	out.g = static_cast<std::uint8_t>(std::stoul(s.substr(2, 2), nullptr, 16));
	out.b = static_cast<std::uint8_t>(std::stoul(s.substr(4, 2), nullptr, 16));
	out.a = (s.size() == 8) ? static_cast<std::uint8_t>(std::stoul(s.substr(6, 2), nullptr, 16)) : 255;
	return true;
}

ThemeTweaker::ThemeTweaker()
{
	m_defaultState = makeObsidianStudioPreset();
	m_state = m_defaultState;
	m_basePresetColors = m_defaultState.colors;
}

ThemeState ThemeTweaker::makeObsidianStudioPreset()
{
	ThemeState s;
	s.name = "Obsidian Studio";
	s.colors = {
		{"bg.window", hexOrDefault("#14161A")},
		{"bg.panel", hexOrDefault("#1E2229")},
		{"bg.canvas", hexOrDefault("#14161A")},
		{"bg.track_odd", hexOrDefault("#181B21")},
		{"bg.track_even", hexOrDefault("#15181D")},
		{"grid.line", hexOrDefault("#282F3A")},
		{"border.default", hexOrDefault("#333A46")},
		{"text.primary", hexOrDefault("#E5E7EB")},
		{"text.muted", hexOrDefault("#6B7280")},
		{"clip.selected_border", hexOrDefault("#FDE68A")},
		{"clip.unselected_border", hexOrDefault("#3F4756")},
		{"meter.green", hexOrDefault("#22C55E")},
		{"meter.yellow", hexOrDefault("#F59E0B")},
		{"meter.red", hexOrDefault("#EF4444")},
		{"content.waveform", hexOrDefault("#2AD1C9")},
		{"content.midi_note", hexOrDefault("#38BDF8")},
		{"content.automation", hexOrDefault("#F59E0B")},
		{"accent.primary", hexOrDefault("#2AD1C9")},
		{"accent.secondary", hexOrDefault("#F59E0B")},
		{"pitchcraft.blob", hexOrDefault("#E2703A")},
		{"pitchcraft.trace", hexOrDefault("#FFD8BE")},
		{"spectralq4.spectrum", hexOrDefault("#2AD1C9")},

		// Main Workspace & WindowWorkspace chrome
		{"window.floating_header", hexOrDefault("#1B1F26")},
		{"window.active_border", hexOrDefault("#2AD1C9")},
		{"window.snap_guide", hexOrDefault("#38BDF8")},
		{"window.tab_bar", hexOrDefault("#181B21")},

		// PlaylistWidget & Pattern Picker
		{"playlist.bg", hexOrDefault("#14161A")},
		{"playlist.grid", hexOrDefault("#282F3A")},
		{"playlist.track_odd", hexOrDefault("#181B21")},
		{"playlist.track_even", hexOrDefault("#15181D")},
		{"playlist.track_selected", hexOrDefault("#222B36")},
		{"playlist.clip_pattern_header", hexOrDefault("#2AD1C9")},
		{"playlist.clip_pattern_body", hexOrDefault("#1B3B3A")},
		{"playlist.clip_audio_header", hexOrDefault("#38BDF8")},
		{"playlist.clip_audio_body", hexOrDefault("#1A3242")},
		{"playlist.clip_auto_header", hexOrDefault("#F59E0B")},
		{"playlist.clip_auto_body", hexOrDefault("#3B2F18")},
		{"playlist.playhead", hexOrDefault("#FDE68A")},
		{"playlist.razor_select", hexOrDefault("#F43F5E")},

		// ChannelRackWidget / Step Sequencer
		{"channelrack.step_group_a", hexOrDefault("#252B36")},
		{"channelrack.step_group_b", hexOrDefault("#313947")},
		{"channelrack.step_active_glow", hexOrDefault("#2AD1C9")},
		{"channelrack.mute_led", hexOrDefault("#22C55E")},
		{"channelrack.solo_led", hexOrDefault("#F59E0B")},
		{"channelrack.graph_bar", hexOrDefault("#38BDF8")},
		{"channelrack.graph_accent", hexOrDefault("#F59E0B")},

		// HybridAutomation (Alt+A lanes & Shift+Esc command menu)
		{"automation.lane_bg", hexOrDefault("#151920")},
		{"automation.lane_curve", hexOrDefault("#F59E0B")},
		{"automation.lane_fill", hexOrDefault("#F59E0B33")},
		{"automation.active_dot", hexOrDefault("#22C55E")},
		{"automation.menu_bg", hexOrDefault("#1E2229")},
		{"automation.menu_hover", hexOrDefault("#0E7490")},
		{"automation.menu_border", hexOrDefault("#333A46")},
		{"automation.clip_curve", hexOrDefault("#A78BFA")},
		{"automation.clip_tension_handle", hexOrDefault("#FDE68A")},

		// ReaperFxChainDialog & Add FX Browser
		{"fxchain.slot_list_bg", hexOrDefault("#1B1F26")},
		{"fxchain.slot_enabled", hexOrDefault("#E5E7EB")},
		{"fxchain.slot_bypassed", hexOrDefault("#6B7280")},
		{"fxchain.wet_accent", hexOrDefault("#2AD1C9")},
		{"fxchain.delta_accent", hexOrDefault("#F59E0B")},
		{"fxchain.cpu_meter", hexOrDefault("#38BDF8")},
		{"fxchain.browser_row", hexOrDefault("#1F242D")},

		// MediaBrowserWidget
		{"mediabrowser.search_bg", hexOrDefault("#1B1F26")},
		{"mediabrowser.filter_chip", hexOrDefault("#252B36")},
		{"mediabrowser.favorite_star", hexOrDefault("#F59E0B")},
		{"mediabrowser.meta_tag", hexOrDefault("#38BDF8")},

		// SpectralQ4
		{"spectralq4.canvas_bg", hexOrDefault("#111318")},
		{"spectralq4.grid", hexOrDefault("#242B36")},
		{"spectralq4.fft_pre", hexOrDefault("#38BDF844")},
		{"spectralq4.fft_post", hexOrDefault("#2AD1C966")},
		{"spectralq4.eq_curve", hexOrDefault("#2AD1C9")},
		{"spectralq4.dynamic_accent", hexOrDefault("#F59E0B")},
		{"spectralq4.spectral_accent", hexOrDefault("#FB7185")},
		{"spectralq4.solo_accent", hexOrDefault("#FDE68A")},
		{"spectralq4.hud_panel", hexOrDefault("#1E2229")},

		// PitchCraft
		{"pitchcraft.canvas_bg", hexOrDefault("#14161A")},
		{"pitchcraft.piano_ruler", hexOrDefault("#1C2027")},
		{"pitchcraft.scale_lane", hexOrDefault("#1B212A")},
		{"pitchcraft.blob_in_key", hexOrDefault("#E2703A")},
		{"pitchcraft.blob_off_key", hexOrDefault("#EF4444")},
		{"pitchcraft.blob_sibilant", hexOrDefault("#38BDF8")},
		{"pitchcraft.inspector_bar", hexOrDefault("#1E2229")},
		{"pitchcraft.sound_editor_bar", hexOrDefault("#F59E0B")},

		// StudioSampler & MidiSketchDialog
		{"sampler.waveform_bg", hexOrDefault("#12151A")},
		{"sampler.waveform_fill", hexOrDefault("#2AD1C9")},
		{"sampler.loop_overlay", hexOrDefault("#F59E0B44")},
		{"sampler.adsr_accent", hexOrDefault("#38BDF8")},
		{"sampler.filter_accent", hexOrDefault("#F43F5E")},
		{"midisketch.bg", hexOrDefault("#161920")},
		{"midisketch.accent", hexOrDefault("#2AD1C9")},
		{"midisketch.note_preview", hexOrDefault("#38BDF8")},

		// Built-in LMMS Plugins (InstrumentPluginView, EffectControlDialog, knobs, faders, LEDs, LCDs)
		{"builtins.panel_bg", hexOrDefault("#1A1E25")},
		{"builtins.panel_border", hexOrDefault("#313947")},
		{"builtins.knob_body", hexOrDefault("#232833")},
		{"builtins.knob_arc", hexOrDefault("#2AD1C9")},
		{"builtins.knob_indicator", hexOrDefault("#E5E7EB")},
		{"builtins.fader_track", hexOrDefault("#111318")},
		{"builtins.fader_thumb", hexOrDefault("#38BDF8")},
		{"builtins.led_on", hexOrDefault("#22C55E")},
		{"builtins.led_off", hexOrDefault("#2C333F")},
		{"builtins.lcd_bg", hexOrDefault("#0F1217")},
		{"builtins.lcd_text", hexOrDefault("#2AD1C9")},
		{"builtins.tooltip_bg", hexOrDefault("#1E2229")},
		{"builtins.tooltip_text", hexOrDefault("#E5E7EB")},
		{"builtins.groupbox_border", hexOrDefault("#313947")},
		{"builtins.tab_bg", hexOrDefault("#181B21")},
		{"builtins.tab_active", hexOrDefault("#2AD1C9")}
	};
	s.fonts = {
		{"ui.main", {"Inter", 11, false}},
		{"track.header", {"Inter", 11, true}},
		{"timeline.ruler", {"Inter", 10, false}},
		{"inspector.mono", {"JetBrains Mono", 11, false}},
		{"mixer.label", {"Inter", 10, false}}
	};
	s.adjust = GlobalColorAdjust{};
	s.layout = ThemeLayoutParams{};
	return s;
}

ThemeState ThemeTweaker::makeReaperGraphitePreset()
{
	ThemeState s = makeObsidianStudioPreset();
	s.name = "Reaper Graphite";
	s.colors["bg.window"] = hexOrDefault("#202224");
	s.colors["bg.panel"] = hexOrDefault("#2A2D30");
	s.colors["bg.canvas"] = hexOrDefault("#1C1E20");
	s.colors["bg.track_odd"] = hexOrDefault("#26292C");
	s.colors["bg.track_even"] = hexOrDefault("#212427");
	s.colors["accent.primary"] = hexOrDefault("#4EA8A1");
	s.colors["content.waveform"] = hexOrDefault("#59B8AF");
	s.colors["spectralq4.spectrum"] = hexOrDefault("#59B8AF");
	s.colors["builtins.knob_arc"] = hexOrDefault("#4EA8A1");
	s.colors["builtins.lcd_text"] = hexOrDefault("#59B8AF");
	s.colors["builtins.tab_active"] = hexOrDefault("#4EA8A1");
	return s;
}

ThemeState ThemeTweaker::makeMidnightCyanPreset()
{
	ThemeState s = makeObsidianStudioPreset();
	s.name = "Midnight Cyan";
	s.colors["bg.window"] = hexOrDefault("#0E131B");
	s.colors["bg.panel"] = hexOrDefault("#141C27");
	s.colors["bg.canvas"] = hexOrDefault("#0B1017");
	s.colors["bg.track_odd"] = hexOrDefault("#121A24");
	s.colors["bg.track_even"] = hexOrDefault("#0F161F");
	s.colors["grid.line"] = hexOrDefault("#1E2B3B");
	s.colors["accent.primary"] = hexOrDefault("#00E5FF");
	s.colors["content.waveform"] = hexOrDefault("#22D3EE");
	s.colors["spectralq4.spectrum"] = hexOrDefault("#00E5FF");
	s.colors["builtins.knob_arc"] = hexOrDefault("#00E5FF");
	s.colors["builtins.lcd_text"] = hexOrDefault("#22D3EE");
	s.colors["builtins.tab_active"] = hexOrDefault("#00E5FF");
	return s;
}

std::vector<std::string> ThemeTweaker::builtinPresetNames()
{
	return {"Obsidian Studio", "Reaper Graphite", "Midnight Cyan", "Carbon Amber"};
}

bool ThemeTweaker::applyPreset(const std::string& presetName)
{
	pushUndo();
	if (presetName == "Obsidian Studio")
	{
		m_state = makeObsidianStudioPreset();
	}
	else if (presetName == "Reaper Graphite")
	{
		m_state = makeReaperGraphitePreset();
	}
	else if (presetName == "Midnight Cyan")
	{
		m_state = makeMidnightCyanPreset();
	}
	else if (presetName == "Carbon Amber")
	{
		m_state = makeCarbonAmberPreset();
	}
	else
	{
		m_undoStack.pop_back();
		return false;
	}
	m_basePresetColors = m_state.colors;
	notifyListeners();
	return true;
}

void ThemeTweaker::resetToDefault()
{
	pushUndo();
	m_state = m_defaultState;
	notifyListeners();
}

std::vector<std::string> ThemeTweaker::searchColorTokens(const std::string& query) const
{
	const std::string needle = toLower(query);
	std::vector<std::string> out;
	for (const auto& kv : m_state.colors)
	{
		if (needle.empty() || toLower(kv.first).find(needle) != std::string::npos)
		{
			out.push_back(kv.first);
		}
	}
	return out;
}

RgbaColor ThemeTweaker::rawColor(const std::string& token) const
{
	auto it = m_state.colors.find(token);
	return (it != m_state.colors.end()) ? it->second : RgbaColor{255, 0, 255, 255};
}

RgbaColor ThemeTweaker::applyGlobalAdjust(const RgbaColor& c, const GlobalColorAdjust& adj)
{
	const double gamma = clampD(adj.gamma, 0.5, 2.0);
	const double invGamma = 1.0 / gamma;

	double ch[3] = {
		static_cast<double>(c.r) / 255.0,
		static_cast<double>(c.g) / 255.0,
		static_cast<double>(c.b) / 255.0
	};

	const double luma = 0.2126 * ch[0] + 0.7152 * ch[1] + 0.0722 * ch[2];
	const double shadowW = (1.0 - luma) * (1.0 - luma);
	const double highW = luma * luma;
	const double midW = std::max(0.0, 1.0 - shadowW - highW);
	const double toneShift = clampD(adj.shadows, -1.0, 1.0) * 0.25 * shadowW
	                       + clampD(adj.midtones, -1.0, 1.0) * 0.25 * midW
	                       + clampD(adj.highlights, -1.0, 1.0) * 0.25 * highW;

	const double sat = clampD(adj.tintSat, 0.0, 1.0);
	const double hueRad = adj.tintHueDeg * (3.14159265358979323846 / 180.0);
	const double tintR = 0.5 + 0.5 * std::cos(hueRad);
	const double tintG = 0.5 + 0.5 * std::cos(hueRad - 2.0943951);
	const double tintB = 0.5 + 0.5 * std::cos(hueRad + 2.0943951);
	const double tint[3] = {tintR, tintG, tintB};

	RgbaColor out;
	out.a = c.a;
	for (int i = 0; i < 3; ++i)
	{
		double v = std::pow(clampD(ch[i], 0.0, 1.0), invGamma);
		v = clampD(v + toneShift, 0.0, 1.0);
		if (sat > 0.001)
		{
			v = clampD(v * (1.0 - sat * 0.35) + tint[i] * (sat * 0.35), 0.0, 1.0);
		}
		const auto byteVal = static_cast<std::uint8_t>(std::llround(v * 255.0));
		if (i == 0) { out.r = byteVal; }
		else if (i == 1) { out.g = byteVal; }
		else { out.b = byteVal; }
	}
	return out;
}

void ThemeTweaker::setActiveMode(ActiveThemeMode mode)
{
	if (m_activeMode == mode) { return; }
	m_activeMode = mode;
	notifyListeners();
}

RgbaColor ThemeTweaker::resolvedColor(const std::string& token) const
{
	if (m_activeMode == ActiveThemeMode::PerElement)
	{
		// TG-style: exact per-element color ONLY (ignores FL-style global macros)
		return rawColor(token);
	}
	// FL-style Global mode: compute from base preset palette + global macro sliders ONLY
	auto it = m_basePresetColors.find(token);
	const RgbaColor base = (it != m_basePresetColors.end()) ? it->second : rawColor(token);
	RgbaColor c = applyGlobalAdjust(base, m_state.adjust);
	// Apply additional FL-style macro sliders (brightness / contrast / textContrast / metersTint)
	const bool isText = (token.find("text.") == 0);
	const bool isMeter = (token.find("meter.") == 0);
	const double bright = std::clamp(m_state.adjust.brightness, -1.0, 1.0) * 60.0;
	const double ctr = 1.0 + std::clamp(m_state.adjust.contrast + (isText ? m_state.adjust.textContrast : 0.0), -0.9, 1.5);
	const double satBoost = 1.0 + std::clamp(m_state.adjust.saturation, -1.0, 1.0);
	const double lum = 0.299 * c.r + 0.587 * c.g + 0.114 * c.b;
	auto chan = [&](double v) -> std::uint8_t {
		v = lum + (v - lum) * satBoost;
		v = (v - 128.0) * ctr + 128.0 + bright;
		return static_cast<std::uint8_t>(std::clamp(v, 0.0, 255.0));
	};
	double r = static_cast<double>(c.r);
	double g = static_cast<double>(c.g);
	double b = static_cast<double>(c.b);
	if (isMeter && std::abs(m_state.adjust.metersTint) > 1e-6)
	{
		const double mt = std::clamp(m_state.adjust.metersTint, -1.0, 1.0) * 45.0;
		r += mt;
		b -= mt;
	}
	c.r = chan(r);
	c.g = chan(g);
	c.b = chan(b);
	return c;
}

bool ThemeTweaker::setColorToken(const std::string& token, const RgbaColor& color, bool recordUndo)
{
	if (token.empty()) { return false; }
	if (recordUndo) { pushUndo(); }
	m_state.colors[token] = color;
	notifyListeners();
	return true;
}

bool ThemeTweaker::resetColorToken(const std::string& token)
{
	auto it = m_defaultState.colors.find(token);
	if (it == m_defaultState.colors.end()) { return false; }
	pushUndo();
	m_state.colors[token] = it->second;
	notifyListeners();
	return true;
}

void ThemeTweaker::setGlobalAdjust(const GlobalColorAdjust& adj, bool recordUndo)
{
	if (recordUndo) { pushUndo(); }
	m_state.adjust.gamma = clampD(adj.gamma, 0.5, 2.0);
	m_state.adjust.highlights = clampD(adj.highlights, -1.0, 1.0);
	m_state.adjust.midtones = clampD(adj.midtones, -1.0, 1.0);
	m_state.adjust.shadows = clampD(adj.shadows, -1.0, 1.0);
	m_state.adjust.tintHueDeg = std::fmod(std::max(0.0, adj.tintHueDeg), 360.0);
	m_state.adjust.tintSat = clampD(adj.tintSat, 0.0, 1.0);
	notifyListeners();
}

bool ThemeTweaker::setFontSlot(const std::string& slot, const FontSlot& font, bool recordUndo)
{
	if (slot.empty()) { return false; }
	if (recordUndo) { pushUndo(); }
	m_state.fonts[slot] = font;
	notifyListeners();
	return true;
}

FontSlot ThemeTweaker::fontSlot(const std::string& slot) const
{
	auto it = m_state.fonts.find(slot);
	return (it != m_state.fonts.end()) ? it->second : FontSlot{};
}

void ThemeTweaker::setLayout(const ThemeLayoutParams& layout, bool recordUndo)
{
	if (recordUndo) { pushUndo(); }
	m_state.layout = layout;
	m_state.layout.tcp.headerWidthPx = std::clamp(m_state.layout.tcp.headerWidthPx, 96, 360);
	m_state.layout.mcp.stripWidthPx = std::clamp(m_state.layout.mcp.stripWidthPx, 48, 160);
	m_state.layout.clipHeaderHeightPx = std::clamp(m_state.layout.clipHeaderHeightPx, 10, 28);
	m_state.layout.gridLineOpacity = clampD(m_state.layout.gridLineOpacity, 0.0, 1.0);
	m_state.layout.clipBodyOpacity = clampD(m_state.layout.clipBodyOpacity, 0.0, 1.0);
	m_state.layout.scrollbarThicknessPx = std::clamp(m_state.layout.scrollbarThicknessPx, 6, 20);
	m_state.layout.uiScalePercent = std::clamp(m_state.layout.uiScalePercent, 75, 200);
	notifyListeners();
}

void ThemeTweaker::setThemeName(const std::string& name)
{
	if (!name.empty()) { m_state.name = name; }
}

void ThemeTweaker::pushUndo()
{
	m_undoStack.push_back(m_state);
	if (m_undoStack.size() > 64)
	{
		m_undoStack.erase(m_undoStack.begin());
	}
	m_redoStack.clear();
}

bool ThemeTweaker::undo()
{
	if (m_undoStack.empty()) { return false; }
	m_redoStack.push_back(m_state);
	m_state = m_undoStack.back();
	m_undoStack.pop_back();
	notifyListeners();
	return true;
}

bool ThemeTweaker::redo()
{
	if (m_redoStack.empty()) { return false; }
	m_undoStack.push_back(m_state);
	m_state = m_redoStack.back();
	m_redoStack.pop_back();
	notifyListeners();
	return true;
}

std::string ThemeTweaker::exportIni() const
{
	std::ostringstream oss;
	oss << "[meta]\n";
	oss << "name=" << m_state.name << "\n";
	oss << "activeMode=" << static_cast<int>(m_activeMode) << "\n";
	oss << "version=1\n\n";

	oss << "[adjust]\n";
	oss << std::fixed << std::setprecision(4);
	oss << "gamma=" << m_state.adjust.gamma << "\n";
	oss << "highlights=" << m_state.adjust.highlights << "\n";
	oss << "midtones=" << m_state.adjust.midtones << "\n";
	oss << "shadows=" << m_state.adjust.shadows << "\n";
	oss << "tintHueDeg=" << m_state.adjust.tintHueDeg << "\n";
	oss << "tintSat=" << m_state.adjust.tintSat << "\n\n";

	oss << "[layout]\n";
	oss << "tcp.headerWidthPx=" << m_state.layout.tcp.headerWidthPx << "\n";
	oss << "tcp.showMute=" << (m_state.layout.tcp.showMute ? 1 : 0) << "\n";
	oss << "tcp.showSolo=" << (m_state.layout.tcp.showSolo ? 1 : 0) << "\n";
	oss << "tcp.showPan=" << (m_state.layout.tcp.showPan ? 1 : 0) << "\n";
	oss << "tcp.showVol=" << (m_state.layout.tcp.showVol ? 1 : 0) << "\n";
	oss << "tcp.showFx=" << (m_state.layout.tcp.showFx ? 1 : 0) << "\n";
	oss << "tcp.showSend=" << (m_state.layout.tcp.showSend ? 1 : 0) << "\n";
	oss << "tcp.showLock=" << (m_state.layout.tcp.showLock ? 1 : 0) << "\n";
	oss << "mcp.stripWidthPx=" << m_state.layout.mcp.stripWidthPx << "\n";
	oss << "mcp.compactMode=" << (m_state.layout.mcp.compactMode ? 1 : 0) << "\n";
	oss << "mcp.showMeters=" << (m_state.layout.mcp.showMeters ? 1 : 0) << "\n";
	oss << "mcp.showSends=" << (m_state.layout.mcp.showSends ? 1 : 0) << "\n";
	oss << "mcp.showFxSlots=" << (m_state.layout.mcp.showFxSlots ? 1 : 0) << "\n";
	oss << "clipHeaderHeightPx=" << m_state.layout.clipHeaderHeightPx << "\n";
	oss << "gridLineOpacity=" << m_state.layout.gridLineOpacity << "\n";
	oss << "clipBodyOpacity=" << m_state.layout.clipBodyOpacity << "\n";
	oss << "scrollbarThicknessPx=" << m_state.layout.scrollbarThicknessPx << "\n";
	oss << "uiScalePercent=" << m_state.layout.uiScalePercent << "\n\n";

	oss << "[colors]\n";
	for (const auto& kv : m_state.colors)
	{
		oss << kv.first << "=" << kv.second.toHex(true) << "\n";
	}
	oss << "\n[fonts]\n";
	for (const auto& kv : m_state.fonts)
	{
		oss << kv.first << "=" << kv.second.family << "|" << kv.second.sizePx << "|" << (kv.second.bold ? 1 : 0) << "\n";
	}
	return oss.str();
}

bool ThemeTweaker::importIni(const std::string& iniText)
{
	std::istringstream iss(iniText);
	std::string line;
	std::string section;
	ThemeState next = m_defaultState;
	bool sawMeta = false;

	while (std::getline(iss, line))
	{
		line = trim(line);
		if (line.empty() || line[0] == ';' || line[0] == '#') { continue; }
		if (line.front() == '[' && line.back() == ']')
		{
			section = toLower(trim(line.substr(1, line.size() - 2)));
			if (section == "meta") { sawMeta = true; }
			continue;
		}
		const std::size_t eq = line.find('=');
		if (eq == std::string::npos) { continue; }
		const std::string key = trim(line.substr(0, eq));
		const std::string val = trim(line.substr(eq + 1));

		if (section == "meta" && key == "name") { next.name = val; }
		else if (section == "meta" && key == "activeMode") { m_activeMode = (std::stoi(val) != 0) ? ActiveThemeMode::PerElement : ActiveThemeMode::Global; }
		else if (section == "adjust")
		{
			if (key == "gamma") { next.adjust.gamma = clampD(std::stod(val), 0.5, 2.0); }
			else if (key == "highlights") { next.adjust.highlights = clampD(std::stod(val), -1.0, 1.0); }
			else if (key == "midtones") { next.adjust.midtones = clampD(std::stod(val), -1.0, 1.0); }
			else if (key == "shadows") { next.adjust.shadows = clampD(std::stod(val), -1.0, 1.0); }
			else if (key == "tintHueDeg") { next.adjust.tintHueDeg = std::stod(val); }
			else if (key == "tintSat") { next.adjust.tintSat = clampD(std::stod(val), 0.0, 1.0); }
		}
		else if (section == "layout")
		{
			if (key == "tcp.headerWidthPx") { next.layout.tcp.headerWidthPx = std::stoi(val); }
			else if (key == "tcp.showMute") { next.layout.tcp.showMute = (std::stoi(val) != 0); }
			else if (key == "tcp.showSolo") { next.layout.tcp.showSolo = (std::stoi(val) != 0); }
			else if (key == "tcp.showPan") { next.layout.tcp.showPan = (std::stoi(val) != 0); }
			else if (key == "tcp.showVol") { next.layout.tcp.showVol = (std::stoi(val) != 0); }
			else if (key == "tcp.showFx") { next.layout.tcp.showFx = (std::stoi(val) != 0); }
			else if (key == "tcp.showSend") { next.layout.tcp.showSend = (std::stoi(val) != 0); }
			else if (key == "tcp.showLock") { next.layout.tcp.showLock = (std::stoi(val) != 0); }
			else if (key == "mcp.stripWidthPx") { next.layout.mcp.stripWidthPx = std::stoi(val); }
			else if (key == "mcp.compactMode") { next.layout.mcp.compactMode = (std::stoi(val) != 0); }
			else if (key == "mcp.showMeters") { next.layout.mcp.showMeters = (std::stoi(val) != 0); }
			else if (key == "mcp.showSends") { next.layout.mcp.showSends = (std::stoi(val) != 0); }
			else if (key == "mcp.showFxSlots") { next.layout.mcp.showFxSlots = (std::stoi(val) != 0); }
			else if (key == "clipHeaderHeightPx") { next.layout.clipHeaderHeightPx = std::stoi(val); }
			else if (key == "gridLineOpacity") { next.layout.gridLineOpacity = clampD(std::stod(val), 0.0, 1.0); }
			else if (key == "clipBodyOpacity") { next.layout.clipBodyOpacity = clampD(std::stod(val), 0.0, 1.0); }
			else if (key == "scrollbarThicknessPx") { next.layout.scrollbarThicknessPx = std::stoi(val); }
			else if (key == "uiScalePercent") { next.layout.uiScalePercent = std::stoi(val); }
		}
		else if (section == "colors")
		{
			RgbaColor c;
			if (RgbaColor::fromHex(val, c)) { next.colors[key] = c; }
		}
		else if (section == "fonts")
		{
			const std::size_t p1 = val.find('|');
			const std::size_t p2 = (p1 != std::string::npos) ? val.find('|', p1 + 1) : std::string::npos;
			if (p1 != std::string::npos && p2 != std::string::npos)
			{
				FontSlot fs;
				fs.family = val.substr(0, p1);
				fs.sizePx = std::clamp(std::stoi(val.substr(p1 + 1, p2 - p1 - 1)), 7, 36);
				fs.bold = (std::stoi(val.substr(p2 + 1)) != 0);
				next.fonts[key] = fs;
			}
		}
	}

	if (!sawMeta) { return false; }
	pushUndo();
	m_state = std::move(next);
	notifyListeners();
	return true;
}

std::size_t ThemeTweaker::addChangeListener(ChangeCallback cb)
{
	m_listeners.push_back(std::move(cb));
	return m_listeners.size() - 1;
}

void ThemeTweaker::clearListeners()
{
	m_listeners.clear();
}

ThemeState ThemeTweaker::makeCarbonAmberPreset()
{
	ThemeState s = makeObsidianStudioPreset();
	s.name = "Carbon Amber";
	s.colors["bg.window"] = hexOrDefault("#121214");
	s.colors["bg.panel"] = hexOrDefault("#1A1A1E");
	s.colors["bg.canvas"] = hexOrDefault("#101012");
	s.colors["accent.primary"] = hexOrDefault("#F59E0B");
	s.colors["accent.secondary"] = hexOrDefault("#FB7185");
	s.colors["spectralq4.spectrum"] = hexOrDefault("#F59E0B");
	s.colors["spectralq4.eq_curve"] = hexOrDefault("#FBBF24");
	s.colors["channelrack.step_active_glow"] = hexOrDefault("#F59E0B");
	s.colors["builtins.knob_arc"] = hexOrDefault("#F59E0B");
	s.colors["builtins.lcd_text"] = hexOrDefault("#FBBF24");
	s.colors["builtins.tab_active"] = hexOrDefault("#F59E0B");
	return s;
}

void ThemeTweaker::notifyListeners()
{
	for (const auto& cb : m_listeners)
	{
		if (cb) { cb(m_state); }
	}
}


std::vector<std::string> ThemeTweaker::supportedModuleNames()
{
	return {
		"WindowWorkspace",
		"PlaylistWidget",
		"ChannelRackWidget",
		"HybridAutomation",
		"ReaperFxChainDialog",
		"MediaBrowserWidget",
		"SpectralQ4Dialog",
		"PitchCraftDialog",
		"StudioSamplerDialog",
		"MidiSketchDialog",
		"BuiltinPlugins"
	};
}

std::string ThemeTweaker::buildGlobalQss() const
{
	const auto hex = [this](const std::string& tok) {
		return resolvedColor(tok).toHex(false);
	};
	const FontSlot uiFont = fontSlot("ui.main");
	std::ostringstream oss;
	oss << "QWidget { background-color: " << hex("bg.window")
	    << "; color: " << hex("text.primary")
	    << "; font-family: '" << uiFont.family << "'; font-size: " << uiFont.sizePx << "px; }\n"
	    << "QDialog { background-color: " << hex("bg.window") << "; color: " << hex("text.primary") << "; }\n"
	    << "QMenu { background-color: " << hex("automation.menu_bg")
	    << "; color: " << hex("text.primary")
	    << "; border: 1px solid " << hex("automation.menu_border") << "; }\n"
	    << "QMenu::item:selected { background-color: " << hex("automation.menu_hover")
	    << "; color: #FFFFFF; }\n"
	    << "QLineEdit, QListWidget { background-color: " << hex("bg.panel")
	    << "; color: " << hex("text.primary")
	    << "; border: 1px solid " << hex("border.default") << "; }\n"
	    << "QPushButton { background-color: " << hex("bg.panel")
	    << "; color: " << hex("text.primary")
	    << "; border: 1px solid " << hex("border.default") << "; padding: 4px 10px; }\n"
	    << "QPushButton:hover { border-color: " << hex("accent.primary") << "; }\n"
	    << "QScrollBar:vertical { width: " << m_state.layout.scrollbarThicknessPx
	    << "px; background: " << hex("bg.canvas") << "; }\n"
	    << "QScrollBar:horizontal { height: " << m_state.layout.scrollbarThicknessPx
	    << "px; background: " << hex("bg.canvas") << "; }\n"
	    << "QComboBox, QSpinBox, QDoubleSpinBox { background-color: " << hex("builtins.lcd_bg")
	    << "; color: " << hex("builtins.lcd_text")
	    << "; border: 1px solid " << hex("builtins.panel_border") << "; padding: 2px 6px; }\n"
	    << "QGroupBox { background-color: " << hex("builtins.panel_bg")
	    << "; border: 1px solid " << hex("builtins.groupbox_border")
	    << "; margin-top: 8px; padding-top: 6px; }\n"
	    << "QGroupBox::title { color: " << hex("text.primary") << "; subcontrol-origin: margin; left: 8px; }\n"
	    << "QTabWidget::pane { background-color: " << hex("builtins.panel_bg")
	    << "; border: 1px solid " << hex("builtins.panel_border") << "; }\n"
	    << "QTabBar::tab { background-color: " << hex("builtins.tab_bg")
	    << "; color: " << hex("text.muted") << "; padding: 5px 10px; border: 1px solid " << hex("builtins.panel_border") << "; }\n"
	    << "QTabBar::tab:selected { background-color: " << hex("builtins.panel_bg")
	    << "; color: " << hex("text.primary") << "; border-bottom: 2px solid " << hex("builtins.tab_active") << "; }\n"
	    << "QToolTip { background-color: " << hex("builtins.tooltip_bg")
	    << "; color: " << hex("builtins.tooltip_text")
	    << "; border: 1px solid " << hex("builtins.panel_border") << "; padding: 3px 6px; }\n"
	    << "QSlider::groove:horizontal, QSlider::groove:vertical { background: " << hex("builtins.fader_track")
	    << "; border: 1px solid " << hex("builtins.panel_border") << "; }\n"
	    << "QSlider::handle:horizontal, QSlider::handle:vertical { background: " << hex("builtins.fader_thumb")
	    << "; border: 1px solid " << hex("border.default") << "; }\n"
	    << "QProgressBar { background-color: " << hex("builtins.lcd_bg")
	    << "; border: 1px solid " << hex("builtins.panel_border") << "; }\n"
	    << "QProgressBar::chunk { background-color: " << hex("meter.green") << "; }\n";
	return oss.str();
}

std::string ThemeTweaker::moduleStyleSheet(const std::string& moduleName) const
{
	const auto hex = [this](const std::string& tok) {
		return resolvedColor(tok).toHex(false);
	};
	std::ostringstream oss;
	if (moduleName == "PlaylistWidget")
	{
		oss << "QWidget { background-color: " << hex("playlist.bg")
		    << "; color: " << hex("text.primary") << "; }\n"
		    << "QListWidget { background-color: " << hex("bg.panel")
		    << "; border: 1px solid " << hex("playlist.grid") << "; }\n"
		    << "QPushButton:checked { background-color: " << hex("playlist.clip_pattern_header")
		    << "; color: #111318; }\n";
	}
	else if (moduleName == "ChannelRackWidget")
	{
		oss << "QWidget { background-color: " << hex("bg.window")
		    << "; color: " << hex("text.primary") << "; }\n"
		    << "QPushButton[stepActive=\"true\"] { background-color: " << hex("channelrack.step_active_glow")
		    << "; border: 1px solid " << hex("accent.primary") << "; }\n"
		    << "QPushButton[beatGroup=\"A\"] { background-color: " << hex("channelrack.step_group_a") << "; }\n"
		    << "QPushButton[beatGroup=\"B\"] { background-color: " << hex("channelrack.step_group_b") << "; }\n";
	}
	else if (moduleName == "ReaperFxChainDialog")
	{
		oss << "QDialog { background-color: " << hex("bg.window") << "; color: " << hex("text.primary") << "; }\n"
		    << "QListWidget { background-color: " << hex("fxchain.slot_list_bg")
		    << "; border: 1px solid " << hex("border.default") << "; }\n"
		    << "QPushButton:checked { background-color: " << hex("fxchain.delta_accent") << "; color: #111318; }\n";
	}
	else if (moduleName == "MediaBrowserWidget")
	{
		oss << "QWidget { background-color: " << hex("bg.window") << "; color: " << hex("text.primary") << "; }\n"
		    << "QLineEdit { background-color: " << hex("mediabrowser.search_bg")
		    << "; border: 1px solid " << hex("border.default") << "; }\n"
		    << "QPushButton { background-color: " << hex("mediabrowser.filter_chip") << "; }\n";
	}
	else if (moduleName == "SpectralQ4Dialog")
	{
		oss << "QDialog, QWidget { background-color: " << hex("spectralq4.canvas_bg")
		    << "; color: " << hex("text.primary") << "; }\n"
		    << "QFrame { background-color: " << hex("spectralq4.hud_panel")
		    << "; border: 1px solid " << hex("spectralq4.grid") << "; }\n";
	}
	else if (moduleName == "PitchCraftDialog")
	{
		oss << "QDialog, QWidget { background-color: " << hex("pitchcraft.canvas_bg")
		    << "; color: " << hex("text.primary") << "; }\n"
		    << "QFrame { background-color: " << hex("pitchcraft.inspector_bar")
		    << "; border: 1px solid " << hex("border.default") << "; }\n";
	}
	else if (moduleName == "StudioSamplerDialog")
	{
		oss << "QDialog, QWidget { background-color: " << hex("sampler.waveform_bg")
		    << "; color: " << hex("text.primary") << "; }\n"
		    << "QPushButton:checked { background-color: " << hex("sampler.adsr_accent") << "; color: #111318; }\n";
	}
	else if (moduleName == "MidiSketchDialog")
	{
		oss << "QDialog, QWidget { background-color: " << hex("midisketch.bg")
		    << "; color: " << hex("text.primary") << "; }\n"
		    << "QPushButton:checked { background-color: " << hex("midisketch.accent") << "; color: #111318; }\n";
	}
	else if (moduleName == "BuiltinPlugins")
	{
		oss << "InstrumentPluginView, EffectControlDialog { background-color: " << hex("builtins.panel_bg")
		    << "; color: " << hex("text.primary")
		    << "; border: 1px solid " << hex("builtins.panel_border") << "; }\n"
		    << "Knob { background-color: " << hex("builtins.knob_body")
		    << "; border-color: " << hex("builtins.knob_arc")
		    << "; color: " << hex("builtins.knob_indicator") << "; }\n"
		    << "Fader { background-color: " << hex("builtins.fader_track")
		    << "; selection-background-color: " << hex("builtins.fader_thumb") << "; }\n"
		    << "LedCheckBox { background-color: " << hex("builtins.led_off") << "; }\n"
		    << "LedCheckBox:checked { background-color: " << hex("builtins.led_on") << "; }\n"
		    << "LcdSpinBox { background-color: " << hex("builtins.lcd_bg")
		    << "; color: " << hex("builtins.lcd_text")
		    << "; border: 1px solid " << hex("builtins.panel_border") << "; }\n";
	}
	else if (moduleName == "HybridAutomation")
	{
		oss << "QWidget { background-color: " << hex("automation.lane_bg") << "; color: " << hex("text.primary") << "; }\n"
		    << "QMenu { background-color: " << hex("automation.menu_bg")
		    << "; border: 1px solid " << hex("automation.menu_border") << "; }\n"
		    << "QMenu::item:selected { background-color: " << hex("automation.menu_hover") << "; }\n";
	}
	else
	{
		return buildGlobalQss();
	}
	return oss.str();
}

} // namespace lmms::studio

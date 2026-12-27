/*
 * theme_tweaker_unit_test.cpp - Strict standalone C++17 unit tests for:
 *   - ThemeTweaker (Reaper-style Theme Development Tweaker & Theme Adjuster)
 *   - PatternManager v2 (FL-style clip categories, unused detection, slice/slip/mute/pitch, tracks/folders)
 *
 * Pure ASCII; Windows 10 MSVC / MinGW-w64 safe.
 */

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include "PatternManager.h"
#include "ThemeTweaker.h"

#include <cassert>
#include <cmath>
#include <iostream>
#include <string>

namespace
{

void testThemePresetsAndTokens()
{
	using lmms::studio::RgbaColor;
	using lmms::studio::ThemeTweaker;

	ThemeTweaker tw;
	assert(tw.themeName() == "Obsidian Studio");
	const auto presets = ThemeTweaker::builtinPresetNames();
	assert(presets.size() == 4);

	const auto bgTok = tw.rawColor("bg.window");
	assert(bgTok.toHex(false) == "#14161A");

	const auto matches = tw.searchColorTokens("pitchcraft");
	assert(matches.size() >= 2);

	int notifyCount = 0;
	tw.addChangeListener([&notifyCount](const lmms::studio::ThemeState&) { ++notifyCount; });

	RgbaColor custom{0x12, 0x34, 0x56, 0xFF};
	assert(tw.setColorToken("accent.primary", custom));
	assert(tw.rawColor("accent.primary").toHex(false) == "#123456");
	assert(notifyCount == 1);

	assert(tw.resetColorToken("accent.primary"));
	assert(tw.rawColor("accent.primary").toHex(false) == "#2AD1C9");

	assert(tw.applyPreset("Midnight Cyan"));
	assert(tw.themeName() == "Midnight Cyan");
	assert(tw.applyPreset("Reaper Graphite"));
	assert(tw.themeName() == "Reaper Graphite");
	assert(!tw.applyPreset("NonExistent"));

	assert(tw.undo());
	assert(tw.themeName() == "Midnight Cyan");
	assert(tw.redo());
	assert(tw.themeName() == "Reaper Graphite");

	std::cout << "[PASS] 1. ThemeTweaker presets, tokens, search, listeners & Undo/Redo\n";
}

void testGlobalAdjustAndIniRoundTrip()
{
	using lmms::studio::FontSlot;
	using lmms::studio::GlobalColorAdjust;
	using lmms::studio::RgbaColor;
	using lmms::studio::ThemeLayoutParams;
	using lmms::studio::ThemeTweaker;

	ThemeTweaker tw;
	GlobalColorAdjust adj;
	adj.gamma = 1.4;
	adj.highlights = 0.25;
	adj.shadows = -0.1;
	adj.tintHueDeg = 180.0;
	adj.tintSat = 0.4;
	tw.setGlobalAdjust(adj);

	const RgbaColor raw = tw.rawColor("bg.panel");
	const RgbaColor res = tw.resolvedColor("bg.panel");
	assert(res.r != raw.r || res.g != raw.g || res.b != raw.b);

	FontSlot fs;
	fs.family = "Fira Code";
	fs.sizePx = 12;
	fs.bold = true;
	tw.setFontSlot("inspector.mono", fs);

	ThemeLayoutParams lay = tw.layout();
	lay.tcp.headerWidthPx = 210;
	lay.tcp.showFx = false;
	lay.mcp.stripWidthPx = 92;
	lay.mcp.compactMode = true;
	lay.clipBodyOpacity = 0.85;
	lay.uiScalePercent = 125;
	tw.setLayout(lay);

	const std::string ini = tw.exportIni();
	assert(ini.find("[colors]") != std::string::npos);
	assert(ini.find("[layout]") != std::string::npos);
	assert(ini.find("[adjust]") != std::string::npos);

	ThemeTweaker tw2;
	assert(tw2.importIni(ini));
	assert(tw2.layout().tcp.headerWidthPx == 210);
	assert(!tw2.layout().tcp.showFx);
	assert(tw2.layout().mcp.stripWidthPx == 92);
	assert(tw2.layout().mcp.compactMode);
	assert(std::abs(tw2.layout().clipBodyOpacity - 0.85) < 1e-3);
	assert(tw2.layout().uiScalePercent == 125);
	assert(tw2.fontSlot("inspector.mono").family == "Fira Code");
	assert(tw2.fontSlot("inspector.mono").bold);
	assert(std::abs(tw2.globalAdjust().gamma - 1.4) < 1e-3);

	std::cout << "[PASS] 2. Global gamma/tint math, TCP/MCP layout rules & .lmmsTheme INI round-trip\n";
}

void testPlaylistPatternManagerV2()
{
	using lmms::studio::PatternCategory;
	using lmms::studio::PatternManager;
	using lmms::studio::PlaylistSnapMode;
	using lmms::studio::PlaylistTool;
	using lmms::studio::StepData;

	PatternManager pm;
	const auto pat1 = pm.activePatternId();
	const auto aud1 = pm.createPatternWithCategory("Vocal Take", PatternCategory::Audio, 16, 0xF59E0B);
	const auto aut1 = pm.createPatternWithCategory("Cutoff Auto", PatternCategory::Automation, 16, 0xA78BFA);

	assert(pm.filteredPatterns(PatternCategory::Pattern).size() == 1);
	assert(pm.filteredPatterns(PatternCategory::Audio, "vocal").size() == 1);
	assert(pm.filteredPatterns(PatternCategory::Automation).size() == 1);

	// Unused-clip detection
	assert(!pm.isPatternUsedInPlaylist(aud1));
	const auto clip1 = pm.addClip(pat1, 1, 0.0, 2.0);
	const auto clipAud = pm.addClip(aud1, 2, 1.0, 4.0);
	assert(pm.isPatternUsedInPlaylist(pat1));
	assert(pm.isPatternUsedInPlaylist(aud1));
	assert(!pm.isPatternUsedInPlaylist(aut1));
	assert(pm.unusedPatternIds().size() == 1 && pm.unusedPatternIds()[0] == aut1);

	// Slice, Slip, Mute, Pitch
	const auto clipRight = pm.sliceClip(clipAud, 3.0);
	assert(clipRight != 0);
	assert(std::abs(pm.findClip(clipAud)->lengthBars - 2.0) < 1e-6);
	assert(std::abs(pm.findClip(clipRight)->slipOffsetBars - 2.0) < 1e-6);
	assert(pm.setClipMuted(clipRight, true));
	assert(pm.setClipPitch(clipRight, 3));
	assert(pm.findClip(clipRight)->muted && pm.findClip(clipRight)->pitchSemi == 3);

	// Make Unique
	const auto uniquePat = pm.makeUniqueClip(clip1);
	assert(uniquePat != 0 && uniquePat != pat1);
	assert(pm.findClip(clip1)->patternId == uniquePat);

	// Split by channel
	StepData active;
	active.active = true;
	pm.setStep(pat1, 10, 0, active);
	pm.setStep(pat1, 20, 4, active);
	const auto splits = pm.splitByChannel(pat1);
	assert(splits.size() == 2);

	// Track metadata & Reaper-style folders
	assert(pm.renameTrack(1, "Lead Vocals"));
	assert(pm.setTrackLocked(1, true));
	assert(pm.setTrackFolderDepth(2, 1));
	assert(pm.setTrackCollapsed(2, true));
	assert(pm.findTrack(1)->locked && pm.findTrack(2)->folderDepth == 1 && pm.findTrack(2)->collapsed);

	// Snap & Tool helpers
	assert(std::abs(PatternManager::snapBar(1.37, PlaylistSnapMode::Bar) - 1.0) < 1e-6);
	assert(std::abs(PatternManager::snapBar(1.37, PlaylistSnapMode::Beat) - 1.25) < 1e-6);
	assert(PatternManager::toolName(PlaylistTool::Slice) != nullptr);
	assert(PatternManager::categoryName(PatternCategory::Audio) != nullptr);

	// Serialization round-trip preserves category & clip edits
	const std::string data = pm.serialize();
	PatternManager pm2;
	assert(pm2.deserialize(data));
	assert(pm2.findPattern(aud1)->category == PatternCategory::Audio);
	assert(pm2.findClip(clipRight)->muted && pm2.findClip(clipRight)->pitchSemi == 3);

	std::cout << "[PASS] 3. PatternManager v2 (categories, unused, slice/slip/mute/pitch, Make Unique, Split by Channel, folders, snap)\n";
}

} // namespace

int main()
{
	testThemePresetsAndTokens();
	testGlobalAdjustAndIniRoundTrip();
	testPlaylistPatternManagerV2();

		// 4. Full module token coverage, strict mutual exclusion, live QSS, INI & listeners
	{
		using namespace lmms::studio;
		ThemeTweaker tw;
		const auto& tokens = tw.colorTokens();
		const std::vector<std::string> required = {
			"window.floating_header", "window.active_border", "window.snap_guide", "window.tab_bar",
			"playlist.bg", "playlist.grid", "playlist.track_odd", "playlist.track_even",
			"playlist.track_selected", "playlist.clip_pattern_header", "playlist.clip_audio_header",
			"playlist.clip_auto_header", "playlist.playhead", "playlist.razor_select",
			"channelrack.step_group_a", "channelrack.step_group_b", "channelrack.step_active_glow",
			"channelrack.mute_led", "channelrack.solo_led", "channelrack.graph_bar", "channelrack.graph_accent",
			"automation.lane_bg", "automation.lane_curve", "automation.lane_fill", "automation.active_dot",
			"automation.menu_bg", "automation.menu_hover", "automation.menu_border",
			"automation.clip_curve", "automation.clip_tension_handle",
			"fxchain.slot_list_bg", "fxchain.slot_enabled", "fxchain.slot_bypassed",
			"fxchain.wet_accent", "fxchain.delta_accent", "fxchain.cpu_meter", "fxchain.browser_row",
			"mediabrowser.search_bg", "mediabrowser.filter_chip", "mediabrowser.favorite_star", "mediabrowser.meta_tag",
			"spectralq4.canvas_bg", "spectralq4.grid", "spectralq4.fft_pre", "spectralq4.fft_post",
			"spectralq4.eq_curve", "spectralq4.dynamic_accent", "spectralq4.spectral_accent",
			"spectralq4.solo_accent", "spectralq4.hud_panel",
			"pitchcraft.canvas_bg", "pitchcraft.piano_ruler", "pitchcraft.scale_lane",
			"pitchcraft.blob_in_key", "pitchcraft.blob_off_key", "pitchcraft.blob_sibilant",
			"pitchcraft.inspector_bar", "pitchcraft.sound_editor_bar",
			"sampler.waveform_bg", "sampler.waveform_fill", "sampler.loop_overlay",
			"sampler.adsr_accent", "sampler.filter_accent",
			"midisketch.bg", "midisketch.accent", "midisketch.note_preview",
			"builtins.panel_bg", "builtins.panel_border", "builtins.knob_body",
			"builtins.knob_arc", "builtins.knob_indicator", "builtins.fader_track",
			"builtins.fader_thumb", "builtins.led_on", "builtins.led_off",
			"builtins.lcd_bg", "builtins.lcd_text", "builtins.tooltip_bg",
			"builtins.tooltip_text", "builtins.groupbox_border",
			"builtins.tab_bg", "builtins.tab_active"
		};
		for (const auto& k : required)
		{
			assert(tokens.count(k) == 1);
		}

		// Mutual exclusion: Global mode ignores per-element overrides
		const std::string baseBg = tw.resolvedColor("bg.window").toHex(false);
		tw.setActiveMode(ActiveThemeMode::Global);
		assert(tw.isGlobalMode() && !tw.isPerElementMode());
		tw.setColorToken("bg.window", RgbaColor{0xFF, 0x00, 0xAA, 0xFF});
		assert(tw.resolvedColor("bg.window").toHex(false) == baseBg);

		// Switching to PerElement ignores FL-style global macro sliders
		GlobalColorAdjust adj;
		adj.brightness = 0.8;
		adj.contrast = 0.5;
		adj.gamma = 1.5;
		tw.setGlobalAdjust(adj);
		tw.setActiveMode(ActiveThemeMode::PerElement);
		assert(tw.isPerElementMode() && !tw.isGlobalMode());
		assert(tw.resolvedColor("bg.window").toHex(false) == "#FF00AA");

		// Listener notification + live QSS for all supported modules
		int listenerCalls = 0;
		tw.addChangeListener([&](const ThemeState&) { ++listenerCalls; });
		tw.setActiveMode(ActiveThemeMode::Global);
		assert(listenerCalls >= 1);
		assert(!tw.buildGlobalQss().empty());
		for (const auto& mod : ThemeTweaker::supportedModuleNames())
		{
			assert(!tw.moduleStyleSheet(mod).empty());
		}

		// INI round-trip preserves activeMode + Carbon Amber preset + module tokens
		tw.setActiveMode(ActiveThemeMode::PerElement);
		tw.setColorToken("fxchain.delta_accent", RgbaColor{0x12, 0x34, 0x56, 0xFF});
		const std::string ini = tw.exportIni();
		ThemeTweaker tw2;
		assert(tw2.importIni(ini));
		assert(tw2.isPerElementMode());
		assert(tw2.resolvedColor("fxchain.delta_accent").toHex(false) == "#123456");
		assert(tw2.applyPreset("Carbon Amber"));
		std::cout << "[PASS] 4. Full module tokens, strict Global/PerElement mutual exclusion, QSS, INI & listeners\n";
	}

	// 5. Built-in LMMS plugins QSS coverage in both Global and PerElement modes
	{
		using namespace lmms::studio;
		ThemeTweaker tw;
		tw.setActiveMode(ActiveThemeMode::Global);
		const std::string gQss = tw.buildGlobalQss();
		assert(gQss.find("QComboBox") != std::string::npos);
		assert(gQss.find("QGroupBox") != std::string::npos);
		assert(gQss.find("QTabBar::tab:selected") != std::string::npos);
		assert(gQss.find("QToolTip") != std::string::npos);
		assert(gQss.find("QProgressBar") != std::string::npos);
		const std::string bGlobal = tw.moduleStyleSheet("BuiltinPlugins");
		assert(bGlobal.find("InstrumentPluginView") != std::string::npos);
		assert(bGlobal.find("EffectControlDialog") != std::string::npos);
		assert(bGlobal.find("Knob") != std::string::npos);
		assert(bGlobal.find("LcdSpinBox") != std::string::npos);

		// PerElement override must reflect in BuiltinPlugins QSS immediately
		tw.setActiveMode(ActiveThemeMode::PerElement);
		assert(tw.setColorToken("builtins.knob_arc", RgbaColor{0xAB, 0xCD, 0xEF, 0xFF}));
		const std::string bElem = tw.moduleStyleSheet("BuiltinPlugins");
		assert(bElem.find("#ABCDEF") != std::string::npos);

		// Switching back to Global ignores PerElement override
		tw.setActiveMode(ActiveThemeMode::Global);
		assert(tw.moduleStyleSheet("BuiltinPlugins").find("#ABCDEF") == std::string::npos);
		std::cout << "[PASS] 5. Built-in LMMS plugins tokens & QSS in both Global and PerElement modes\n";
	}

	std::cout << "ALL 5/5 ThemeTweaker & Playlist v2 C++17 unit test groups PASSED!\n";
	return 0;
}

/*
 * unified_preset_unit_test.cpp - Standalone C++17 unit tests for UnifiedPreset (.lmx)
 *
 * Tests:
 *   1. Escaping & unescaping of special characters (\, \n, \r, =, ;, #, ,)
 *   2. Plugin .lmx round-trip (SpectralQ4, PitchCraft, StudioSampler, MidiSketch, generic)
 *   3. MixerChannel .lmx round-trip (with sends, sidechain offset & linked FX chain)
 *   4. FxChain .lmx round-trip (via UnifiedPreset & ReaperFxChain::saveChainLmx/loadChainLmx)
 *   5. Auto-detection, mismatch rejection & corrupt/malformed input error handling
 *   6. MediaBrowserCore .lmx preset recognition & header metadata indexing
 *
 * Pure ASCII; Windows 10 MSVC / MinGW-w64 safe.
 */

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include "FlexibleRouting.h"
#include "MediaBrowser.h"
#include "ReaperFxChain.h"
#include "UnifiedPreset.h"

#include <cassert>
#include <cmath>
#include <iostream>
#include <map>
#include <string>
#include <vector>

namespace
{

void testEscapingRoundTrip()
{
	using lmms::studio::UnifiedPreset;

	const std::string raw = "Line1=val; #comment\nLine2\\end\rTag,One";
	const std::string esc = UnifiedPreset::escapeValue(raw);
	assert(esc.find('\n') == std::string::npos);
	assert(esc.find('\r') == std::string::npos);
	assert(UnifiedPreset::unescapeValue(esc) == raw);
	assert(UnifiedPreset::isLmxPath("presets/Vocal_Lead.lmx"));
	assert(UnifiedPreset::isLmxPath("C:\\LMMS\\MIX.LMX"));
	assert(!UnifiedPreset::isLmxPath("presets/lead.xpf"));

	std::cout << "[PASS] 1. UnifiedPreset escaping/unescaping & .lmx path detection\n";
}

void testPluginRoundTrip()
{
	using namespace lmms::studio;

	const std::vector<std::string> targets = {
		"SpectralQ4", "PitchCraft", "StudioSampler", "MidiSketch", "tripleoscillator"
	};

	for (const auto& target : targets)
	{
		std::map<std::string, std::string> params;
		params["mix"] = "0.75";
		params["note=label"] = "Warm; #lead\nline2\\ok";
		params["mode"] = "LinearPhase";

		const std::string lmx = UnifiedPreset::savePluginParams(
			target, target + " Preset", params, "M46", {"vocal", "dark=warm", "lead"});

		std::map<std::string, std::string> loaded;
		std::string err;
		UnifiedPresetHeader hdr;
		assert(UnifiedPreset::loadPluginParams(lmx, target, loaded, &err, &hdr));
		assert(err.empty());
		assert(hdr.kind == PresetKind::Plugin);
		assert(hdr.target == target);
		assert(hdr.author == "M46");
		assert(hdr.tags.size() == 3);
		assert(hdr.tags[1] == "dark=warm");
		assert(loaded["mix"] == "0.75");
		assert(loaded["note=label"] == "Warm; #lead\nline2\\ok");
		assert(loaded["mode"] == "LinearPhase");
	}

	// Target mismatch error
	const std::string sq4 = UnifiedPreset::savePluginParams("SpectralQ4", "Test", {{"gain", "1.0"}});
	std::map<std::string, std::string> out;
	std::string err;
	assert(!UnifiedPreset::loadPluginParams(sq4, "PitchCraft", out, &err));
	assert(err.find("Target mismatch") != std::string::npos);

	std::cout << "[PASS] 2. Plugin .lmx round-trip (SpectralQ4, PitchCraft, StudioSampler, MidiSketch, generic)\n";
}

void testMixerChannelRoundTrip()
{
	using namespace lmms::studio;

	MixerChannel ch;
	ch.id = 3;
	ch.name = "Lead Vocal = Main";
	ch.colorRgb = 0xE2703Au;
	ch.muted = true;
	ch.solo = false;
	ch.soloSafe = true;
	ch.volume = 0.82f;
	ch.pan = -0.15f;
	ch.stereoWidth = 1.25f;
	ch.panLaw = PanLaw::BalancedMinus4_5dB;

	TrackSend s1;
	s1.destTrackId = 7;
	s1.tap = SendTapPoint::PostFx;
	s1.gain = 0.65f;
	s1.pan = 0.1f;
	s1.srcChannelOffset = 0;
	s1.dstChannelOffset = 2; // sidechain 3/4
	s1.muted = false;

	ReaperFxChain fx;
	const auto id1 = fx.addFx(ch.id, "spectralq4", "SpectralQ4", "Built-in", "LMMS");
	fx.setFxWetPercent(ch.id, id1, 80.0f);
	fx.setFxParam(ch.id, id1, "band1.gain", 0.62f);

	UnifiedPresetHeader hdr;
	hdr.name = "Vocal Strip";
	hdr.author = "M46";
	hdr.tags = {"vocal", "chain"};

	const std::string lmx = UnifiedPreset::serializeMixerChannel(hdr, ch, {s1}, &fx);
	const LmxLoadResult res = UnifiedPreset::deserialize(lmx); // auto-detect kind
	assert(res.ok);
	assert(res.header.kind == PresetKind::MixerChannel);
	assert(res.header.target == "mixer");

	MixerChannel ch2;
	ch2.id = 9;
	std::vector<TrackSend> sends2;
	ReaperFxChain fx2;
	assert(UnifiedPreset::applyMixerChannel(res, ch2, &sends2, &fx2));
	assert(ch2.name == "Lead Vocal = Main");
	assert(ch2.muted && ch2.soloSafe && !ch2.solo);
	assert(std::abs(ch2.volume - 0.82f) < 1e-4f);
	assert(std::abs(ch2.pan - (-0.15f)) < 1e-4f);
	assert(std::abs(ch2.stereoWidth - 1.25f) < 1e-4f);
	assert(ch2.panLaw == PanLaw::BalancedMinus4_5dB);
	assert(sends2.size() == 1 && sends2[0].dstChannelOffset == 2 && sends2[0].destTrackId == 7);
	assert(fx2.slotsForChannel(ch2.id).size() == 1);
	assert(std::abs(fx2.slotsForChannel(ch2.id)[0].wetPercent - 80.0f) < 1e-4f);

	std::cout << "[PASS] 3. MixerChannel .lmx round-trip (levels, pan law, sidechain send & linked FX chain)\n";
}

void testFxChainLmxAdapter()
{
	using namespace lmms::studio;

	ReaperFxChain chain;
	const std::uint32_t chId = 1;
	const auto eq = chain.addFx(chId, "spectralq4", "SpectralQ4", "Built-in", "LMMS");
	const auto comp = chain.addFx(chId, "comp", "Bus Comp", "VST3", "Studio");
	chain.setFxWetPercent(chId, eq, 65.0f);
	chain.setFxDeltaSolo(chId, eq, true);
	chain.setFxBypassed(chId, comp, true);
	chain.setFxParam(chId, eq, "lowcut", 0.25f);
	chain.setChainBypassed(chId, false);

	FxPinRouting sc;
	sc.configureSidechain34();
	chain.setFxPinRouting(chId, comp, sc);

	const std::string lmx = chain.saveChainLmx(chId, "Vocal Chain", "M46", {"vocal", "bus"});

	ReaperFxChain chain2;
	std::string name;
	std::string err;
	assert(chain2.loadChainLmx(5, lmx, &name, &err));
	assert(err.empty());
	assert(name == "Vocal Chain");
	const auto& slots = chain2.slotsForChannel(5);
	assert(slots.size() == 2);
	assert(slots[0].pluginId == "spectralq4" && slots[0].deltaSolo && std::abs(slots[0].wetPercent - 65.0f) < 1e-4f);
	assert(slots[0].params.count("lowcut") == 1 && std::abs(slots[0].params.at("lowcut") - 0.25f) < 1e-4f);
	assert(slots[1].bypassed && slots[1].pinRouting.usesSidechain34());

	// Legacy INI helper still works side-by-side
	const std::string legacyIni = chain.saveChainPreset(chId, "Legacy Vocal");
	ReaperFxChain chain3;
	std::string legacyName;
	assert(chain3.loadChainPreset(2, legacyIni, &legacyName));
	assert(legacyName == "Legacy Vocal" && chain3.slotsForChannel(2).size() == 2);

	std::cout << "[PASS] 4. ReaperFxChain .lmx adapter (round-trip, wet/dry, delta, pins, legacy INI intact)\n";
}

void testErrorHandlingAndAutoDetect()
{
	using namespace lmms::studio;

	// Missing header
	auto r1 = UnifiedPreset::deserialize("garbage without header\nfoo=bar");
	assert(!r1.ok && !r1.error.empty());

	// Bad format tag
	auto r2 = UnifiedPreset::deserialize("[LMX]\nformat=WRONG\nversion=1\nkind=Plugin\n");
	assert(!r2.ok && r2.error.find("Invalid LMX format") != std::string::npos);

	// Unsupported future version
	auto r3 = UnifiedPreset::deserialize("[LMX]\nformat=LMX\nversion=99\nkind=Plugin\n");
	assert(!r3.ok && r3.error.find("Unsupported LMX version") != std::string::npos);

	// Kind mismatch
	const std::string p = UnifiedPreset::savePluginParams("PitchCraft", "Tune", {{"speed", "0.5"}});
	auto r4 = UnifiedPreset::deserialize(p, PresetKind::FxChain);
	assert(!r4.ok && r4.error.find("kind mismatch") != std::string::npos);

	// Malformed line inside body
	auto r5 = UnifiedPreset::deserialize("[LMX]\nformat=LMX\nversion=1\nkind=Plugin\n[Params]\nno_equals_here\n");
	assert(!r5.ok && r5.error.find("Malformed line") != std::string::npos);

	// Corrupt float in mixer section
	auto r6 = UnifiedPreset::deserialize("[LMX]\nformat=LMX\nversion=1\nkind=MixerChannel\n[MixerChannel]\nvolume=not_a_float\n");
	assert(!r6.ok && r6.error.find("Invalid mixer volume") != std::string::npos);

	std::cout << "[PASS] 5. Error handling & strict validation on corrupt/mismatched .lmx files\n";
}

void testMediaBrowserLmxIndexing()
{
	using namespace lmms::studio;

	MediaBrowserCore browser;
	assert(MediaBrowserCore::detectTypeFromPath("Presets/Warm_EQ.lmx") == MediaItemType::Preset);
	browser.addFromPath("Presets/Warm_EQ.lmx", {"eq"});

	const std::string lmx = UnifiedPreset::savePluginParams(
		"SpectralQ4", "Airy Vocal EQ", {{"air", "0.8"}}, "M46", {"vocal", "master"});
	assert(browser.addLmxFromText("Presets/Airy_Vocal_EQ.lmx", lmx, {"studio"}));

	MediaFilter f;
	f.filterByType = true;
	f.type = MediaItemType::Preset;
	const auto presets = browser.queryEntries(f);
	assert(presets.size() == 2);
	assert(presets[1].name == "Airy Vocal EQ");
	assert(presets[1].meta.presetKind == "Plugin");
	assert(presets[1].meta.presetTarget == "SpectralQ4");

	std::cout << "[PASS] 6. MediaBrowserCore .lmx preset filter recognition & metadata indexing\n";
}

} // namespace

int main()
{
	testEscapingRoundTrip();
	testPluginRoundTrip();
	testMixerChannelRoundTrip();
	testFxChainLmxAdapter();
	testErrorHandlingAndAutoDetect();
	testMediaBrowserLmxIndexing();
	std::cout << "ALL 6/6 UnifiedPreset (.lmx) C++17 unit test groups PASSED!\n";
	return 0;
}

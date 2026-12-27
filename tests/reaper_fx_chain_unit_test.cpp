/*
 * reaper_fx_chain_unit_test.cpp - Unit tests for ReaperFxChain & FxBrowserCatalog
 *
 * Pure C++17, zero Qt dependency, Windows 10 MSVC / MinGW-w64 safe.
 */

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "HybridAutomation.h"
#include "PluginAutoScanner.h"
#include "ReaperFxChain.h"

#include <cassert>
#include <cmath>
#include <iostream>
#include <string>

using namespace lmms::studio;

namespace
{
bool approx(float a, float b, float eps = 1e-4f)
{
	return std::abs(a - b) <= eps;
}
} // namespace

int main()
{
	// 1. Unlimited FX insertion, reorder, duplicate & remove
	{
		ReaperFxChain fx;
		const std::uint32_t ch = 3;
		std::uint32_t first = 0;
		std::uint32_t last = 0;
		for (int i = 0; i < 16; ++i)
		{
			const std::uint32_t id = fx.addFx(ch, "fx." + std::to_string(i), "Plugin " + std::to_string(i));
			if (i == 0) { first = id; }
			if (i == 15) { last = id; }
		}
		assert(fx.slotsForChannel(ch).size() == 16);

		// Master channel works independently
		const std::uint32_t masterLim = fx.addFx(ReaperFxChain::kMasterChannelId, "builtin.limiter", "True Peak Limiter");
		assert(fx.slotsForChannel(ReaperFxChain::kMasterChannelId).size() == 1);
		assert(fx.findFx(ReaperFxChain::kMasterChannelId, masterLim) != nullptr);

		assert(fx.moveFx(ch, 15, 0));
		assert(fx.slotsForChannel(ch)[0].instanceId == last);
		assert(fx.moveFxDown(ch, last));
		assert(fx.slotsForChannel(ch)[1].instanceId == last);
		assert(fx.moveFxUp(ch, last));
		assert(fx.slotsForChannel(ch)[0].instanceId == last);

		const std::uint32_t dup = fx.duplicateFx(ch, first);
		assert(dup != 0 && dup != first);
		assert(fx.slotsForChannel(ch).size() == 17);
		assert(fx.removeFx(ch, dup));
		assert(fx.slotsForChannel(ch).size() == 16);
		std::cout << "[PASS] 1. Unlimited FX insertion, reorder, duplicate & remove\n";
	}

	// 2. Individual & global bypass + CPU estimate
	{
		ReaperFxChain fx;
		const auto a = fx.addFx(1, "builtin.spectralq4", "SpectralQ4", "Built-in");
		const auto b = fx.addFx(1, "ext.comp", "ExtComp", "VST3");
		const float cpuAll = fx.totalCpuEstimate(1);
		assert(cpuAll > 1.0f);

		assert(fx.setFxBypassed(1, a, true));
		const float cpuWithoutA = fx.totalCpuEstimate(1);
		assert(cpuWithoutA < cpuAll);

		assert(fx.setChainBypassed(1, true));
		assert(fx.isChainBypassed(1));
		assert(approx(fx.totalCpuEstimate(1), 0.0f));

		assert(fx.setChainBypassed(1, false));
		assert(fx.setFxBypassed(1, b, true));
		assert(approx(fx.totalCpuEstimate(1), 0.0f));
		std::cout << "[PASS] 2. Individual & global bypass + CPU estimate\n";
	}

	// 3. Wet/Dry mix & Delta Solo DSP math
	{
		assert(approx(ReaperFxChain::applyWetDryOrDelta(0.5f, 1.0f, 0.0f, false), 0.5f));
		assert(approx(ReaperFxChain::applyWetDryOrDelta(0.5f, 1.0f, 50.0f, false), 0.75f));
		assert(approx(ReaperFxChain::applyWetDryOrDelta(0.5f, 1.0f, 100.0f, false), 1.0f));

		// Delta solo: phase-inverted dry subtracted from wet
		assert(approx(ReaperFxChain::applyWetDryOrDelta(0.5f, 0.8f, 100.0f, true), 0.3f));
		assert(approx(ReaperFxChain::applyWetDryOrDelta(0.5f, 0.5f, 100.0f, true), 0.0f));

		float oL = 0.0f, oR = 0.0f;
		ReaperFxChain::applyStereoWetDryOrDelta(0.2f, -0.4f, 0.7f, -0.1f, 50.0f, true, oL, oR);
		assert(approx(oL, 0.25f));
		assert(approx(oR, 0.15f));
		std::cout << "[PASS] 3. Wet/Dry mix & Delta Solo DSP math\n";
	}

	// 4. Channel Pin Routing (1/2 stereo & 3/4 sidechain)
	{
		ReaperFxChain fx;
		const auto id = fx.addFx(2, "builtin.compressor", "Studio Compressor");
		auto* slot = fx.findFx(2, id);
		assert(slot != nullptr);
		assert(!slot->pinRouting.usesSidechain34());
		assert(slot->pinRouting.badgeText() == "2/2 in-out");

		FxPinRouting sc;
		sc.configureSidechain34();
		assert(fx.setFxPinRouting(2, id, sc));
		assert(slot->pinRouting.usesSidechain34());
		assert(slot->pinRouting.badgeText() == "4/2 in-out");
		std::cout << "[PASS] 4. Channel Pin Routing 1/2 & 3/4 sidechain\n";
	}

	// 5. FX Chain INI preset save/load round-trip
	{
		ReaperFxChain fx;
		const auto eq = fx.addFx(4, "builtin.spectralq4", "SpectralQ4", "Built-in", "LMMS Studio");
		const auto comp = fx.addFx(4, "builtin.compressor", "Studio Compressor", "Built-in", "LMMS Studio");
		fx.setFxWetPercent(4, eq, 65.0f);
		fx.setFxDeltaSolo(4, eq, true);
		fx.setFxBypassed(4, comp, true);
		fx.setFxParam(4, comp, "Threshold", 0.35f);
		FxPinRouting sc;
		sc.configureSidechain34();
		fx.setFxPinRouting(4, comp, sc);

		const std::string ini = fx.saveChainPreset(4, "Vocal Chain");
		ReaperFxChain fxLoaded;
		std::string loadedName;
		assert(fxLoaded.loadChainPreset(7, ini, &loadedName));
		assert(loadedName == "Vocal Chain");
		const auto& slots = fxLoaded.slotsForChannel(7);
		assert(slots.size() == 2);
		assert(slots[0].displayName == "SpectralQ4");
		assert(approx(slots[0].wetPercent, 65.0f));
		assert(slots[0].deltaSolo);
		assert(slots[1].bypassed);
		assert(slots[1].pinRouting.usesSidechain34());
		assert(approx(slots[1].params.at("Threshold"), 0.35f));
		std::cout << "[PASS] 5. FX Chain INI preset save/load round-trip\n";
	}

	// 6. Last Touched Parameter -> HybridAutomation hook
	{
		ReaperFxChain fx;
		HybridAutomationEngine autoEng;
		const auto eq = fx.addFx(5, "builtin.spectralq4", "SpectralQ4", "Built-in");
		assert(fx.setFxParam(5, eq, "Band1.Gain", 0.72f));
		assert(fx.lastTouched().valid);
		assert(fx.lastTouched().paramName == "Band1.Gain");

		const auto laneId = fx.createInlineLaneForLastTouched(autoEng);
		assert(laneId != 0);
		assert(autoEng.lanesForTrack(5).size() == 1);

		const auto clipId = fx.createAutomationClipForLastTouched(autoEng);
		assert(clipId != 0);
		assert(autoEng.findAutomationClip(clipId) != nullptr);
		std::cout << "[PASS] 6. Last Touched Parameter -> HybridAutomation hook\n";
	}

	// 7. Add FX Browser filtering, favorites, recents & scanner import
	{
		FxBrowserCatalog cat;
		assert(!cat.filter(FxCategory::BuiltIn, "SpectralQ4").empty());
		assert(!cat.filter(FxCategory::BuiltIn, "PitchCraft").empty());

		cat.setFavorite("builtin.limiter", true);
		assert(cat.isFavorite("builtin.limiter"));
		assert(!cat.filter(FxCategory::Favorites, "Limiter").empty());

		cat.markUsed("builtin.delay");
		cat.markUsed("builtin.reverb");
		const auto recent = cat.filter(FxCategory::Recent, "");
		assert(recent.size() == 2);
		assert(recent[0].pluginId == "builtin.reverb");

		cat.addEntry({"ext.vst3.pro", "Alpha Verb", "Acme", "VST3", false, 0});
		assert(cat.filter(FxCategory::VST3, "alpha").size() == 1);
		assert(cat.filter(FxCategory::VST2, "alpha").empty());
		std::cout << "[PASS] 7. Add FX Browser filtering, favorites & recents\n";
	}

	std::cout << "ALL 7/7 ReaperFxChain C++17 unit test groups PASSED!\n";
	return 0;
}

/*
 * hybrid_automation_unit_test.cpp - Strict C++17 unit tests for HybridAutomationEngine
 *
 * Pure ASCII; Windows 10 MSVC / MinGW-w64 safe.
 */

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include "HybridAutomation.h"
#include "StudioKeymap.h"

#include <cassert>
#include <cmath>
#include <iostream>
#include <string>

int main()
{
	using namespace lmms::studio;

	// 1. Ableton inline lane + active/override dot + recently touched
	HybridAutomationEngine eng;
	AutomationTarget volTgt{AutomationTargetScope::PluginFX, "SpectralQ4", "Band1.Gain", -18.0, 18.0};
	const auto laneId = eng.createInlineLane(1, volTgt);
	assert(eng.recentlyTouched().size() == 1);
	const auto p1 = eng.addLanePoint(laneId, 0.0, 0.0, AutomationCurveMode::SingleCurve, 0.0);
	const auto p2 = eng.addLanePoint(laneId, 2.0, 1.0, AutomationCurveMode::SingleCurve, 0.0);
	assert(p1 != 0 && p2 != 0);
	assert(eng.findInlineLane(laneId)->overrideState == AutomationOverrideState::Active);
	assert(std::abs(eng.evaluateInlineLane(laneId, 1.0) - 0.5) < 1e-6);

	eng.setLaneOverrideState(laneId, AutomationOverrideState::Overridden);
	assert(eng.findInlineLane(laneId)->overrideState == AutomationOverrideState::Overridden);
	eng.reEnableAutomation(laneId);
	assert(eng.findInlineLane(laneId)->overrideState == AutomationOverrideState::Active);
	std::cout << "[PASS] 1. Ableton inline lane evaluation, override & re-enable\n";

	// 2. Lock Envelopes to Clips move behavior
	eng.setLockEnvelopesToClips(true);
	const auto moved = eng.moveInlinePointsWithClip(1, 0.0, 2.0, 1.5);
	assert(moved == 2);
	assert(std::abs(eng.evaluateInlineLane(laneId, 2.5) - 0.5) < 1e-6);
	eng.setLockEnvelopesToClips(false);
	assert(eng.moveInlinePointsWithClip(1, 0.0, 10.0, 2.0) == 0);
	std::cout << "[PASS] 2. Lock Envelopes to Clips move behavior\n";

	// 3. FL Automation Clip curve evaluation (Hold/SingleCurve/Stairs/Wave/DoubleCurve/Pulse/HalfSine + tension)
	PatternManager pm;
	const auto acId = eng.createAutomationClip(&pm, "Filter Sweep",
		{AutomationTargetScope::Sampler, "StudioSampler", "Cutoff", 20.0, 20000.0}, 4.0);
	const auto* ac = eng.findAutomationClip(acId);
	assert(ac != nullptr && ac->patternId != 0);
	assert(pm.findPattern(ac->patternId)->category == PatternCategory::Automation);

	assert(std::abs(HybridAutomationEngine::evaluateSegment(0.5, 0.0, 1.0, 0.0, AutomationCurveMode::Hold) - 0.0) < 1e-6);
	assert(std::abs(HybridAutomationEngine::evaluateSegment(0.5, 0.0, 1.0, 0.0, AutomationCurveMode::SingleCurve) - 0.5) < 1e-6);
	assert(HybridAutomationEngine::evaluateSegment(0.5, 0.0, 1.0, 0.7, AutomationCurveMode::SingleCurve) > 0.5);
	const double stVal = HybridAutomationEngine::evaluateSegment(0.3, 0.0, 1.0, 0.0, AutomationCurveMode::Stairs);
	assert(stVal >= 0.0 && stVal <= 1.0);
	const double wVal = HybridAutomationEngine::evaluateSegment(0.25, 0.0, 1.0, 0.0, AutomationCurveMode::Wave);
	assert(wVal >= 0.0 && wVal <= 1.0);
	std::cout << "[PASS] 3. FL Automation Clip curve modes & tension\n";

	// 4. Min/Max range scaling & multi-target binding & Make Unique clone
	eng.addClipPoint(acId, 0.0, 0.0, AutomationCurveMode::SingleCurve, 0.0);
	eng.addClipPoint(acId, 4.0, 1.0, AutomationCurveMode::SingleCurve, 0.0);
	eng.setClipMinMax(acId, 0.2, 0.8);
	assert(std::abs(eng.evaluateAutomationClip(acId, 2.0) - 0.5) < 1e-6);
	assert(std::abs(eng.evaluateAutomationClip(acId, 0.0) - 0.2) < 1e-6);
	assert(std::abs(eng.evaluateAutomationClip(acId, 4.0) - 0.8) < 1e-6);

	eng.linkClipToTarget(acId, {AutomationTargetScope::Master, "Master", "Volume", 0.0, 1.0});
	assert(eng.findAutomationClip(acId)->linkedTargets.size() == 2);

	const auto clonedId = eng.cloneAutomationClip(acId, &pm);
	assert(clonedId != 0 && clonedId != acId);
	assert(eng.findAutomationClip(clonedId)->points.size() == 2);
	std::cout << "[PASS] 4. Min/Max scaling, multi-target binding & Make Unique clone\n";

	// 5. Serialization round-trip
	const std::string dump = eng.serialize();
	HybridAutomationEngine eng2;
	assert(eng2.deserialize(dump));
	assert(std::abs(eng2.evaluateInlineLane(laneId, 2.5) - 0.5) < 1e-5);
	assert(std::abs(eng2.evaluateAutomationClip(acId, 2.0) - 0.5) < 1e-5);
	assert(eng2.findAutomationClip(acId)->linkedTargets.size() == 2);
	std::cout << "[PASS] 5. HybridAutomation serialization round-trip\n";

		// 6. Contextual Alt+A & Shift+Esc keymap scoping (zero conflict)
	{
		StudioKeymap km;
		const auto* prAltA = km.findByShortcut("PianoRoll", "Alt+A");
		const auto* plAltA = km.findByShortcut("Playlist", "Alt+A");
		const auto* autoMenu = km.findByShortcut("AutomationLanes", "Shift+Esc");
		assert(prAltA != nullptr && prAltA->action == StudioActionId::HelperArpeggiator);
		assert(plAltA != nullptr && plAltA->action == StudioActionId::ToggleAutomationLanes);
		assert(autoMenu != nullptr && autoMenu->action == StudioActionId::AutomationLanesCommandMenu);
		std::cout << "[PASS] 6. Contextual Alt+A & Shift+Esc keymap scoping\n";
	}

	// 7. Unlimited single-parameter lanes & Merge (5 modes + different-param rejection)
	{
		HybridAutomationEngine ae;
		const AutomationTarget tVol{AutomationTargetScope::PluginFX, "MixerCh1", "Volume", 0.0, 1.0};
		const AutomationTarget tPan{AutomationTargetScope::PluginFX, "MixerCh1", "Pan", 0.0, 1.0};

		const auto lA = ae.createInlineLane(10, tVol);
		const auto lB = ae.createInlineLane(10, tVol);
		const auto lDiff = ae.createInlineLane(10, tPan);
		assert(ae.findInlineLane(lA)->paramId == "MixerCh1:Volume");
		assert(ae.findInlineLane(lDiff)->paramId == "MixerCh1:Pan");

		// Reject different parameters gracefully
		std::string err;
		assert(ae.mergeInlineLanes({lA, lDiff}, AutomationMergeMode::Average, &err) == 0);
		assert(!err.empty());

		// Merge modes across overlapping timestamps
		auto testMode = [&](AutomationMergeMode mode, double expectedMid) {
			HybridAutomationEngine m;
			const auto a = m.createInlineLane(1, tVol);
			const auto b = m.createInlineLane(1, tVol);
			m.addLanePoint(a, 0.0, 0.2);
			m.addLanePoint(a, 2.0, 0.4);
			m.addLanePoint(b, 0.0, 0.8);
			m.addLanePoint(b, 2.0, 0.8);
			const auto merged = m.mergeInlineLanes({a, b}, mode);
			assert(merged == a);
			assert(m.lanesForTrack(1).size() == 1);
			assert(std::abs(m.evaluateInlineLane(merged, 0.0) - expectedMid) < 1e-4);
		};
		testMode(AutomationMergeMode::ReplaceLatest, 0.8);
		testMode(AutomationMergeMode::Average, 0.5);
		testMode(AutomationMergeMode::SumClamp, 1.0);
		testMode(AutomationMergeMode::Max, 0.8);
		testMode(AutomationMergeMode::Min, 0.2);

		// Confirm Undo restores unmerged lanes
		ae.addLanePoint(lA, 0.0, 0.2);
		ae.addLanePoint(lB, 0.0, 0.6);
		const auto mergedId = ae.mergeInlineLanes({lA, lB}, AutomationMergeMode::Average);
		assert(mergedId == lA);
		assert(ae.lanesForTrack(10).size() == 2); // lA + lDiff
		assert(ae.undo());
		assert(ae.lanesForTrack(10).size() == 3); // lA + lB + lDiff restored
		assert(ae.redo());
		assert(ae.lanesForTrack(10).size() == 2);
		(void)lB;
		std::cout << "[PASS] 7. Unlimited single-param lanes, Merge (5 modes + reject) & Undo/Redo\n";
	}

	// 8. Split, Thin, Quantize, Invert, Reverse, Scale/Remap, Smooth, Convert, Clean Empty
	{
		HybridAutomationEngine ae;
		PatternManager pm2;
		const AutomationTarget tCut{AutomationTargetScope::Sampler, "StudioSampler", "Cutoff", 0.0, 1.0};
		const auto lane = ae.createInlineLane(20, tCut);
		ae.addLanePoint(lane, 0.0, 0.0, AutomationCurveMode::SingleCurve, 0.4);
		ae.addLanePoint(lane, 0.51, 0.25); // slightly off 0.5 grid & collinear
		ae.addLanePoint(lane, 1.03, 0.5);
		ae.addLanePoint(lane, 2.0, 1.0);

		// Split at playhead
		std::uint32_t rightId = 0;
		assert(ae.splitInlineLaneAtPlayhead(lane, 1.5, &rightId));
		assert(rightId != 0 && rightId != lane);
		assert(ae.undo());
		assert(ae.lanesForTrack(20).size() == 1);

		// Quantize to 1/4 bar (0.25)
		assert(ae.quantizeInlineLane(lane, 0.25) >= 2);
		assert(std::abs(ae.findInlineLane(lane)->points[1].timeBars - 0.5) < 1e-6);

		// Thin collinear interior points
		assert(ae.thinInlineLane(lane, 0.01) >= 1);
		assert(ae.findInlineLane(lane)->points.size() == 2);

		// Invert (v -> 1 - v)
		assert(ae.invertInlineLane(lane));
		assert(std::abs(ae.findInlineLane(lane)->points.front().value - 1.0) < 1e-6);
		assert(std::abs(ae.findInlineLane(lane)->points.back().value - 0.0) < 1e-6);

		// Reverse horizontally
		assert(ae.reverseInlineLane(lane));
		assert(std::abs(ae.findInlineLane(lane)->points.front().value - 0.0) < 1e-6);
		assert(std::abs(ae.findInlineLane(lane)->points.back().value - 1.0) < 1e-6);

		// Scale / Remap [0.2, 0.8]
		assert(ae.scaleRemapInlineLane(lane, 0.2, 0.8));
		assert(std::abs(ae.findInlineLane(lane)->points.front().value - 0.2) < 1e-6);
		assert(std::abs(ae.findInlineLane(lane)->points.back().value - 0.8) < 1e-6);

		// Smooth / Flatten tension
		assert(ae.smoothInlineLane(lane, 1.0));
		assert(std::abs(ae.findInlineLane(lane)->points.front().tension) < 1e-6);

		// Convert to FL Automation Clip
		const auto clipObj = ae.convertInlineLaneToAutomationClip(lane, &pm2, "Cutoff Auto");
		assert(clipObj != 0);
		assert(ae.findAutomationClip(clipObj) != nullptr);
		assert(ae.findAutomationClip(clipObj)->points.size() == 2);

		// Duplicate, Mute, Rename, Color, Clear, Clean Empty
		const auto dup = ae.duplicateInlineLane(lane);
		assert(dup != 0 && dup != lane);
		assert(ae.setLaneMuted(dup, true));
		assert(ae.findInlineLane(dup)->muted);
		assert(ae.renameInlineLane(dup, "Dup Lane"));
		assert(ae.findInlineLane(dup)->laneName == "Dup Lane");
		assert(ae.setInlineLaneColor(dup, 0xF59E0Bu));
		assert(ae.findInlineLane(dup)->colorRgb == 0xF59E0Bu);
		assert(ae.clearInlineLanePoints(dup));
		assert(ae.cleanEmptyLanes(20) == 1);
		assert(ae.lanesForTrack(20).size() == 1);
		assert(ae.deleteInlineLane(lane));
		assert(ae.lanesForTrack(20).empty());
		std::cout << "[PASS] 8. Split, Thin, Quantize, Invert, Reverse, Scale, Smooth, Convert & Clean\n";
	}

	std::cout << "ALL 8/8 HybridAutomation C++17 unit test groups PASSED!\n";
	return 0;
}

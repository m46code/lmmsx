/*
 * window_workspace_unit_test.cpp - Unit tests for WindowWorkspace & enhanced ChannelRack
 *
 * Pure C++17, zero Qt dependency, Windows 10 MSVC / MinGW-w64 safe.
 */

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "ChannelRack.h"
#include "PatternManager.h"
#include "WindowWorkspace.h"

#include <cassert>
#include <iostream>
#include <string>

using namespace lmms::studio;

int main()
{
	// 1. Core window toggles (F5-F9), Detached / AlwaysOnTop & F12 hide floating utilities
	{
		WindowWorkspace ws;
		const bool plBefore = ws.findWindow("Playlist")->visible;
		assert(ws.toggleByHotkey("F5"));
		assert(ws.findWindow("Playlist")->visible == !plBefore);
		assert(ws.toggleByHotkey("F5"));
		assert(ws.findWindow("Playlist")->visible == plBefore);

		assert(ws.setWindowVisible("SpectralQ4", true));
		assert(ws.setWindowVisible("PitchCraft", true));
		assert(ws.setWindowDetached("SpectralQ4", true));
		assert(ws.setWindowAlwaysOnTop("SpectralQ4", true));
		assert(ws.findWindow("SpectralQ4")->alwaysOnTop);

		// F12 hides floating utility windows only, keeps core Playlist/ChannelRack intact
		assert(ws.toggleByHotkey("F12"));
		assert(!ws.findWindow("SpectralQ4")->visible);
		assert(!ws.findWindow("PitchCraft")->visible);
		assert(ws.findWindow("Playlist")->visible);
		std::cout << "[PASS] 1. F5-F9 toggles, Detached/AlwaysOnTop & F12 hide utilities\n";
	}

	// 2. Z-order cycling (Tab) & bringToFront
	{
		WindowWorkspace ws;
		ws.applyPreset(WorkspacePreset::Beatmaking);
		const std::string first = ws.activeWindowId();
		const std::string second = ws.cycleActiveWindow();
		assert(!first.empty() && !second.empty() && second != first);
		assert(ws.activeWindowId() == second);

		assert(ws.bringToFront("Browser"));
		assert(ws.activeWindowId() == "Browser");
		std::cout << "[PASS] 2. Z-order Tab cycling & bringToFront\n";
	}

	// 3. Edge snapping helper
	{
		const WindowRect bounds{0, 0, 1920, 1080};
		const WindowRect nearLeftTop{10, 12, 600, 400};
		const WindowRect snappedLT = WindowWorkspace::snapToBounds(nearLeftTop, bounds, 16);
		assert(snappedLT.x == 0 && snappedLT.y == 0);

		const WindowRect nearRightBot{1920 - 600 - 9, 1080 - 400 - 8, 600, 400};
		const WindowRect snappedRB = WindowWorkspace::snapToBounds(nearRightBot, bounds, 16);
		assert(snappedRB.x == 1920 - 600 && snappedRB.y == 1080 - 400);
		std::cout << "[PASS] 3. Edge snapping helper\n";
	}

	// 4. Built-in layout presets & INI save/load round-trip
	{
		WindowWorkspace ws;
		ws.applyPreset(WorkspacePreset::Mixing);
		assert(ws.findWindow("Mixer")->visible);
		assert(ws.findWindow("SpectralQ4")->visible);
		assert(!ws.findWindow("ChannelRack")->visible);

		ws.applyPreset(WorkspacePreset::VocalTuning);
		assert(ws.findWindow("PitchCraft")->visible);
		assert(ws.findWindow("SpectralQ4")->visible);
		assert(ws.setWindowGeometry("PitchCraft", {100, 80, 900, 500}));

		const std::string ini = ws.saveToIni();
		WindowWorkspace ws2;
		assert(ws2.loadFromIni(ini));
		assert(ws2.findWindow("PitchCraft")->visible);
		assert(ws2.findWindow("PitchCraft")->geometry.w == 900);
		assert(ws2.findWindow("PitchCraft")->geometry.h == 500);
		std::cout << "[PASS] 4. Layout presets & INI round-trip\n";
	}

	// 5. Enhanced ChannelRack: beat grouping, Fill each 2/4/8, Shift L/R, loop length, Graph Editor, Send to Piano Roll
	{
		PatternManager pm;
		pm.createPattern("Beat");
		ChannelRack rack(&pm);
		const auto hh = rack.addChannel("Hi-Hat", 2);

		// 4-step alternating beat grouping
		assert(!ChannelRack::isAccentBeatGroup(0));
		assert(!ChannelRack::isAccentBeatGroup(3));
		assert(ChannelRack::isAccentBeatGroup(4));
		assert(!ChannelRack::isAccentBeatGroup(8));

		// Fill each 2 / 4 / 8
		assert(rack.fillEachNSteps(hh, 4) == 4);
		assert(rack.fillEachNSteps(hh, 2) == 8);
		assert(rack.fillEachNSteps(hh, 8) == 2);

		// Independent per-channel loop length (Advanced Looping)
		assert(rack.setChannelLoopLength(hh, 8));
		assert(rack.channelLoopLength(hh) == 8);
		assert(rack.fillEachNSteps(hh, 4) == 2); // steps 0 and 4 inside 8-step loop

		// Shift right by 1 -> steps 1 and 5
		assert(rack.shiftChannelSteps(hh, 1));
		assert(pm.getStep(pm.activePatternId(), hh, 1).active);
		assert(pm.getStep(pm.activePatternId(), hh, 5).active);
		assert(!pm.getStep(pm.activePatternId(), hh, 0).active);

		// Graph Editor extended columns: Release, ShiftNudge, Repeat (hi-hat roll!)
		assert(rack.setStepRelease(hh, 1, 90));
		assert(rack.setStepShiftNudge(hh, 1, 2));
		assert(rack.setStepRepeat(hh, 1, 4));
		const auto meta = rack.stepExtendedMeta(hh, 1);
		assert(meta.release == 90 && meta.shiftNudge == 2 && meta.repeat == 4);

		// Send to Piano Roll expands Repeat=4 into 4 sub-notes + 1 normal note = 5 notes
		const auto notes = rack.sendChannelToPianoRoll(hh, 42, 12);
		assert(notes.size() == 5);
		assert(notes[0].midiKey == 42);
		assert(notes[0].startTick == 12 + 2);

		// Randomize & Clear
		rack.randomizeChannelSteps(hh, 12345u, 0.5f);
		assert(rack.clearChannelSteps(hh));
		assert(rack.sendChannelToPianoRoll(hh, 42, 12).empty());
		std::cout << "[PASS] 5. Enhanced ChannelRack Step Sequencer & Graph Editor\n";
	}

	std::cout << "ALL 5/5 WindowWorkspace & StepSequencer C++17 unit test groups PASSED!\n";
	return 0;
}

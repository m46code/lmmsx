#include "ChannelRack.h"
#include "FlexibleRouting.h"
#include "MediaBrowser.h"
#include "NoteTools.h"
#include "PatternManager.h"
#include "PluginAutoScanner.h"
#include "StudioKeymap.h"
#include "StudioSamplerDsp.h"

#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

namespace fs = std::filesystem;
using namespace lmms::studio;
using namespace lmms::sampler;

int main()
{
	int passed = 0;

	// 1. PatternManager: create, clone, makeUnique, splitByChannel, ordering, serialize/deserialize
	{
		PatternManager pm;
		const auto p1 = pm.activePatternId();
		assert(p1 != 0);
		pm.renamePattern(p1, "Drums Main");
		pm.setPatternStepCount(p1, 32);

		StepData s;
		s.active = true;
		s.velocity = 115;
		pm.setStep(p1, 10, 0, s);
		pm.setStep(p1, 20, 4, s);

		const auto clipId = pm.addClip(p1, 1, 0.0, 2.0);
		const auto uniqueId = pm.makeUniqueClip(clipId);
		assert(uniqueId != 0 && uniqueId != p1);

		const auto splits = pm.splitByChannel(p1);
		assert(splits.size() == 2);

		assert(pm.movePatternOrder(uniqueId, 0));
		assert(pm.orderedPatterns().front().id == uniqueId);

		const std::string saved = pm.serialize();
		PatternManager pm2;
		assert(pm2.deserialize(saved));
		assert(pm2.patternCount() == pm.patternCount());
		assert(pm2.getStep(p1, 10, 0).active);
		assert(pm2.getStep(p1, 10, 0).velocity == 115);
		++passed;
	}

	// 2. ChannelRack: swing, step res, Mute/Solo, Ctrl+L mixer routing, trigger collection
	{
		PatternManager pm;
		ChannelRack rack(&pm);
		const auto kick = rack.addChannel("Kick", 1);
		const auto hat = rack.addChannel("Hat", 0);

		rack.setChannelSelected(hat, true);
		const int routed = rack.routeSelectedToNextFreeMixerTrack(1);
		assert(routed == 1);
		assert(rack.findChannel(hat)->mixerTrack == 2); // track 1 already used by Kick

		rack.setStepResolution(16);
		rack.setSwing(0.5f);
		assert(rack.computeStepTick(1, 192) > rack.computeStepTick(0, 192) + 12.0);

		rack.toggleStep(kick, 0);
		rack.toggleStep(hat, 1);
		rack.setStepVelocity(hat, 1, 90);
		assert(rack.collectActiveTriggers(192).size() == 2);

		rack.setChannelSolo(kick, true);
		assert(rack.isChannelAudible(kick));
		assert(!rack.isChannelAudible(hat));
		assert(rack.collectActiveTriggers(192).size() == 1);
		++passed;
	}

	// 3. StudioKeymap: F5-F9, Ctrl+L, Piano Roll tools & Alt+A/S/Q/R/Y/U
	{
		StudioKeymap km;
		assert(km.findByShortcut("Global", "F5")->action == StudioActionId::TogglePlaylist);
		assert(km.findByShortcut("Global", "F6")->action == StudioActionId::ToggleChannelRack);
		assert(km.findByShortcut("Global", "F7")->action == StudioActionId::TogglePianoRoll);
		assert(km.findByShortcut("Global", "F8")->action == StudioActionId::TogglePluginBrowser);
		assert(km.findByShortcut("Global", "F9")->action == StudioActionId::ToggleMixer);
		assert(km.findByShortcut("Global", "Ctrl+L")->action == StudioActionId::RouteToNextFreeMixer);
		assert(km.findByShortcut("PianoRoll", "Alt+A")->action == StudioActionId::HelperArpeggiator);
		assert(km.findByShortcut("PianoRoll", "Alt+U")->action == StudioActionId::HelperChop);
		assert(km.rebind(StudioActionId::ToolPaint, "Shift+B"));
		assert(km.findByAction(StudioActionId::ToolPaint)->shortcut == "Shift+B");
		++passed;
	}

	// 4. NoteTools: Arpeggiator, Strummer, Quantize, Humanize, Flip H/V, Chop, Scale Highlight
	{
		std::vector<ToolNote> chord = {
			{60, 0, 96, 100, 0},
			{64, 0, 96, 100, 0},
			{67, 0, 96, 100, 0}
		};

		ArpParams ap;
		ap.pattern = ArpPattern::UpDown;
		ap.stepTicks = 12;
		ap.octaveRange = 2;
		const auto arped = NoteTools::arpeggiate(chord, ap);
		assert(arped.size() == 8);

		StrumParams sp;
		sp.timeOffsetTicks = 4;
		const auto strummed = NoteTools::strum(chord, sp);
		assert(strummed[0].startTick == 0 && strummed[1].startTick == 4 && strummed[2].startTick == 8);

		std::vector<ToolNote> offGrid = {{60, 14, 46, 90, 0}};
		QuantizeParams qp;
		qp.gridTicks = 12;
		qp.strength = 1.0;
		assert(NoteTools::quantize(offGrid, qp)[0].startTick == 12);

		HumanizeParams hp;
		hp.maxTimeJitterTicks = 2;
		hp.maxVelocityJitter = 8;
		const auto hum = NoteTools::humanize(chord, hp);
		assert(hum.size() == 3);

		const auto flipV = NoteTools::flipVertical(chord);
		assert(flipV[0].key == 67 && flipV[2].key == 60);

		const auto chopped = NoteTools::chop({{60, 0, 96, 100, 0}}, 24);
		assert(chopped.size() == 4);

		assert(NoteTools::isKeyInScale(60, 0, ScaleType::Minor));
		assert(NoteTools::isKeyInScale(63, 0, ScaleType::Minor)); // Eb in C minor
		assert(!NoteTools::isKeyInScale(64, 0, ScaleType::Minor)); // E natural not in C minor
		++passed;
	}

	// 5. StudioSampler DSP: precomputed FX, zero-crossing snap, Cut/Cut By, filter & LFO rendering
	{
		StudioSamplerDsp smp;
		smp.prepare(48000.0, 140.0);
		std::vector<float> wave(1024);
		for (std::size_t i = 0; i < wave.size(); ++i)
		{
			wave[i] = 0.25f * static_cast<float>(std::sin(2.0 * 3.14159265358979323846 * i / 64.0));
		}
		smp.loadSample(wave);

		const std::size_t zc = smp.snapToZeroCrossing(62, 16);
		assert(std::abs(smp.sampleBuffer()[zc]) < 0.05f);

		smp.applyNormalize(0.95f);
		float peak = 0.0f;
		for (float x : smp.sampleBuffer()) { peak = std::max(peak, std::abs(x)); }
		assert(std::abs(peak - 0.95f) < 0.02f);

		const float firstBefore = smp.sampleBuffer().front();
		const float lastBefore = smp.sampleBuffer().back();
		smp.applyReverse();
		assert(std::abs(smp.sampleBuffer().front() - lastBefore) < 1e-6f);
		assert(std::abs(smp.sampleBuffer().back() - firstBefore) < 1e-6f);

		smp.applyFadeIn(64);
		smp.applyFadeOut(64);
		smp.applySoftClipBoost(2.5f);
		smp.applyTiltEq(2.0);

		SamplerParams pr = smp.params();
		pr.cutGroup = 1;
		pr.cutByGroup = 1;
		pr.loopEnabled = true;
		pr.filterMode = FilterMode::LowPass;
		pr.cutoffHz = 2200.0;
		pr.lfo.shape = LfoShape::Triangle;
		pr.lfo.tempoSync = true;
		pr.lfo.amount = 0.4;
		smp.setParams(pr);

		smp.noteOn(60, 0.9);
		assert(smp.activeVoiceCount() == 1);
		smp.noteOn(64, 0.9); // chokes previous voice in group 1
		assert(smp.activeVoiceCount() == 1);

		std::vector<float> outL(256), outR(256);
		smp.processBlock(outL.data(), outR.data(), outL.size());
		bool nonZero = false;
		for (float x : outL) { assert(std::isfinite(x)); if (std::abs(x) > 1e-4f) { nonZero = true; } }
		assert(nonZero);
		++passed;
	}

	// 6. FlexibleRouting: folder parenting, cycle prevention, sidechain 3/4 send, pan/width, ripple
	{
		FlexibleRouting rt;
		const auto bus = rt.addTrack("Drum Bus", true);
		const auto kick = rt.addTrack("Kick", false);
		const auto bass = rt.addTrack("Bass", false);
		assert(rt.setParentFolder(kick, bus));
		assert(!rt.setParentFolder(bus, kick)); // cycle blocked!

		const auto scSend = rt.addSend(kick, bass, SendTapPoint::PostFader, 0.9f, 2); // 3/4 sidechain
		assert(scSend != 0);
		assert(rt.addSend(bass, kick) == 0); // cycle blocked: kick -> bass -> kick
		assert(rt.receivesForTrack(bass).size() == 1);
		assert(rt.receivesForTrack(bass)[0].dstChannelOffset == 2);

		float gl = 0.0f, gr = 0.0f;
		FlexibleRouting::computePanGains(0.0f, PanLaw::EqualPowerMinus3dB, gl, gr);
		assert(std::abs(gl - gr) < 1e-4f);

		float wl = 0.0f, wr = 0.0f;
		FlexibleRouting::applyStereoWidth(1.0f, 0.0f, 0.0f, wl, wr);
		assert(std::abs(wl - wr) < 1e-4f); // mono sum at width 0

		assert(rt.processingOrder().size() == 3);

		rt.setRippleMode(RippleMode::PerTrack);
		std::vector<TimelineItem> items = {
			{1, kick, 2.0, 1.0},
			{2, bass, 2.0, 1.0}
		};
		rt.applyRippleShift(items, kick, 1.0, 2.0);
		assert(std::abs(items[0].startBar - 4.0) < 1e-6);
		assert(std::abs(items[1].startBar - 2.0) < 1e-6);
		++passed;
	}

	// 7. MediaBrowserCore: live search, tags, favorites, BPM/key parser, drag-drop payload
	{
		MediaBrowserCore mb;
		mb.addFromPath("/samples/Riddim_Bass_140bpm_Fm.wav", {"bass", "riddim"});
		mb.addFromPath("/samples/Lead_Melody_128_BPM_Am.mid", {"melody"});
		mb.setFavorite("/samples/Riddim_Bass_140bpm_Fm.wav", true);
		assert(mb.addFavoriteFolder("/samples"));

		const auto meta = MediaBrowserCore::parseBpmAndKeyFromName("Riddim_Bass_140bpm_Fm.wav");
		assert(meta.bpm == 140 && meta.keySig == "Fm");

		MediaFilter f;
		f.query = "riddim";
		f.favoritesOnly = true;
		f.minBpm = 135;
		f.maxBpm = 145;
		f.requiredTag = "bass";
		const auto res = mb.queryEntries(f);
		assert(res.size() == 1);
		assert(MediaBrowserCore::makeDragDropPayload(res[0], "StudioSampler").find("LMMS_MEDIA|StudioSampler") == 0);
		++passed;
	}

	// 8. PluginAutoScanner: recursive scan, mtime cache hit, quarantine, serialization
	{
		const fs::path tmpDir = fs::temp_directory_path() / "lmms_plugin_scan_test";
		std::error_code ec;
		fs::remove_all(tmpDir, ec);
		fs::create_directories(tmpDir, ec);

		const fs::path fakeVst3 = tmpDir / "TestSynth.vst3";
		const fs::path fakeVst2 = tmpDir / "BadPlugin.dll";
		std::ofstream(fakeVst3) << "vst3";
		std::ofstream(fakeVst2) << "dll";

		PluginAutoScanner scanner;
		scanner.setSearchPaths({tmpDir.generic_string()});
		scanner.quarantinePlugin(fakeVst2.generic_string(), "segfault");

		const auto first = scanner.scanNow();
		assert(first.size() == 2);
		assert(scanner.isQuarantined(fakeVst2.generic_string()));

		const std::string cache = scanner.saveCacheToString();
		PluginAutoScanner scanner2;
		assert(scanner2.loadCacheFromString(cache));
		scanner2.setSearchPaths({tmpDir.generic_string()});

		std::size_t lastHits = 0;
		const auto second = scanner2.scanNow([&](const ScanProgress& p) {
			if (p.finished) { lastHits = p.cacheHits; }
		});
		assert(second.size() == 2);
		assert(lastHits == 2);
		assert(scanner2.isQuarantined(fakeVst2.generic_string()));

		fs::remove_all(tmpDir, ec);
		++passed;
	}

		// 9. FlexibleRouting: 1-to-1 track/mixer sync & FL Mobile-style Add Track sub-lanes
	{
		FlexibleRouting rt;
		const auto vox = rt.addTrack("Lead Vox", false, 0xE07A5Fu);
		assert(rt.mixerChannels().size() == 1);
		assert(rt.findTrack(vox)->mixerChannelId == vox);
		assert(rt.findMixerChannel(vox)->name == "Lead Vox");
		assert(rt.findMixerChannel(vox)->colorRgb == 0xE07A5Fu);

		assert(rt.renameTrack(vox, "Main Vocal"));
		assert(rt.findMixerChannel(vox)->name == "Main Vocal");
		assert(rt.renameMixerChannel(vox, "Lead Vocal"));
		assert(rt.findTrack(vox)->name == "Lead Vocal");

		assert(rt.setTrackColor(vox, 0x22C55Eu));
		assert(rt.findMixerChannel(vox)->colorRgb == 0x22C55Eu);
		assert(rt.setMixerChannelColor(vox, 0x38BDF8u));
		assert(rt.findTrack(vox)->colorRgb == 0x38BDF8u);

		assert(rt.setTrackMuted(vox, true));
		assert(rt.findMixerChannel(vox)->muted);
		assert(rt.setMixerChannelMuted(vox, false));
		assert(!rt.findTrack(vox)->muted);

		assert(rt.setTrackSolo(vox, true));
		assert(rt.findMixerChannel(vox)->solo);
		assert(rt.setMixerChannelVolume(vox, 0.75f));
		assert(std::abs(rt.findTrack(vox)->volume - 0.75f) < 1e-4f);
		assert(rt.setTrackPan(vox, -0.4f));
		assert(std::abs(rt.findMixerChannel(vox)->pan - (-0.4f)) < 1e-4f);
		assert(rt.addFxToChannel(vox, "SpectralQ4"));

		const auto lane2 = rt.addSubTrack(vox, "Lead Double");
		const auto lane3 = rt.addSubTrack(vox, "Lead Adlibs");
		assert(rt.mixerChannels().size() == 1);
		assert(rt.subTracksForChannel(vox).size() == 2);
		assert(rt.findTrack(lane2)->isSubTrack);
		assert(rt.findTrack(lane2)->mixerChannelId == vox);
		assert(rt.findTrack(lane3)->mixerChannelId == vox);

		assert(rt.orderedDisplayTracks(false).size() == 3);
		assert(rt.setLanesCollapsed(vox, true));
		assert(rt.orderedDisplayTracks(false).size() == 1);
		assert(rt.orderedDisplayTracks(true).size() == 3);
		assert(rt.setLanesCollapsed(vox, false));

		assert(rt.renameSubTrack(lane2, "Lead Double L"));
		assert(rt.findTrack(lane2)->name == "Lead Double L");
		assert(rt.findMixerChannel(vox)->name == "Lead Vocal");

		assert(rt.setMixerChannelMuted(vox, true));
		assert(!rt.isTrackAudible(lane2));
		assert(rt.setMixerChannelMuted(vox, false));

		assert(rt.removeSubTrack(lane2));
		assert(rt.findTrack(vox) != nullptr);
		assert(rt.findMixerChannel(vox) != nullptr);
		assert(rt.subTracksForChannel(vox).size() == 1);

		const std::string saved = rt.serialize();
		FlexibleRouting rtLoaded;
		assert(rtLoaded.deserialize(saved));
		assert(rtLoaded.mixerChannels().size() == 1);
		assert(rtLoaded.subTracksForChannel(vox).size() == 1);
		assert(rtLoaded.findMixerChannel(vox)->fxChain.size() == 1);

		assert(rt.removeTrack(vox));
		assert(rt.tracks().empty());
		assert(rt.mixerChannels().empty());
		++passed;
	}

	std::cout << "ALL " << passed << "/9 Studio Modules C++17 unit test groups PASSED!\n";
	return 0;
}

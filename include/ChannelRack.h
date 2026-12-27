/*
 * ChannelRack.h - FL-style Channel Rack step sequencer model
 *
 * Clean-room original C++17 implementation for LMMS 1.3.0-alpha.2.
 * Zero Qt dependency; Windows 10 MSVC / MinGW-w64 safe.
 */

#ifndef LMMS_CHANNEL_RACK_H
#define LMMS_CHANNEL_RACK_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "PatternManager.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace lmms::studio
{

enum class GraphEditorMode : int
{
	Velocity = 0,
	Release,
	FinePitch,
	Pan,
	ShiftNudge,
	Repeat
};

struct PianoRollNoteExport
{
	int midiKey = 60;
	int startTick = 0;
	int lengthTicks = 12;
	std::uint8_t velocity = 100;
	std::int8_t pan = 0;
	std::int8_t finePitch = 0;
};

struct StepExtendedMeta
{
	std::uint8_t release = 100;  // 0..127
	std::int8_t shiftNudge = 0;  // -64..+63 micro-timing offset
	std::uint8_t repeat = 1;     // 1..8 (hi-hat rolls)
};

struct RackChannel
{
	std::uint32_t id = 0;
	std::string name;
	bool muted = false;
	bool solo = false;
	bool selected = false;
	float pan = 0.0f;          // -1.0 .. +1.0
	float volume = 0.8f;       // 0.0 .. 1.0
	int mixerTrack = 0;        // 0 = Master, 1..N = insert tracks
	bool pianoRollPreview = false;
	std::uint32_t colorRgb = 0x2AD1C9;
	std::uint32_t loopLengthSteps = 0; // 0 = follow global pattern step resolution
};

struct TriggerEvent
{
	std::uint32_t channelId = 0;
	std::size_t stepIndex = 0;
	double tickOffset = 0.0;   // includes swing timing offset
	std::uint8_t velocity = 100;
	std::int8_t pitchOffset = 0;
	std::int8_t pan = 0;
};

class ChannelRack
{
public:
	explicit ChannelRack(PatternManager* patterns);

	std::uint32_t addChannel(const std::string& name, int mixerTrack = 0, std::uint32_t colorRgb = 0x2AD1C9);
	bool removeChannel(std::uint32_t channelId);

	RackChannel* findChannel(std::uint32_t channelId);
	const RackChannel* findChannel(std::uint32_t channelId) const;
	const std::vector<RackChannel>& channels() const { return m_channels; }

	bool setChannelMute(std::uint32_t channelId, bool muted);
	bool setChannelSolo(std::uint32_t channelId, bool solo);
	bool setChannelSelected(std::uint32_t channelId, bool selected);
	bool setChannelPan(std::uint32_t channelId, float pan);
	bool setChannelVolume(std::uint32_t channelId, float volume);
	bool setChannelMixerTrack(std::uint32_t channelId, int mixerTrack);
	bool togglePianoRollPreview(std::uint32_t channelId);

	bool isChannelAudible(std::uint32_t channelId) const;

	// Ctrl+L helper: route all selected channels to the next free mixer track >= 1
	int routeSelectedToNextFreeMixerTrack(int startTrack = 1);

	// Global rack controls
	void setSwing(float swing01);      // 0.0 .. 1.0
	float swing() const { return m_swing; }

	void setStepResolution(std::uint32_t steps); // 16, 32, or 64
	std::uint32_t stepResolution() const;

	void setGraphEditorMode(GraphEditorMode mode) { m_graphMode = mode; }
	GraphEditorMode graphEditorMode() const { return m_graphMode; }

	// Step operations on the active pattern
	static std::size_t beatGroupIndex(std::size_t stepIndex) { return stepIndex / 4; }
	static bool isAccentBeatGroup(std::size_t stepIndex) { return (stepIndex / 4) % 2 == 1; }

	bool setStep(std::uint32_t channelId, std::size_t stepIndex, bool active);
	bool toggleStep(std::uint32_t channelId, std::size_t stepIndex);
	bool setStepRelease(std::uint32_t channelId, std::size_t stepIndex, std::uint8_t release);
	bool setStepShiftNudge(std::uint32_t channelId, std::size_t stepIndex, std::int8_t shift);
	bool setStepRepeat(std::uint32_t channelId, std::size_t stepIndex, std::uint8_t repeat);
	StepExtendedMeta stepExtendedMeta(std::uint32_t channelId, std::size_t stepIndex) const;

	// Enhanced FL-style step sequencer context actions & Advanced Looping
	bool setChannelLoopLength(std::uint32_t channelId, std::uint32_t steps);
	std::uint32_t channelLoopLength(std::uint32_t channelId) const;
	std::size_t fillEachNSteps(std::uint32_t channelId, std::size_t n);
	bool shiftChannelSteps(std::uint32_t channelId, int deltaSteps);
	std::size_t randomizeChannelSteps(std::uint32_t channelId, std::uint32_t seed, float density01 = 0.35f);
	bool clearChannelSteps(std::uint32_t channelId);
	std::vector<PianoRollNoteExport> sendChannelToPianoRoll(std::uint32_t channelId, int midiKey = 60, int ticksPerStep = 12) const;
	bool setStepVelocity(std::uint32_t channelId, std::size_t stepIndex, std::uint8_t velocity);
	bool setStepPitch(std::uint32_t channelId, std::size_t stepIndex, std::int8_t pitchOffset);
	bool setStepPan(std::uint32_t channelId, std::size_t stepIndex, std::int8_t pan);

	// Compute swing-adjusted tick offset for a step index (even/odd 16th-note pairs)
	double computeStepTick(std::size_t stepIndex, int ticksPerBar = 192) const;

	// Collect all audible trigger events in the active pattern for rendering/playback
	std::vector<TriggerEvent> collectActiveTriggers(int ticksPerBar = 192) const;

	PatternManager* patternManager() const { return m_patterns; }

private:
	PatternManager* m_patterns = nullptr;
	std::uint32_t m_nextChannelId = 1;
	float m_swing = 0.0f;
	GraphEditorMode m_graphMode = GraphEditorMode::Velocity;
	std::vector<RackChannel> m_channels;
	std::unordered_map<std::uint64_t, StepExtendedMeta> m_stepMeta;
	static std::uint64_t stepMetaKey(std::uint32_t chId, std::size_t stepIdx)
	{
		return (static_cast<std::uint64_t>(chId) << 32) | static_cast<std::uint64_t>(stepIdx & 0xFFFFFFFFu);
	}
};

} // namespace lmms::studio

#endif // LMMS_CHANNEL_RACK_H

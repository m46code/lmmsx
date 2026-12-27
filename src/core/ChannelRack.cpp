/*
 * ChannelRack.cpp - FL-style Channel Rack step sequencer implementation
 */

#include "ChannelRack.h"

#include <algorithm>
#include <random>

namespace lmms::studio
{

ChannelRack::ChannelRack(PatternManager* patterns)
	: m_patterns(patterns)
{
}

std::uint32_t ChannelRack::addChannel(const std::string& name, int mixerTrack, std::uint32_t colorRgb)
{
	RackChannel ch;
	ch.id = m_nextChannelId++;
	ch.name = name.empty() ? ("Channel " + std::to_string(ch.id)) : name;
	ch.mixerTrack = std::max(0, mixerTrack);
	ch.colorRgb = colorRgb;
	m_channels.push_back(std::move(ch));
	return m_channels.back().id;
}

bool ChannelRack::removeChannel(std::uint32_t channelId)
{
	auto it = std::find_if(m_channels.begin(), m_channels.end(),
		[channelId](const RackChannel& c) { return c.id == channelId; });
	if (it == m_channels.end()) { return false; }
	m_channels.erase(it);
	return true;
}

RackChannel* ChannelRack::findChannel(std::uint32_t channelId)
{
	auto it = std::find_if(m_channels.begin(), m_channels.end(),
		[channelId](const RackChannel& c) { return c.id == channelId; });
	return (it != m_channels.end()) ? &(*it) : nullptr;
}

const RackChannel* ChannelRack::findChannel(std::uint32_t channelId) const
{
	auto it = std::find_if(m_channels.begin(), m_channels.end(),
		[channelId](const RackChannel& c) { return c.id == channelId; });
	return (it != m_channels.end()) ? &(*it) : nullptr;
}

bool ChannelRack::setChannelMute(std::uint32_t channelId, bool muted)
{
	auto* ch = findChannel(channelId);
	if (!ch) { return false; }
	ch->muted = muted;
	return true;
}

bool ChannelRack::setChannelSolo(std::uint32_t channelId, bool solo)
{
	auto* ch = findChannel(channelId);
	if (!ch) { return false; }
	ch->solo = solo;
	return true;
}

bool ChannelRack::setChannelSelected(std::uint32_t channelId, bool selected)
{
	auto* ch = findChannel(channelId);
	if (!ch) { return false; }
	ch->selected = selected;
	return true;
}

bool ChannelRack::setChannelPan(std::uint32_t channelId, float pan)
{
	auto* ch = findChannel(channelId);
	if (!ch) { return false; }
	ch->pan = std::clamp(pan, -1.0f, 1.0f);
	return true;
}

bool ChannelRack::setChannelVolume(std::uint32_t channelId, float volume)
{
	auto* ch = findChannel(channelId);
	if (!ch) { return false; }
	ch->volume = std::clamp(volume, 0.0f, 1.0f);
	return true;
}

bool ChannelRack::setChannelMixerTrack(std::uint32_t channelId, int mixerTrack)
{
	auto* ch = findChannel(channelId);
	if (!ch) { return false; }
	ch->mixerTrack = std::max(0, mixerTrack);
	return true;
}

bool ChannelRack::togglePianoRollPreview(std::uint32_t channelId)
{
	auto* ch = findChannel(channelId);
	if (!ch) { return false; }
	ch->pianoRollPreview = !ch->pianoRollPreview;
	return true;
}

bool ChannelRack::isChannelAudible(std::uint32_t channelId) const
{
	const auto* ch = findChannel(channelId);
	if (!ch || ch->muted) { return false; }
	bool anySolo = false;
	for (const auto& c : m_channels)
	{
		if (c.solo)
		{
			anySolo = true;
			break;
		}
	}
	return anySolo ? ch->solo : true;
}

int ChannelRack::routeSelectedToNextFreeMixerTrack(int startTrack)
{
	int candidate = std::max(1, startTrack);
	auto isUsed = [this](int track) {
		for (const auto& c : m_channels)
		{
			if (c.mixerTrack == track) { return true; }
		}
		return false;
	};
	int assignedCount = 0;
	for (auto& c : m_channels)
	{
		if (!c.selected) { continue; }
		while (isUsed(candidate))
		{
			++candidate;
		}
		c.mixerTrack = candidate++;
		++assignedCount;
	}
	return assignedCount;
}

void ChannelRack::setSwing(float swing01)
{
	m_swing = std::clamp(swing01, 0.0f, 1.0f);
}

void ChannelRack::setStepResolution(std::uint32_t steps)
{
	if (!m_patterns) { return; }
	m_patterns->setPatternStepCount(m_patterns->activePatternId(), steps);
}

std::uint32_t ChannelRack::stepResolution() const
{
	if (!m_patterns) { return 16; }
	const auto* p = m_patterns->findPattern(m_patterns->activePatternId());
	return p ? p->stepCount : 16;
}

bool ChannelRack::toggleStep(std::uint32_t channelId, std::size_t stepIndex)
{
	if (!m_patterns || !findChannel(channelId)) { return false; }
	const std::uint32_t pid = m_patterns->activePatternId();
	StepData st = m_patterns->getStep(pid, channelId, stepIndex);
	st.active = !st.active;
	return m_patterns->setStep(pid, channelId, stepIndex, st);
}

bool ChannelRack::setStepVelocity(std::uint32_t channelId, std::size_t stepIndex, std::uint8_t velocity)
{
	if (!m_patterns || !findChannel(channelId)) { return false; }
	const std::uint32_t pid = m_patterns->activePatternId();
	StepData st = m_patterns->getStep(pid, channelId, stepIndex);
	st.velocity = std::clamp<std::uint8_t>(velocity, 0, 127);
	return m_patterns->setStep(pid, channelId, stepIndex, st);
}

bool ChannelRack::setStepPitch(std::uint32_t channelId, std::size_t stepIndex, std::int8_t pitchOffset)
{
	if (!m_patterns || !findChannel(channelId)) { return false; }
	const std::uint32_t pid = m_patterns->activePatternId();
	StepData st = m_patterns->getStep(pid, channelId, stepIndex);
	st.pitchOffset = std::clamp<std::int8_t>(pitchOffset, -24, 24);
	return m_patterns->setStep(pid, channelId, stepIndex, st);
}

bool ChannelRack::setStepPan(std::uint32_t channelId, std::size_t stepIndex, std::int8_t pan)
{
	if (!m_patterns || !findChannel(channelId)) { return false; }
	const std::uint32_t pid = m_patterns->activePatternId();
	StepData st = m_patterns->getStep(pid, channelId, stepIndex);
	st.pan = std::clamp<std::int8_t>(pan, -64, 64);
	return m_patterns->setStep(pid, channelId, stepIndex, st);
}

double ChannelRack::computeStepTick(std::size_t stepIndex, int ticksPerBar) const
{
	const double ticksPerStep = static_cast<double>(ticksPerBar) / 16.0;
	double tick = static_cast<double>(stepIndex) * ticksPerStep;
	if ((stepIndex % 2) == 1)
	{
		// Delay every odd 16th-note step by up to 1/3 of a step at 100% swing
		tick += static_cast<double>(m_swing) * (ticksPerStep / 3.0);
	}
	return tick;
}

std::vector<TriggerEvent> ChannelRack::collectActiveTriggers(int ticksPerBar) const
{
	std::vector<TriggerEvent> out;
	if (!m_patterns) { return out; }
	const std::uint32_t pid = m_patterns->activePatternId();
	const auto* pat = m_patterns->findPattern(pid);
	if (!pat) { return out; }

	for (const auto& ch : m_channels)
	{
		if (!isChannelAudible(ch.id)) { continue; }
		for (std::size_t s = 0; s < pat->stepCount; ++s)
		{
			const StepData st = m_patterns->getStep(pid, ch.id, s);
			if (!st.active) { continue; }
			TriggerEvent ev;
			ev.channelId = ch.id;
			ev.stepIndex = s;
			ev.tickOffset = computeStepTick(s, ticksPerBar) + (static_cast<double>(st.fineShift) / 127.0) * (ticksPerBar / 64.0);
			ev.velocity = st.velocity;
			ev.pitchOffset = st.pitchOffset;
			ev.pan = st.pan;
			out.push_back(ev);
		}
	}
	return out;
}


bool ChannelRack::setStep(std::uint32_t channelId, std::size_t stepIndex, bool active)
{
	if (!m_patterns) { return false; }
	const std::uint32_t pid = m_patterns->activePatternId();
	auto st = m_patterns->getStep(pid, channelId, stepIndex);
	st.active = active;
	return m_patterns->setStep(pid, channelId, stepIndex, st);
}

bool ChannelRack::setStepRelease(std::uint32_t channelId, std::size_t stepIndex, std::uint8_t release)
{
	if (!findChannel(channelId)) { return false; }
	auto& meta = m_stepMeta[stepMetaKey(channelId, stepIndex)];
	meta.release = std::min<std::uint8_t>(release, 127);
	return true;
}

bool ChannelRack::setStepShiftNudge(std::uint32_t channelId, std::size_t stepIndex, std::int8_t shift)
{
	if (!findChannel(channelId)) { return false; }
	auto& meta = m_stepMeta[stepMetaKey(channelId, stepIndex)];
	meta.shiftNudge = static_cast<std::int8_t>(std::clamp<int>(shift, -64, 63));
	return true;
}

bool ChannelRack::setStepRepeat(std::uint32_t channelId, std::size_t stepIndex, std::uint8_t repeat)
{
	if (!findChannel(channelId)) { return false; }
	auto& meta = m_stepMeta[stepMetaKey(channelId, stepIndex)];
	meta.repeat = static_cast<std::uint8_t>(std::clamp<int>(repeat, 1, 8));
	return true;
}

StepExtendedMeta ChannelRack::stepExtendedMeta(std::uint32_t channelId, std::size_t stepIndex) const
{
	const auto it = m_stepMeta.find(stepMetaKey(channelId, stepIndex));
	return (it != m_stepMeta.end()) ? it->second : StepExtendedMeta{};
}

bool ChannelRack::setChannelLoopLength(std::uint32_t channelId, std::uint32_t steps)
{
	auto* ch = findChannel(channelId);
	if (!ch) { return false; }
	ch->loopLengthSteps = (steps == 0) ? 0u : std::clamp<std::uint32_t>(steps, 1u, 64u);
	return true;
}

std::uint32_t ChannelRack::channelLoopLength(std::uint32_t channelId) const
{
	const auto* ch = findChannel(channelId);
	if (!ch) { return stepResolution(); }
	return (ch->loopLengthSteps > 0) ? ch->loopLengthSteps : stepResolution();
}

std::size_t ChannelRack::fillEachNSteps(std::uint32_t channelId, std::size_t n)
{
	if (!m_patterns || n == 0 || !findChannel(channelId)) { return 0; }
	const std::uint32_t pid = m_patterns->activePatternId();
	const std::uint32_t len = channelLoopLength(channelId);
	std::size_t count = 0;
	for (std::uint32_t s = 0; s < len; ++s)
	{
		auto st = m_patterns->getStep(pid, channelId, s);
		st.active = (s % n == 0);
		if (st.active) { ++count; }
		m_patterns->setStep(pid, channelId, s, st);
	}
	return count;
}

bool ChannelRack::shiftChannelSteps(std::uint32_t channelId, int deltaSteps)
{
	if (!m_patterns || !findChannel(channelId)) { return false; }
	const std::uint32_t len = channelLoopLength(channelId);
	if (len == 0) { return false; }
	const std::uint32_t pid = m_patterns->activePatternId();

	std::vector<StepData> snap;
	snap.reserve(len);
	for (std::uint32_t s = 0; s < len; ++s)
	{
		snap.push_back(m_patterns->getStep(pid, channelId, s));
	}
	const int ilen = static_cast<int>(len);
	for (int s = 0; s < ilen; ++s)
	{
		int dst = (s + deltaSteps) % ilen;
		if (dst < 0) { dst += ilen; }
		m_patterns->setStep(pid, channelId, static_cast<std::size_t>(dst), snap[static_cast<std::size_t>(s)]);
	}
	return true;
}

std::size_t ChannelRack::randomizeChannelSteps(std::uint32_t channelId, std::uint32_t seed, float density01)
{
	if (!m_patterns || !findChannel(channelId)) { return 0; }
	const std::uint32_t pid = m_patterns->activePatternId();
	const std::uint32_t len = channelLoopLength(channelId);
	const float d = std::clamp(density01, 0.0f, 1.0f);
	std::mt19937 rng(seed);
	std::uniform_real_distribution<float> dist(0.0f, 1.0f);
	std::size_t activeCount = 0;
	for (std::uint32_t s = 0; s < len; ++s)
	{
		auto st = m_patterns->getStep(pid, channelId, s);
		st.active = (dist(rng) < d);
		if (st.active) { ++activeCount; }
		m_patterns->setStep(pid, channelId, s, st);
	}
	return activeCount;
}

bool ChannelRack::clearChannelSteps(std::uint32_t channelId)
{
	if (!m_patterns || !findChannel(channelId)) { return false; }
	const std::uint32_t pid = m_patterns->activePatternId();
	const std::uint32_t len = channelLoopLength(channelId);
	for (std::uint32_t s = 0; s < len; ++s)
	{
		auto st = m_patterns->getStep(pid, channelId, s);
		st.active = false;
		m_patterns->setStep(pid, channelId, s, st);
	}
	return true;
}

std::vector<PianoRollNoteExport> ChannelRack::sendChannelToPianoRoll(
	std::uint32_t channelId, int midiKey, int ticksPerStep) const
{
	std::vector<PianoRollNoteExport> notes;
	if (!m_patterns || !findChannel(channelId) || ticksPerStep <= 0) { return notes; }
	const std::uint32_t pid = m_patterns->activePatternId();
	const std::uint32_t len = channelLoopLength(channelId);

	for (std::uint32_t s = 0; s < len; ++s)
	{
		const auto st = m_patterns->getStep(pid, channelId, s);
		if (!st.active) { continue; }
		const auto meta = stepExtendedMeta(channelId, s);
		const int reps = std::max<int>(1, meta.repeat);
		const int subLen = std::max(1, ticksPerStep / reps);
		for (int r = 0; r < reps; ++r)
		{
			PianoRollNoteExport n;
			n.midiKey = std::clamp(midiKey + static_cast<int>(st.pitchOffset), 0, 127);
			n.startTick = std::max(0, static_cast<int>(s) * ticksPerStep + r * subLen + meta.shiftNudge);
			n.lengthTicks = subLen;
			n.velocity = st.velocity;
			n.pan = st.pan;
			n.finePitch = st.pitchOffset;
			notes.push_back(n);
		}
	}
	return notes;
}

} // namespace lmms::studio

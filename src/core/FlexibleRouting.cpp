/*
 * FlexibleRouting.cpp - Reaper-style 1-to-1 track/mixer routing & FL Mobile sub-lanes
 *
 * Clean-room original C++17 implementation for LMMS 1.3.0-alpha.2.
 * Pure ASCII; Windows 10 MSVC / MinGW-w64 safe.
 */

#include "FlexibleRouting.h"

#include <algorithm>
#include <cmath>
#include <queue>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace lmms::studio
{

namespace
{
constexpr double kPi = 3.14159265358979323846;

std::string escapeToken(const std::string& s)
{
	std::string out;
	out.reserve(s.size());
	for (char c : s)
	{
		if (c == '\\') { out += "\\\\"; }
		else if (c == '\t') { out += "\\t"; }
		else if (c == '\n') { out += "\\n"; }
		else if (c == '\r') { out += "\\r"; }
		else { out += c; }
	}
	return out;
}

std::string unescapeToken(const std::string& s)
{
	std::string out;
	out.reserve(s.size());
	for (std::size_t i = 0; i < s.size(); ++i)
	{
		if (s[i] == '\\' && i + 1 < s.size())
		{
			const char n = s[++i];
			if (n == 't') { out += '\t'; }
			else if (n == 'n') { out += '\n'; }
			else if (n == 'r') { out += '\r'; }
			else { out += n; }
		}
		else
		{
			out += s[i];
		}
	}
	return out;
}

std::vector<std::string> splitTab(const std::string& line)
{
	std::vector<std::string> parts;
	std::size_t start = 0;
	while (start <= line.size())
	{
		const std::size_t pos = line.find('\t', start);
		if (pos == std::string::npos)
		{
			parts.push_back(line.substr(start));
			break;
		}
		parts.push_back(line.substr(start, pos - start));
		start = pos + 1;
	}
	return parts;
}
} // namespace

std::uint32_t FlexibleRouting::resolvePrimaryId(std::uint32_t trackOrChannelId) const
{
	if (const auto* t = findTrack(trackOrChannelId))
	{
		return t->isSubTrack ? t->parentTrackId : t->id;
	}
	if (findMixerChannel(trackOrChannelId) != nullptr)
	{
		return trackOrChannelId;
	}
	return 0;
}

std::uint32_t FlexibleRouting::addTrack(const std::string& name, bool isFolder,
	std::uint32_t colorRgb)
{
	const std::uint32_t id = m_nextTrackId++;
	const std::string resolvedName = name.empty() ? ("Track " + std::to_string(id)) : name;

	UniversalTrack t;
	t.id = id;
	t.name = resolvedName;
	t.colorRgb = colorRgb;
	t.isFolder = isFolder;
	t.mixerChannelId = id;
	t.isSubTrack = false;
	t.parentTrackId = 0;
	t.lanesCollapsed = false;
	m_tracks.push_back(std::move(t));

	MixerChannel ch;
	ch.id = id;
	ch.name = resolvedName;
	ch.colorRgb = colorRgb;
	ch.muted = false;
	ch.solo = false;
	ch.soloSafe = false;
	ch.volume = 1.0f;
	ch.pan = 0.0f;
	ch.stereoWidth = 1.0f;
	ch.panLaw = PanLaw::EqualPowerMinus3dB;
	ch.collapsedLanes = false;
	m_mixerChannels.push_back(std::move(ch));

	return id;
}

std::uint32_t FlexibleRouting::addMixerChannel(const std::string& name,
	std::uint32_t colorRgb)
{
	return addTrack(name, false, colorRgb);
}

bool FlexibleRouting::removeSubTrack(std::uint32_t subTrackId)
{
	auto it = std::find_if(m_tracks.begin(), m_tracks.end(),
		[subTrackId](const UniversalTrack& t) { return t.id == subTrackId && t.isSubTrack; });
	if (it == m_tracks.end()) { return false; }

	m_sends.erase(std::remove_if(m_sends.begin(), m_sends.end(),
		[subTrackId](const TrackSend& s) {
			return s.sourceTrackId == subTrackId || s.destTrackId == subTrackId;
		}),
		m_sends.end());
	m_tracks.erase(it);
	return true;
}

bool FlexibleRouting::removeTrack(std::uint32_t trackId)
{
	auto it = std::find_if(m_tracks.begin(), m_tracks.end(),
		[trackId](const UniversalTrack& t) { return t.id == trackId; });
	if (it == m_tracks.end()) { return false; }

	if (it->isSubTrack)
	{
		return removeSubTrack(trackId);
	}

	// Primary track removal: delete paired mixer channel and all child sub-tracks
	std::unordered_set<std::uint32_t> removedIds;
	removedIds.insert(trackId);
	for (const auto& t : m_tracks)
	{
		if (t.isSubTrack && t.parentTrackId == trackId)
		{
			removedIds.insert(t.id);
		}
	}

	// Unparent folder children that pointed to this primary track
	for (auto& t : m_tracks)
	{
		if (t.parentFolderId == trackId) { t.parentFolderId = 0; }
	}

	m_sends.erase(std::remove_if(m_sends.begin(), m_sends.end(),
		[&removedIds](const TrackSend& s) {
			return removedIds.count(s.sourceTrackId) > 0 || removedIds.count(s.destTrackId) > 0;
		}),
		m_sends.end());

	m_tracks.erase(std::remove_if(m_tracks.begin(), m_tracks.end(),
		[&removedIds](const UniversalTrack& t) { return removedIds.count(t.id) > 0; }),
		m_tracks.end());

	m_mixerChannels.erase(std::remove_if(m_mixerChannels.begin(), m_mixerChannels.end(),
		[trackId](const MixerChannel& ch) { return ch.id == trackId; }),
		m_mixerChannels.end());

	return true;
}

bool FlexibleRouting::removeMixerChannel(std::uint32_t channelId)
{
	return removeTrack(channelId);
}

UniversalTrack* FlexibleRouting::findTrack(std::uint32_t trackId)
{
	auto it = std::find_if(m_tracks.begin(), m_tracks.end(),
		[trackId](const UniversalTrack& t) { return t.id == trackId; });
	return (it != m_tracks.end()) ? &(*it) : nullptr;
}

const UniversalTrack* FlexibleRouting::findTrack(std::uint32_t trackId) const
{
	auto it = std::find_if(m_tracks.begin(), m_tracks.end(),
		[trackId](const UniversalTrack& t) { return t.id == trackId; });
	return (it != m_tracks.end()) ? &(*it) : nullptr;
}

MixerChannel* FlexibleRouting::findMixerChannel(std::uint32_t channelId)
{
	auto it = std::find_if(m_mixerChannels.begin(), m_mixerChannels.end(),
		[channelId](const MixerChannel& ch) { return ch.id == channelId; });
	return (it != m_mixerChannels.end()) ? &(*it) : nullptr;
}

const MixerChannel* FlexibleRouting::findMixerChannel(std::uint32_t channelId) const
{
	auto it = std::find_if(m_mixerChannels.begin(), m_mixerChannels.end(),
		[channelId](const MixerChannel& ch) { return ch.id == channelId; });
	return (it != m_mixerChannels.end()) ? &(*it) : nullptr;
}

std::vector<const UniversalTrack*> FlexibleRouting::orderedDisplayTracks(bool includeCollapsed) const
{
	std::vector<const UniversalTrack*> out;
	out.reserve(m_tracks.size());
	for (const auto& primary : m_tracks)
	{
		if (primary.isSubTrack) { continue; }
		out.push_back(&primary);
		if (!includeCollapsed && primary.lanesCollapsed) { continue; }
		for (const auto& sub : m_tracks)
		{
			if (sub.isSubTrack && sub.parentTrackId == primary.id)
			{
				out.push_back(&sub);
			}
		}
	}
	return out;
}

std::uint32_t FlexibleRouting::addSubTrack(std::uint32_t parentTrackOrChannelId,
	const std::string& name)
{
	const std::uint32_t primaryId = resolvePrimaryId(parentTrackOrChannelId);
	if (primaryId == 0) { return 0; }

	const UniversalTrack* primary = findTrack(primaryId);
	if (!primary) { return 0; }

	const std::size_t existingCount = subTracksForChannel(primary->mixerChannelId).size();
	const std::uint32_t id = m_nextTrackId++;

	UniversalTrack sub;
	sub.id = id;
	sub.name = name.empty()
		? (primary->name + " Lane " + std::to_string(existingCount + 2))
		: name;
	sub.colorRgb = primary->colorRgb;
	sub.parentFolderId = primary->parentFolderId;
	sub.isFolder = false;
	sub.muted = false;
	sub.solo = false;
	sub.soloSafe = primary->soloSafe;
	sub.volume = primary->volume;
	sub.pan = primary->pan;
	sub.stereoWidth = primary->stereoWidth;
	sub.panLaw = primary->panLaw;
	sub.automationLaneVisible = false;
	sub.mixerChannelId = primary->mixerChannelId;
	sub.isSubTrack = true;
	sub.parentTrackId = primary->id;
	sub.lanesCollapsed = false;

	m_tracks.push_back(std::move(sub));
	return id;
}

bool FlexibleRouting::renameSubTrack(std::uint32_t subTrackId, const std::string& name)
{
	auto* t = findTrack(subTrackId);
	if (!t || !t->isSubTrack || name.empty()) { return false; }
	t->name = name;
	return true;
}

std::vector<std::uint32_t> FlexibleRouting::subTracksForChannel(std::uint32_t channelId) const
{
	std::vector<std::uint32_t> out;
	for (const auto& t : m_tracks)
	{
		if (t.isSubTrack && t.mixerChannelId == channelId)
		{
			out.push_back(t.id);
		}
	}
	return out;
}

std::uint32_t FlexibleRouting::primaryTrackForChannel(std::uint32_t channelId) const
{
	for (const auto& t : m_tracks)
	{
		if (!t.isSubTrack && t.mixerChannelId == channelId)
		{
			return t.id;
		}
	}
	return 0;
}

bool FlexibleRouting::setLanesCollapsed(std::uint32_t primaryTrackOrChannelId, bool collapsed)
{
	const std::uint32_t primaryId = resolvePrimaryId(primaryTrackOrChannelId);
	auto* t = findTrack(primaryId);
	if (!t) { return false; }
	t->lanesCollapsed = collapsed;
	if (auto* ch = findMixerChannel(t->mixerChannelId))
	{
		ch->collapsedLanes = collapsed;
	}
	return true;
}

bool FlexibleRouting::renameTrack(std::uint32_t trackId, const std::string& name)
{
	auto* t = findTrack(trackId);
	if (!t || name.empty()) { return false; }
	t->name = name;
	if (!t->isSubTrack)
	{
		if (auto* ch = findMixerChannel(t->mixerChannelId))
		{
			ch->name = name;
		}
	}
	return true;
}

bool FlexibleRouting::renameMixerChannel(std::uint32_t channelId, const std::string& name)
{
	auto* ch = findMixerChannel(channelId);
	if (!ch || name.empty()) { return false; }
	ch->name = name;
	if (auto* t = findTrack(primaryTrackForChannel(channelId)))
	{
		t->name = name;
	}
	return true;
}

bool FlexibleRouting::setTrackColor(std::uint32_t trackId, std::uint32_t colorRgb)
{
	auto* t = findTrack(trackId);
	if (!t) { return false; }
	t->colorRgb = colorRgb;
	if (!t->isSubTrack)
	{
		if (auto* ch = findMixerChannel(t->mixerChannelId))
		{
			ch->colorRgb = colorRgb;
		}
	}
	return true;
}

bool FlexibleRouting::setMixerChannelColor(std::uint32_t channelId, std::uint32_t colorRgb)
{
	auto* ch = findMixerChannel(channelId);
	if (!ch) { return false; }
	ch->colorRgb = colorRgb;
	if (auto* t = findTrack(primaryTrackForChannel(channelId)))
	{
		t->colorRgb = colorRgb;
	}
	return true;
}

bool FlexibleRouting::setTrackMuted(std::uint32_t trackId, bool muted)
{
	auto* t = findTrack(trackId);
	if (!t) { return false; }
	t->muted = muted;
	if (!t->isSubTrack)
	{
		if (auto* ch = findMixerChannel(t->mixerChannelId))
		{
			ch->muted = muted;
		}
	}
	return true;
}

bool FlexibleRouting::setMixerChannelMuted(std::uint32_t channelId, bool muted)
{
	auto* ch = findMixerChannel(channelId);
	if (!ch) { return false; }
	ch->muted = muted;
	if (auto* t = findTrack(primaryTrackForChannel(channelId)))
	{
		t->muted = muted;
	}
	return true;
}

bool FlexibleRouting::setTrackSolo(std::uint32_t trackId, bool solo)
{
	auto* t = findTrack(trackId);
	if (!t) { return false; }
	t->solo = solo;
	if (!t->isSubTrack)
	{
		if (auto* ch = findMixerChannel(t->mixerChannelId))
		{
			ch->solo = solo;
		}
	}
	return true;
}

bool FlexibleRouting::setMixerChannelSolo(std::uint32_t channelId, bool solo)
{
	auto* ch = findMixerChannel(channelId);
	if (!ch) { return false; }
	ch->solo = solo;
	if (auto* t = findTrack(primaryTrackForChannel(channelId)))
	{
		t->solo = solo;
	}
	return true;
}

bool FlexibleRouting::setTrackVolume(std::uint32_t trackId, float volume)
{
	auto* t = findTrack(trackId);
	if (!t) { return false; }
	const float clamped = std::clamp(volume, 0.0f, 4.0f);
	t->volume = clamped;
	if (!t->isSubTrack)
	{
		if (auto* ch = findMixerChannel(t->mixerChannelId))
		{
			ch->volume = clamped;
		}
	}
	return true;
}

bool FlexibleRouting::setMixerChannelVolume(std::uint32_t channelId, float volume)
{
	auto* ch = findMixerChannel(channelId);
	if (!ch) { return false; }
	const float clamped = std::clamp(volume, 0.0f, 4.0f);
	ch->volume = clamped;
	if (auto* t = findTrack(primaryTrackForChannel(channelId)))
	{
		t->volume = clamped;
	}
	return true;
}

bool FlexibleRouting::setTrackPan(std::uint32_t trackId, float pan)
{
	auto* t = findTrack(trackId);
	if (!t) { return false; }
	const float clamped = std::clamp(pan, -1.0f, 1.0f);
	t->pan = clamped;
	if (!t->isSubTrack)
	{
		if (auto* ch = findMixerChannel(t->mixerChannelId))
		{
			ch->pan = clamped;
		}
	}
	return true;
}

bool FlexibleRouting::setMixerChannelPan(std::uint32_t channelId, float pan)
{
	auto* ch = findMixerChannel(channelId);
	if (!ch) { return false; }
	const float clamped = std::clamp(pan, -1.0f, 1.0f);
	ch->pan = clamped;
	if (auto* t = findTrack(primaryTrackForChannel(channelId)))
	{
		t->pan = clamped;
	}
	return true;
}

bool FlexibleRouting::addFxToChannel(std::uint32_t channelId, const std::string& fxName)
{
	auto* ch = findMixerChannel(channelId);
	if (!ch || fxName.empty()) { return false; }
	ch->fxChain.push_back(fxName);
	return true;
}

bool FlexibleRouting::isReachable(std::uint32_t fromId, std::uint32_t targetId) const
{
	if (fromId == targetId) { return true; }
	std::unordered_set<std::uint32_t> visited;
	std::queue<std::uint32_t> q;
	q.push(fromId);
	visited.insert(fromId);

	while (!q.empty())
	{
		const std::uint32_t cur = q.front();
		q.pop();
		if (const auto* t = findTrack(cur))
		{
			if (t->parentFolderId != 0)
			{
				if (t->parentFolderId == targetId) { return true; }
				if (visited.insert(t->parentFolderId).second) { q.push(t->parentFolderId); }
			}
		}
		for (const auto& s : m_sends)
		{
			if (s.sourceTrackId == cur)
			{
				if (s.destTrackId == targetId) { return true; }
				if (visited.insert(s.destTrackId).second) { q.push(s.destTrackId); }
			}
		}
	}
	return false;
}

bool FlexibleRouting::wouldCreateCycle(std::uint32_t sourceId, std::uint32_t destId) const
{
	return isReachable(destId, sourceId);
}

bool FlexibleRouting::setParentFolder(std::uint32_t childTrackId, std::uint32_t folderTrackId)
{
	auto* child = findTrack(childTrackId);
	if (!child) { return false; }
	if (folderTrackId == 0)
	{
		child->parentFolderId = 0;
		return true;
	}
	auto* folder = findTrack(folderTrackId);
	if (!folder || !folder->isFolder) { return false; }
	if (wouldCreateCycle(childTrackId, folderTrackId)) { return false; }
	child->parentFolderId = folderTrackId;
	return true;
}

std::uint32_t FlexibleRouting::addSend(std::uint32_t sourceId, std::uint32_t destId,
	SendTapPoint tap, float gain, int dstChannelOffset)
{
	if (!findTrack(sourceId) || !findTrack(destId)) { return 0; }
	if (wouldCreateCycle(sourceId, destId)) { return 0; }
	TrackSend s;
	s.sendId = m_nextSendId++;
	s.sourceTrackId = sourceId;
	s.destTrackId = destId;
	s.tap = tap;
	s.gain = std::clamp(gain, 0.0f, 4.0f);
	s.dstChannelOffset = std::max(0, dstChannelOffset);
	m_sends.push_back(s);
	return s.sendId;
}

bool FlexibleRouting::removeSend(std::uint32_t sendId)
{
	auto it = std::find_if(m_sends.begin(), m_sends.end(),
		[sendId](const TrackSend& s) { return s.sendId == sendId; });
	if (it == m_sends.end()) { return false; }
	m_sends.erase(it);
	return true;
}

std::vector<TrackSend> FlexibleRouting::receivesForTrack(std::uint32_t destTrackId) const
{
	std::vector<TrackSend> out;
	for (const auto& s : m_sends)
	{
		if (s.destTrackId == destTrackId) { out.push_back(s); }
	}
	return out;
}

bool FlexibleRouting::isTrackAudible(std::uint32_t trackId) const
{
	const auto* t = findTrack(trackId);
	if (!t || t->muted) { return false; }

	// If routed to a muted mixer channel, lane is silenced
	if (const auto* ch = findMixerChannel(t->mixerChannelId))
	{
		if (ch->muted) { return false; }
	}

	// Walk parent folders for mute
	std::uint32_t pid = t->parentFolderId;
	int guard = 0;
	while (pid != 0 && guard++ < 128)
	{
		const auto* p = findTrack(pid);
		if (!p) { break; }
		if (p->muted) { return false; }
		pid = p->parentFolderId;
	}

	bool anySolo = false;
	for (const auto& tr : m_tracks)
	{
		if (tr.solo) { anySolo = true; break; }
	}
	if (!anySolo) { return true; }
	if (t->solo || t->soloSafe) { return true; }
	if (t->isSubTrack)
	{
		if (const auto* parent = findTrack(t->parentTrackId))
		{
			if (parent->solo || parent->soloSafe) { return true; }
		}
	}
	return false;
}

void FlexibleRouting::computePanGains(float pan, PanLaw law, float& outLeft, float& outRight)
{
	const double p = static_cast<double>(std::clamp(pan, -1.0f, 1.0f));
	const double norm = 0.5 * (p + 1.0); // 0 = L, 1 = R
	switch (law)
	{
	case PanLaw::Linear0dB:
		outLeft = static_cast<float>(std::min(1.0, (1.0 - p)));
		outRight = static_cast<float>(std::min(1.0, (1.0 + p)));
		break;
	case PanLaw::EqualPowerMinus3dB:
		outLeft = static_cast<float>(std::cos(norm * kPi * 0.5));
		outRight = static_cast<float>(std::sin(norm * kPi * 0.5));
		break;
	case PanLaw::BalancedMinus4_5dB:
		outLeft = static_cast<float>(std::pow(1.0 - norm, 0.75));
		outRight = static_cast<float>(std::pow(norm, 0.75));
		break;
	case PanLaw::BalancedMinus6dB:
		outLeft = static_cast<float>(1.0 - norm);
		outRight = static_cast<float>(norm);
		break;
	}
}

void FlexibleRouting::applyStereoWidth(float inL, float inR, float width, float& outL, float& outR)
{
	const float w = std::clamp(width, 0.0f, 2.0f);
	const float mid = 0.5f * (inL + inR);
	const float side = 0.5f * (inL - inR) * w;
	outL = mid + side;
	outR = mid - side;
}

std::vector<std::uint32_t> FlexibleRouting::processingOrder() const
{
	std::unordered_map<std::uint32_t, int> indegree;
	std::unordered_map<std::uint32_t, std::vector<std::uint32_t>> adj;
	for (const auto& t : m_tracks)
	{
		indegree[t.id] = 0;
	}
	for (const auto& t : m_tracks)
	{
		if (t.parentFolderId != 0 && indegree.count(t.parentFolderId))
		{
			adj[t.id].push_back(t.parentFolderId);
			indegree[t.parentFolderId]++;
		}
	}
	for (const auto& s : m_sends)
	{
		if (indegree.count(s.sourceTrackId) && indegree.count(s.destTrackId))
		{
			adj[s.sourceTrackId].push_back(s.destTrackId);
			indegree[s.destTrackId]++;
		}
	}

	std::queue<std::uint32_t> q;
	for (const auto& t : m_tracks)
	{
		if (indegree[t.id] == 0) { q.push(t.id); }
	}
	std::vector<std::uint32_t> order;
	while (!q.empty())
	{
		const std::uint32_t u = q.front();
		q.pop();
		order.push_back(u);
		for (std::uint32_t v : adj[u])
		{
			if (--indegree[v] == 0) { q.push(v); }
		}
	}
	return order;
}

void FlexibleRouting::applyRippleShift(std::vector<TimelineItem>& items, std::uint32_t editedTrackId,
	double editBar, double deltaBars) const
{
	if (m_rippleMode == RippleMode::Off || std::abs(deltaBars) < 1e-9) { return; }
	for (auto& item : items)
	{
		if (m_rippleMode == RippleMode::PerTrack && item.trackId != editedTrackId) { continue; }
		if (item.startBar >= editBar)
		{
			item.startBar = std::max(0.0, item.startBar + deltaBars);
		}
	}
}

bool FlexibleRouting::toggleAutomationLane(std::uint32_t trackId)
{
	auto* t = findTrack(trackId);
	if (!t) { return false; }
	t->automationLaneVisible = !t->automationLaneVisible;
	return true;
}

std::string FlexibleRouting::serialize() const
{
	std::ostringstream oss;
	oss << "FLEXROUTING\t1\n";
	oss << "NEXT\t" << m_nextTrackId << '\t' << m_nextSendId << '\t'
	    << static_cast<int>(m_rippleMode) << '\n';

	for (const auto& ch : m_mixerChannels)
	{
		oss << "MX\t" << ch.id << '\t' << escapeToken(ch.name) << '\t' << ch.colorRgb << '\t'
		    << (ch.muted ? 1 : 0) << '\t' << (ch.solo ? 1 : 0) << '\t'
		    << (ch.soloSafe ? 1 : 0) << '\t' << ch.volume << '\t' << ch.pan << '\t'
		    << ch.stereoWidth << '\t' << static_cast<int>(ch.panLaw) << '\t'
		    << (ch.collapsedLanes ? 1 : 0) << '\n';
		for (const auto& fx : ch.fxChain)
		{
			oss << "FX\t" << ch.id << '\t' << escapeToken(fx) << '\n';
		}
	}

	for (const auto& t : m_tracks)
	{
		oss << "TR\t" << t.id << '\t' << escapeToken(t.name) << '\t' << t.colorRgb << '\t'
		    << t.parentFolderId << '\t' << (t.isFolder ? 1 : 0) << '\t'
		    << (t.muted ? 1 : 0) << '\t' << (t.solo ? 1 : 0) << '\t'
		    << (t.soloSafe ? 1 : 0) << '\t' << t.volume << '\t' << t.pan << '\t'
		    << t.stereoWidth << '\t' << static_cast<int>(t.panLaw) << '\t'
		    << (t.automationLaneVisible ? 1 : 0) << '\t'
		    << t.mixerChannelId << '\t' << (t.isSubTrack ? 1 : 0) << '\t'
		    << t.parentTrackId << '\t' << (t.lanesCollapsed ? 1 : 0) << '\n';
	}

	for (const auto& s : m_sends)
	{
		oss << "SN\t" << s.sendId << '\t' << s.sourceTrackId << '\t' << s.destTrackId << '\t'
		    << static_cast<int>(s.tap) << '\t' << s.gain << '\t' << s.pan << '\t'
		    << s.srcChannelOffset << '\t' << s.dstChannelOffset << '\t'
		    << (s.muted ? 1 : 0) << '\n';
	}
	return oss.str();
}

bool FlexibleRouting::deserialize(const std::string& data)
{
	std::istringstream iss(data);
	std::string line;
	if (!std::getline(iss, line)) { return false; }
	if (!line.empty() && line.back() == '\r') { line.pop_back(); }
	const auto header = splitTab(line);
	if (header.size() < 2 || header[0] != "FLEXROUTING") { return false; }

	std::uint32_t nextTrackId = 1;
	std::uint32_t nextSendId = 1;
	RippleMode ripple = RippleMode::Off;
	std::vector<MixerChannel> channels;
	std::vector<UniversalTrack> tracks;
	std::vector<TrackSend> sends;

	while (std::getline(iss, line))
	{
		if (!line.empty() && line.back() == '\r') { line.pop_back(); }
		if (line.empty()) { continue; }
		const auto tok = splitTab(line);
		if (tok[0] == "NEXT" && tok.size() >= 4)
		{
			nextTrackId = static_cast<std::uint32_t>(std::stoul(tok[1]));
			nextSendId = static_cast<std::uint32_t>(std::stoul(tok[2]));
			ripple = static_cast<RippleMode>(std::stoi(tok[3]));
		}
		else if (tok[0] == "MX" && tok.size() >= 12)
		{
			MixerChannel ch;
			ch.id = static_cast<std::uint32_t>(std::stoul(tok[1]));
			ch.name = unescapeToken(tok[2]);
			ch.colorRgb = static_cast<std::uint32_t>(std::stoul(tok[3]));
			ch.muted = (tok[4] != "0");
			ch.solo = (tok[5] != "0");
			ch.soloSafe = (tok[6] != "0");
			ch.volume = std::stof(tok[7]);
			ch.pan = std::stof(tok[8]);
			ch.stereoWidth = std::stof(tok[9]);
			ch.panLaw = static_cast<PanLaw>(std::stoi(tok[10]));
			ch.collapsedLanes = (tok[11] != "0");
			channels.push_back(std::move(ch));
		}
		else if (tok[0] == "FX" && tok.size() >= 3)
		{
			const std::uint32_t chId = static_cast<std::uint32_t>(std::stoul(tok[1]));
			for (auto& ch : channels)
			{
				if (ch.id == chId)
				{
					ch.fxChain.push_back(unescapeToken(tok[2]));
					break;
				}
			}
		}
		else if (tok[0] == "TR" && tok.size() >= 18)
		{
			UniversalTrack t;
			t.id = static_cast<std::uint32_t>(std::stoul(tok[1]));
			t.name = unescapeToken(tok[2]);
			t.colorRgb = static_cast<std::uint32_t>(std::stoul(tok[3]));
			t.parentFolderId = static_cast<std::uint32_t>(std::stoul(tok[4]));
			t.isFolder = (tok[5] != "0");
			t.muted = (tok[6] != "0");
			t.solo = (tok[7] != "0");
			t.soloSafe = (tok[8] != "0");
			t.volume = std::stof(tok[9]);
			t.pan = std::stof(tok[10]);
			t.stereoWidth = std::stof(tok[11]);
			t.panLaw = static_cast<PanLaw>(std::stoi(tok[12]));
			t.automationLaneVisible = (tok[13] != "0");
			t.mixerChannelId = static_cast<std::uint32_t>(std::stoul(tok[14]));
			t.isSubTrack = (tok[15] != "0");
			t.parentTrackId = static_cast<std::uint32_t>(std::stoul(tok[16]));
			t.lanesCollapsed = (tok[17] != "0");
			tracks.push_back(std::move(t));
		}
		else if (tok[0] == "SN" && tok.size() >= 10)
		{
			TrackSend s;
			s.sendId = static_cast<std::uint32_t>(std::stoul(tok[1]));
			s.sourceTrackId = static_cast<std::uint32_t>(std::stoul(tok[2]));
			s.destTrackId = static_cast<std::uint32_t>(std::stoul(tok[3]));
			s.tap = static_cast<SendTapPoint>(std::stoi(tok[4]));
			s.gain = std::stof(tok[5]);
			s.pan = std::stof(tok[6]);
			s.srcChannelOffset = std::stoi(tok[7]);
			s.dstChannelOffset = std::stoi(tok[8]);
			s.muted = (tok[9] != "0");
			sends.push_back(s);
		}
	}

	m_nextTrackId = nextTrackId;
	m_nextSendId = nextSendId;
	m_rippleMode = ripple;
	m_mixerChannels = std::move(channels);
	m_tracks = std::move(tracks);
	m_sends = std::move(sends);
	return true;
}

} // namespace lmms::studio

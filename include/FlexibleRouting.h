/*
 * FlexibleRouting.h - Reaper-style 1-to-1 universal track/mixer routing & FL Mobile sub-lanes
 *
 * Enforces 1-to-1 default binding ("one primary track = one mixer channel")
 * with optional child sub-tracks ("Add Track") routing directly into the same
 * mixer channel without creating extra mixer strips.
 *
 * Clean-room original C++17 implementation for LMMS 1.3.0-alpha.2.
 * Zero Qt dependency; Windows 10 MSVC / MinGW-w64 safe (pure ASCII).
 */

#ifndef LMMS_FLEXIBLE_ROUTING_H
#define LMMS_FLEXIBLE_ROUTING_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <cstdint>
#include <string>
#include <vector>

namespace lmms::studio
{

enum class SendTapPoint : int
{
	PreFader = 0,
	PostFader,
	PostFx
};

enum class PanLaw : int
{
	Linear0dB = 0,
	EqualPowerMinus3dB,
	BalancedMinus4_5dB,
	BalancedMinus6dB
};

enum class RippleMode : int
{
	Off = 0,
	PerTrack,
	AllTracks
};

struct TrackSend
{
	std::uint32_t sendId = 0;
	std::uint32_t sourceTrackId = 0;
	std::uint32_t destTrackId = 0;
	SendTapPoint tap = SendTapPoint::PostFader;
	float gain = 1.0f;           // linear 0..4
	float pan = 0.0f;            // -1..+1
	int srcChannelOffset = 0;    // 0 = 1/2, 2 = 3/4
	int dstChannelOffset = 0;    // 0 = 1/2, 2 = 3/4 (sidechain)
	bool muted = false;
};

struct MixerChannel
{
	std::uint32_t id = 0;          // 1-to-1 with primary UniversalTrack::id
	std::string name;
	std::uint32_t colorRgb = 0x38BDF8u;
	bool muted = false;
	bool solo = false;
	bool soloSafe = false;
	float volume = 1.0f;
	float pan = 0.0f;
	float stereoWidth = 1.0f;
	PanLaw panLaw = PanLaw::EqualPowerMinus3dB;
	bool collapsedLanes = false;
	std::vector<std::string> fxChain;
};

struct UniversalTrack
{
	std::uint32_t id = 0;
	std::string name;
	std::uint32_t colorRgb = 0x38BDF8u;
	std::uint32_t parentFolderId = 0;  // 0 = root (no folder parent)
	bool isFolder = false;
	bool muted = false;
	bool solo = false;
	bool soloSafe = false;
	float volume = 1.0f;
	float pan = 0.0f;
	float stereoWidth = 1.0f;          // 0 = mono, 1 = normal, 2 = wide
	PanLaw panLaw = PanLaw::EqualPowerMinus3dB;
	bool automationLaneVisible = false;

	// 1-to-1 Reaper-style default + FL Studio Mobile-style sub-lanes
	std::uint32_t mixerChannelId = 0;  // == id for primary tracks; parent channel id for sub-tracks
	bool isSubTrack = false;           // true when added via "Add Track" under a parent channel
	std::uint32_t parentTrackId = 0;   // primary track id for sub-tracks (0 for primary tracks)
	bool lanesCollapsed = false;       // true when child sub-tracks are collapsed
};

struct RazorSelection
{
	bool active = false;
	double startBar = 0.0;
	double endBar = 0.0;
	std::vector<std::uint32_t> trackIds;
};

struct TimelineItem
{
	std::uint32_t itemId = 0;
	std::uint32_t trackId = 0;
	double startBar = 0.0;
	double lengthBars = 1.0;
};

class FlexibleRouting
{
public:
	FlexibleRouting() = default;

	// Primary 1-to-1 track <-> mixer channel creation/deletion
	std::uint32_t addTrack(const std::string& name, bool isFolder = false,
		std::uint32_t colorRgb = 0x38BDF8u);
	std::uint32_t addMixerChannel(const std::string& name,
		std::uint32_t colorRgb = 0x38BDF8u);
	bool removeTrack(std::uint32_t trackId);
	bool removeMixerChannel(std::uint32_t channelId);

	UniversalTrack* findTrack(std::uint32_t trackId);
	const UniversalTrack* findTrack(std::uint32_t trackId) const;
	const std::vector<UniversalTrack>& tracks() const { return m_tracks; }

	MixerChannel* findMixerChannel(std::uint32_t channelId);
	const MixerChannel* findMixerChannel(std::uint32_t channelId) const;
	const std::vector<MixerChannel>& mixerChannels() const { return m_mixerChannels; }

	// Returns ordered tracks for UI display (each primary track followed by its sub-tracks unless collapsed)
	std::vector<const UniversalTrack*> orderedDisplayTracks(bool includeCollapsed = false) const;

	// FL Studio Mobile-style "Add Track" sub-lanes sharing the exact same MixerChannel
	std::uint32_t addSubTrack(std::uint32_t parentTrackOrChannelId,
		const std::string& name = "");
	bool removeSubTrack(std::uint32_t subTrackId);
	bool renameSubTrack(std::uint32_t subTrackId, const std::string& name);
	std::vector<std::uint32_t> subTracksForChannel(std::uint32_t channelId) const;
	std::uint32_t primaryTrackForChannel(std::uint32_t channelId) const;
	bool setLanesCollapsed(std::uint32_t primaryTrackOrChannelId, bool collapsed);

	// 1-to-1 Bi-directional sync (track <-> paired mixer channel)
	bool renameTrack(std::uint32_t trackId, const std::string& name);
	bool renameMixerChannel(std::uint32_t channelId, const std::string& name);
	bool setTrackColor(std::uint32_t trackId, std::uint32_t colorRgb);
	bool setMixerChannelColor(std::uint32_t channelId, std::uint32_t colorRgb);
	bool setTrackMuted(std::uint32_t trackId, bool muted);
	bool setMixerChannelMuted(std::uint32_t channelId, bool muted);
	bool setTrackSolo(std::uint32_t trackId, bool solo);
	bool setMixerChannelSolo(std::uint32_t channelId, bool solo);
	bool setTrackVolume(std::uint32_t trackId, float volume);
	bool setMixerChannelVolume(std::uint32_t channelId, float volume);
	bool setTrackPan(std::uint32_t trackId, float pan);
	bool setMixerChannelPan(std::uint32_t channelId, float pan);
	bool addFxToChannel(std::uint32_t channelId, const std::string& fxName);

	// Folder parenting with cycle detection
	bool setParentFolder(std::uint32_t childTrackId, std::uint32_t folderTrackId);
	bool wouldCreateCycle(std::uint32_t sourceId, std::uint32_t destId) const;

	// Arbitrary sends/receives (supports 3/4 sidechain slot) with cycle prevention
	std::uint32_t addSend(std::uint32_t sourceId, std::uint32_t destId,
		SendTapPoint tap = SendTapPoint::PostFader,
		float gain = 1.0f,
		int dstChannelOffset = 0);
	bool removeSend(std::uint32_t sendId);
	const std::vector<TrackSend>& sends() const { return m_sends; }
	std::vector<TrackSend> receivesForTrack(std::uint32_t destTrackId) const;

	// Audibility respecting solo / solo-safe / mute / parent folder mute / parent channel mute
	bool isTrackAudible(std::uint32_t trackId) const;

	// Stereo pan/width gain calculation
	static void computePanGains(float pan, PanLaw law, float& outLeft, float& outRight);
	static void applyStereoWidth(float inL, float inR, float width, float& outL, float& outR);

	// Topological processing order (channels + tracks)
	std::vector<std::uint32_t> processingOrder() const;

	// Playlist workflow helpers: ripple editing, razor selection, automation lane toggle
	void setRippleMode(RippleMode mode) { m_rippleMode = mode; }
	RippleMode rippleMode() const { return m_rippleMode; }
	void applyRippleShift(std::vector<TimelineItem>& items, std::uint32_t editedTrackId,
		double editBar, double deltaBars) const;

	void setRazorSelection(const RazorSelection& sel) { m_razor = sel; }
	const RazorSelection& razorSelection() const { return m_razor; }
	void clearRazorSelection() { m_razor = RazorSelection{}; }

	bool toggleAutomationLane(std::uint32_t trackId);

	// Plain-text ASCII serialization round-trip
	std::string serialize() const;
	bool deserialize(const std::string& data);

private:
	bool isReachable(std::uint32_t fromId, std::uint32_t targetId) const;
	std::uint32_t resolvePrimaryId(std::uint32_t trackOrChannelId) const;

	std::uint32_t m_nextTrackId = 1;
	std::uint32_t m_nextSendId = 1;
	std::vector<UniversalTrack> m_tracks;
	std::vector<MixerChannel> m_mixerChannels;
	std::vector<TrackSend> m_sends;
	RippleMode m_rippleMode = RippleMode::Off;
	RazorSelection m_razor{};
};

// Backwards-compatible alias
using FlexibleRoutingGraph = FlexibleRouting;

} // namespace lmms::studio

#endif // LMMS_FLEXIBLE_ROUTING_H

/*
 * PatternManager.h - Unified pattern bank linked to Channel Rack & FL-style Playlist clips
 *
 * Clean-room original C++17 implementation for LMMS 1.3.0-alpha.2.
 * Zero Qt dependency; Windows 10 MSVC / MinGW-w64 safe.
 */

#ifndef LMMS_PATTERN_MANAGER_H
#define LMMS_PATTERN_MANAGER_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace lmms::studio
{

enum class PatternCategory : int
{
	Pattern = 0,     // MIDI / Step sequencer pattern
	Audio = 1,       // Audio clip
	Automation = 2   // Automation curve clip
};

enum class PlaylistTool : int
{
	Draw = 0,    // P
	Paint,       // B
	Delete,      // D
	Mute,        // T
	Slip,        // S
	Slice,       // C
	Select,      // E
	Zoom,        // Z
	Playback     // Y
};

enum class PlaylistSnapMode : int
{
	Line = 0,
	Cell,
	None,
	Bar,
	Beat,
	HalfBeat,
	QuarterBeat,
	Step
};

struct StepData
{
	bool active = false;
	std::uint8_t velocity = 100;  // 0..127
	std::int8_t pitchOffset = 0;  // -24..+24 semitones
	std::int8_t pan = 0;          // -64..+64
	std::uint8_t fineShift = 0;   // 0..127 micro-timing
};

struct ChannelPatternLane
{
	std::uint32_t channelId = 0;
	std::vector<StepData> steps;
};

struct PatternData
{
	std::uint32_t id = 0;
	std::string name;
	std::uint32_t colorRgb = 0x2AD1C9;
	std::uint32_t stepCount = 16; // 16, 32, or 64
	int orderIndex = 0;
	PatternCategory category = PatternCategory::Pattern;
	std::vector<ChannelPatternLane> lanes;
};

struct PlaylistPatternClip
{
	std::uint32_t clipId = 0;
	std::uint32_t patternId = 0;
	std::uint32_t trackId = 0;
	double startBar = 0.0;
	double lengthBars = 1.0;
	bool muted = false;
	double slipOffsetBars = 0.0;
	int pitchSemi = 0;
	std::uint32_t colorRgb = 0; // 0 = inherit pattern color
};

struct PlaylistTrackMeta
{
	std::uint32_t trackId = 0;
	std::string name;
	std::uint32_t colorRgb = 0x3B4252;
	bool muted = false;
	bool solo = false;
	bool locked = false;
	bool collapsed = false;
	int folderDepth = 0; // Reaper-style grouping indent
	int heightPx = 56;
};

class PatternManager
{
public:
	PatternManager();

	std::uint32_t createPattern(const std::string& name = "", std::uint32_t stepCount = 16,
		std::uint32_t colorRgb = 0x2AD1C9);
	std::uint32_t createPatternWithCategory(const std::string& name, PatternCategory category,
		std::uint32_t stepCount = 16, std::uint32_t colorRgb = 0x2AD1C9);
	bool renamePattern(std::uint32_t patternId, const std::string& newName);
	bool setPatternColor(std::uint32_t patternId, std::uint32_t colorRgb);
	bool setPatternCategory(std::uint32_t patternId, PatternCategory category);
	bool setPatternStepCount(std::uint32_t patternId, std::uint32_t stepCount);

	std::uint32_t clonePattern(std::uint32_t patternId, const std::string& newName = "");
	bool deletePattern(std::uint32_t patternId);

	// Make a Playlist clip reference an independent cloned copy of its pattern
	std::uint32_t makeUniqueClip(std::uint32_t clipId);

	// Split a multi-channel pattern into one new pattern per active channel lane
	std::vector<std::uint32_t> splitByChannel(std::uint32_t patternId);

	// Quick picker ordering & filtering
	bool movePatternOrder(std::uint32_t patternId, int newOrderIndex);
	std::vector<PatternData> orderedPatterns() const;
	std::vector<PatternData> filteredPatterns(PatternCategory category, const std::string& searchText = "") const;

	// Unused-clip detection
	bool isPatternUsedInPlaylist(std::uint32_t patternId) const;
	std::vector<std::uint32_t> unusedPatternIds() const;
	std::vector<std::uint32_t> clipsUsingPattern(std::uint32_t patternId) const;

	// Pattern accessors
	PatternData* findPattern(std::uint32_t patternId);
	const PatternData* findPattern(std::uint32_t patternId) const;
	std::size_t patternCount() const { return m_patterns.size(); }

	std::uint32_t activePatternId() const { return m_activePatternId; }
	bool setActivePattern(std::uint32_t patternId);

	// Step helpers
	bool setStep(std::uint32_t patternId, std::uint32_t channelId, std::size_t stepIndex, const StepData& data);
	StepData getStep(std::uint32_t patternId, std::uint32_t channelId, std::size_t stepIndex) const;

	// Playlist clip linking & editing
	std::uint32_t addClip(std::uint32_t patternId, std::uint32_t trackId, double startBar, double lengthBars);
	bool removeClip(std::uint32_t clipId);
	std::uint32_t sliceClip(std::uint32_t clipId, double splitBar);
	bool setClipMuted(std::uint32_t clipId, bool muted);
	bool setClipSlip(std::uint32_t clipId, double slipBars);
	bool setClipPitch(std::uint32_t clipId, int pitchSemi);
	bool setClipColor(std::uint32_t clipId, std::uint32_t colorRgb);
	PlaylistPatternClip* findClip(std::uint32_t clipId);
	const PlaylistPatternClip* findClip(std::uint32_t clipId) const;
	const std::vector<PlaylistPatternClip>& clips() const { return m_clips; }

	// Free-placement track metadata with Reaper-style folder/grouping indent
	PlaylistTrackMeta& ensureTrack(std::uint32_t trackId, const std::string& defaultName = "");
	PlaylistTrackMeta* findTrack(std::uint32_t trackId);
	const std::vector<PlaylistTrackMeta>& tracks() const { return m_tracks; }
	bool renameTrack(std::uint32_t trackId, const std::string& name);
	bool setTrackColor(std::uint32_t trackId, std::uint32_t colorRgb);
	bool setTrackMuted(std::uint32_t trackId, bool muted);
	bool setTrackSolo(std::uint32_t trackId, bool solo);
	bool setTrackLocked(std::uint32_t trackId, bool locked);
	bool setTrackCollapsed(std::uint32_t trackId, bool collapsed);
	bool setTrackFolderDepth(std::uint32_t trackId, int depth);
	bool setTrackHeight(std::uint32_t trackId, int heightPx);

	// Snap & tool helpers
	static double snapBar(double rawBar, PlaylistSnapMode mode);
	static const char* categoryName(PatternCategory category);
	static const char* toolName(PlaylistTool tool);
	static const char* snapModeName(PlaylistSnapMode mode);

	// Deterministic text serialization / deserialization (no external JSON lib needed)
	std::string serialize() const;
	bool deserialize(const std::string& text);

private:
	static std::uint32_t clampStepCount(std::uint32_t s);
	void reindexOrder();

	std::uint32_t m_nextPatternId = 1;
	std::uint32_t m_nextClipId = 1;
	std::uint32_t m_activePatternId = 0;
	std::vector<PatternData> m_patterns;
	std::vector<PlaylistPatternClip> m_clips;
	std::vector<PlaylistTrackMeta> m_tracks;
};

} // namespace lmms::studio

#endif // LMMS_PATTERN_MANAGER_H

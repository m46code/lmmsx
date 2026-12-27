/*
 * MediaBrowser.h - Clean-room File & Media Browser core model (FL Browser / Reaper Media Explorer style)
 *
 * Zero Qt dependency in the core model so filtering, tags, favorites, BPM/key parsing,
 * and drag-and-drop payload encoding are fully unit-testable in standalone C++17.
 */

#ifndef LMMS_MEDIA_BROWSER_H
#define LMMS_MEDIA_BROWSER_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <string>
#include <vector>

namespace lmms::studio
{

enum class MediaItemType : int
{
	Other = 0,
	Audio,
	Midi,
	Preset
};

struct MediaMetadata
{
	int bpm = 0;         // 0 if unknown
	std::string keySig;  // e.g. "Fm", "C#", "Am" (empty if unknown)
	std::string presetKind;   // for .lmx: "Plugin", "MixerChannel", "FxChain"
	std::string presetTarget; // for .lmx: e.g. "SpectralQ4", "PitchCraft", "mixer"
};

struct MediaEntry
{
	std::string path;
	std::string name;
	MediaItemType type = MediaItemType::Other;
	std::vector<std::string> tags;
	MediaMetadata meta{};
	bool favorite = false;
};

struct MediaFilter
{
	std::string query;
	bool filterByType = false;
	MediaItemType type = MediaItemType::Audio;
	std::string requiredTag;
	bool favoritesOnly = false;
	int minBpm = 0;
	int maxBpm = 0;
};

class MediaBrowserCore
{
public:
	MediaBrowserCore() = default;

	static MediaItemType detectTypeFromPath(const std::string& path);
	static MediaMetadata parseBpmAndKeyFromName(const std::string& filename);
	static std::string makeDragDropPayload(const MediaEntry& entry, const std::string& target);

	void addEntry(const MediaEntry& entry);
	void addFromPath(const std::string& path, const std::vector<std::string>& tags = {});
	bool addLmxFromText(const std::string& path, const std::string& lmxText, const std::vector<std::string>& tags = {});
	bool addFavoriteFolder(const std::string& folderPath);
	bool removeFavoriteFolder(const std::string& folderPath);
	const std::vector<std::string>& favoriteFolders() const { return m_favoriteFolders; }

	bool addTag(const std::string& path, const std::string& tag);
	bool setFavorite(const std::string& path, bool fav);

	std::vector<MediaEntry> queryEntries(const MediaFilter& filter) const;
	const std::vector<MediaEntry>& allEntries() const { return m_entries; }

private:
	std::vector<MediaEntry> m_entries;
	std::vector<std::string> m_favoriteFolders;
};

} // namespace lmms::studio

#endif // LMMS_MEDIA_BROWSER_H

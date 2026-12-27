/*
 * MediaBrowserCore.cpp - Pure C++17 media filtering, BPM/key parser, and drag-drop payloads
 */

#include "MediaBrowser.h"
#include "UnifiedPreset.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <regex>

namespace lmms::studio
{

namespace
{
std::string toLowerAscii(std::string s)
{
	for (char& c : s)
	{
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	}
	return s;
}
} // namespace

MediaItemType MediaBrowserCore::detectTypeFromPath(const std::string& path)
{
	const std::string low = toLowerAscii(path);
	auto endsWith = [&](const std::string& ext) {
		return low.size() >= ext.size() && low.compare(low.size() - ext.size(), ext.size(), ext) == 0;
	};
	if (endsWith(".wav") || endsWith(".flac") || endsWith(".ogg") || endsWith(".mp3") || endsWith(".aif") || endsWith(".aiff"))
	{
		return MediaItemType::Audio;
	}
	if (endsWith(".mid") || endsWith(".midi"))
	{
		return MediaItemType::Midi;
	}
	if (endsWith(".lmx") || endsWith(".xpf") || endsWith(".xpz") || endsWith(".mmp") || endsWith(".mmpz") || endsWith(".preset"))
	{
		return MediaItemType::Preset;
	}
	return MediaItemType::Other;
}

MediaMetadata MediaBrowserCore::parseBpmAndKeyFromName(const std::string& filename)
{
	MediaMetadata meta;
	// BPM pattern: e.g. "140bpm", "140 bpm", "140_bpm", "128-BPM"
	static const std::regex bpmRe(R"((?:^|[^0-9])([6-9][0-9]|1[0-9]{2}|2[0-2][0-9])[ _\-]?bpm(?:$|[^a-zA-Z]))",
		std::regex::icase);
	std::smatch m;
	if (std::regex_search(filename, m, bpmRe) && m.size() > 1)
	{
		meta.bpm = std::stoi(m[1].str());
	}

	// Musical key pattern: e.g. "_Fm_", "_C#m_", " Am.", " Gmin"
	static const std::regex keyRe(R"((?:^|[ _\-\(\[])([A-G][#b]?(?:min|maj|m)?)(?:$|[ _\-\.\)\]]))");
	if (std::regex_search(filename, m, keyRe) && m.size() > 1)
	{
		meta.keySig = m[1].str();
	}
	return meta;
}

std::string MediaBrowserCore::makeDragDropPayload(const MediaEntry& entry, const std::string& target)
{
	return "LMMS_MEDIA|" + target + "|" + std::to_string(static_cast<int>(entry.type))
		+ "|" + std::to_string(entry.meta.bpm) + "|" + entry.meta.keySig + "|" + entry.path;
}

void MediaBrowserCore::addEntry(const MediaEntry& entry)
{
	m_entries.push_back(entry);
}

void MediaBrowserCore::addFromPath(const std::string& path, const std::vector<std::string>& tags)
{
	MediaEntry e;
	e.path = path;
	e.name = std::filesystem::path(path).filename().string();
	e.type = detectTypeFromPath(path);
	e.meta = parseBpmAndKeyFromName(e.name);
	e.tags = tags;
	m_entries.push_back(std::move(e));
}

bool MediaBrowserCore::addLmxFromText(const std::string& path, const std::string& lmxText,
	const std::vector<std::string>& tags)
{
	UnifiedPresetHeader h;
	if (!UnifiedPreset::inspectHeader(lmxText, h))
	{
		return false;
	}
	MediaEntry e;
	e.path = path;
	e.name = h.name.empty() ? std::filesystem::path(path).filename().string() : h.name;
	e.type = MediaItemType::Preset;
	e.meta.presetKind = UnifiedPreset::kindToString(h.kind);
	e.meta.presetTarget = h.target;
	e.tags = h.tags;
	for (const auto& t : tags)
	{
		if (std::find(e.tags.begin(), e.tags.end(), t) == e.tags.end())
		{
			e.tags.push_back(t);
		}
	}
	m_entries.push_back(std::move(e));
	return true;
}

bool MediaBrowserCore::addFavoriteFolder(const std::string& folderPath)
{
	if (folderPath.empty()) { return false; }
	if (std::find(m_favoriteFolders.begin(), m_favoriteFolders.end(), folderPath) != m_favoriteFolders.end())
	{
		return false;
	}
	m_favoriteFolders.push_back(folderPath);
	return true;
}

bool MediaBrowserCore::removeFavoriteFolder(const std::string& folderPath)
{
	auto it = std::find(m_favoriteFolders.begin(), m_favoriteFolders.end(), folderPath);
	if (it == m_favoriteFolders.end()) { return false; }
	m_favoriteFolders.erase(it);
	return true;
}

bool MediaBrowserCore::addTag(const std::string& path, const std::string& tag)
{
	if (tag.empty()) { return false; }
	for (auto& e : m_entries)
	{
		if (e.path == path)
		{
			if (std::find(e.tags.begin(), e.tags.end(), tag) == e.tags.end())
			{
				e.tags.push_back(tag);
			}
			return true;
		}
	}
	return false;
}

bool MediaBrowserCore::setFavorite(const std::string& path, bool fav)
{
	for (auto& e : m_entries)
	{
		if (e.path == path)
		{
			e.favorite = fav;
			return true;
		}
	}
	return false;
}

std::vector<MediaEntry> MediaBrowserCore::queryEntries(const MediaFilter& filter) const
{
	const std::string q = toLowerAscii(filter.query);
	const std::string reqTag = toLowerAscii(filter.requiredTag);
	std::vector<MediaEntry> out;

	for (const auto& e : m_entries)
	{
		if (filter.favoritesOnly && !e.favorite) { continue; }
		if (filter.filterByType && e.type != filter.type) { continue; }
		if (filter.minBpm > 0 && (e.meta.bpm == 0 || e.meta.bpm < filter.minBpm)) { continue; }
		if (filter.maxBpm > 0 && (e.meta.bpm == 0 || e.meta.bpm > filter.maxBpm)) { continue; }

		if (!q.empty())
		{
			const std::string nameLow = toLowerAscii(e.name);
			const std::string pathLow = toLowerAscii(e.path);
			if (nameLow.find(q) == std::string::npos && pathLow.find(q) == std::string::npos)
			{
				continue;
			}
		}

		if (!reqTag.empty())
		{
			bool foundTag = false;
			for (const auto& t : e.tags)
			{
				if (toLowerAscii(t) == reqTag) { foundTag = true; break; }
			}
			if (!foundTag) { continue; }
		}

		out.push_back(e);
	}
	return out;
}

} // namespace lmms::studio

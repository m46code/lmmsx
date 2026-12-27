/*
 * PluginAutoScanner.h - Asynchronous startup plugin scanner (VST2/VST3/LV2/LADSPA)
 *
 * Includes standard Windows 10 paths, mtime-based caching, quarantine/blacklist,
 * progress callback, and manual rescan trigger.
 * Clean-room original C++17 implementation; Windows 10 MSVC / MinGW-w64 safe.
 */

#ifndef LMMS_PLUGIN_AUTO_SCANNER_H
#define LMMS_PLUGIN_AUTO_SCANNER_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace lmms::studio
{

enum class PluginFormat : int
{
	Unknown = 0,
	Vst2,
	Vst3,
	Lv2,
	Ladspa
};

struct ScannedPluginEntry
{
	std::string path;
	std::string name;
	PluginFormat format = PluginFormat::Unknown;
	std::int64_t mtimeEpochSec = 0;
	bool quarantined = false;
	std::string lastError;
};

struct ScanProgress
{
	std::size_t scannedCount = 0;
	std::size_t totalFound = 0;
	std::size_t cacheHits = 0;
	std::string currentPath;
	bool finished = false;
};

class PluginAutoScanner
{
public:
	PluginAutoScanner() = default;

	static std::vector<std::string> defaultSearchPaths();
	static PluginFormat detectFormatFromPath(const std::string& path);

	void setSearchPaths(const std::vector<std::string>& paths) { m_searchPaths = paths; }
	const std::vector<std::string>& searchPaths() const { return m_searchPaths; }

	// Quarantine / blacklist management for crashing plugins
	void quarantinePlugin(const std::string& path, const std::string& reason = "crash");
	void unquarantinePlugin(const std::string& path);
	bool isQuarantined(const std::string& path) const;

	// Cache serialization / deserialization (mtime-based fast skip)
	std::string saveCacheToString() const;
	bool loadCacheFromString(const std::string& data);

	// Synchronous scan (used by unit tests & worker thread)
	std::vector<ScannedPluginEntry> scanNow(
		const std::function<void(const ScanProgress&)>& progressCb = nullptr,
		bool forceRescan = false);

	// Async startup scan helper (runs on background thread)
	void startAsyncScan(
		const std::function<void(const ScanProgress&)>& progressCb = nullptr,
		const std::function<void(const std::vector<ScannedPluginEntry>&)>& doneCb = nullptr,
		bool forceRescan = false);

	void cancel() { m_cancelRequested.store(true); }
	bool isScanning() const { return m_scanning.load(); }

	const std::vector<ScannedPluginEntry>& cachedPlugins() const { return m_cacheList; }

private:
	std::vector<std::string> m_searchPaths;
	std::unordered_map<std::string, ScannedPluginEntry> m_cacheByPath;
	std::vector<ScannedPluginEntry> m_cacheList;
	std::unordered_set<std::string> m_quarantine;
	std::atomic<bool> m_cancelRequested{false};
	std::atomic<bool> m_scanning{false};
};

} // namespace lmms::studio

#endif // LMMS_PLUGIN_AUTO_SCANNER_H

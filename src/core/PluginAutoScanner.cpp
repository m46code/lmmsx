/*
 * PluginAutoScanner.cpp - Async startup plugin scanner implementation
 */

#include "PluginAutoScanner.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <sstream>
#include <thread>

namespace fs = std::filesystem;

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

std::string replaceDelim(std::string s)
{
	std::replace(s.begin(), s.end(), '|', '_');
	std::replace(s.begin(), s.end(), '\n', ' ');
	std::replace(s.begin(), s.end(), '\r', ' ');
	return s;
}

std::int64_t fileMtimeSec(const fs::path& p)
{
	std::error_code ec;
	const auto ftime = fs::last_write_time(p, ec);
	if (ec) { return 0; }
	const auto sctp = std::chrono::time_point_cast<std::chrono::seconds>(
		ftime - fs::file_time_type::clock::now() + std::chrono::system_clock::now());
	return static_cast<std::int64_t>(sctp.time_since_epoch().count());
}
} // namespace

std::vector<std::string> PluginAutoScanner::defaultSearchPaths()
{
#ifdef _WIN32
	return {
		"C:/Program Files/Common Files/VST3",
		"C:/Program Files/VstPlugins",
		"C:/Program Files/Steinberg/VstPlugins",
		"C:/Program Files (x86)/VstPlugins",
		"C:/Program Files/Common Files/LV2",
		"C:/Program Files/LADSPA"
	};
#else
	return {
		"/usr/lib/vst3",
		"/usr/local/lib/vst3",
		"/usr/lib/vst",
		"/usr/lib/lv2",
		"/usr/lib/ladspa"
	};
#endif
}

PluginFormat PluginAutoScanner::detectFormatFromPath(const std::string& path)
{
	const std::string low = toLowerAscii(path);
	auto endsWith = [&](const std::string& ext) {
		return low.size() >= ext.size() && low.compare(low.size() - ext.size(), ext.size(), ext) == 0;
	};
	if (endsWith(".vst3")) { return PluginFormat::Vst3; }
	if (endsWith(".lv2")) { return PluginFormat::Lv2; }
	if (low.find("ladspa") != std::string::npos && (endsWith(".so") || endsWith(".dll")))
	{
		return PluginFormat::Ladspa;
	}
	if (endsWith(".dll") || endsWith(".so") || endsWith(".dylib"))
	{
		return PluginFormat::Vst2;
	}
	return PluginFormat::Unknown;
}

void PluginAutoScanner::quarantinePlugin(const std::string& path, const std::string& reason)
{
	m_quarantine.insert(path);
	auto it = m_cacheByPath.find(path);
	if (it != m_cacheByPath.end())
	{
		it->second.quarantined = true;
		it->second.lastError = reason;
	}
}

void PluginAutoScanner::unquarantinePlugin(const std::string& path)
{
	m_quarantine.erase(path);
	auto it = m_cacheByPath.find(path);
	if (it != m_cacheByPath.end())
	{
		it->second.quarantined = false;
		it->second.lastError.clear();
	}
}

bool PluginAutoScanner::isQuarantined(const std::string& path) const
{
	return m_quarantine.count(path) > 0;
}

std::string PluginAutoScanner::saveCacheToString() const
{
	std::ostringstream oss;
	oss << "PASV1\n";
	for (const auto& kv : m_cacheByPath)
	{
		const auto& e = kv.second;
		oss << "E|" << replaceDelim(e.path) << "|" << replaceDelim(e.name)
		    << "|" << static_cast<int>(e.format) << "|" << e.mtimeEpochSec
		    << "|" << (e.quarantined ? 1 : 0) << "|" << replaceDelim(e.lastError) << "\n";
	}
	for (const auto& q : m_quarantine)
	{
		oss << "Q|" << replaceDelim(q) << "\n";
	}
	return oss.str();
}

bool PluginAutoScanner::loadCacheFromString(const std::string& data)
{
	std::istringstream iss(data);
	std::string line;
	if (!std::getline(iss, line) || line != "PASV1") { return false; }

	m_cacheByPath.clear();
	m_cacheList.clear();
	m_quarantine.clear();

	while (std::getline(iss, line))
	{
		if (line.empty()) { continue; }
		std::vector<std::string> tok;
		std::istringstream ls(line);
		std::string part;
		while (std::getline(ls, part, '|'))
		{
			tok.push_back(part);
		}
		if (tok[0] == "E" && tok.size() >= 6)
		{
			ScannedPluginEntry e;
			e.path = tok[1];
			e.name = tok[2];
			e.format = static_cast<PluginFormat>(std::stoi(tok[3]));
			e.mtimeEpochSec = std::stoll(tok[4]);
			e.quarantined = (std::stoi(tok[5]) != 0);
			if (tok.size() >= 7) { e.lastError = tok[6]; }
			if (e.quarantined) { m_quarantine.insert(e.path); }
			m_cacheByPath[e.path] = e;
			m_cacheList.push_back(e);
		}
		else if (tok[0] == "Q" && tok.size() >= 2)
		{
			m_quarantine.insert(tok[1]);
		}
	}
	return true;
}

std::vector<ScannedPluginEntry> PluginAutoScanner::scanNow(
	const std::function<void(const ScanProgress&)>& progressCb,
	bool forceRescan)
{
	m_cancelRequested.store(false);
	m_scanning.store(true);

	std::vector<fs::path> discovered;
	for (const auto& dirStr : m_searchPaths)
	{
		if (m_cancelRequested.load()) { break; }
		std::error_code ec;
		const fs::path root(dirStr);
		if (!fs::exists(root, ec) || !fs::is_directory(root, ec)) { continue; }
		for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec);
			it != fs::recursive_directory_iterator(); it.increment(ec))
		{
			if (m_cancelRequested.load()) { break; }
			if (ec) { ec.clear(); continue; }
			const auto pStr = it->path().generic_string();
			if (detectFormatFromPath(pStr) != PluginFormat::Unknown)
			{
				discovered.push_back(it->path());
			}
		}
	}

	std::vector<ScannedPluginEntry> results;
	results.reserve(discovered.size());
	std::size_t cacheHits = 0;

	for (std::size_t i = 0; i < discovered.size(); ++i)
	{
		if (m_cancelRequested.load()) { break; }
		const fs::path& p = discovered[i];
		const std::string pStr = p.generic_string();
		const std::int64_t mtime = fileMtimeSec(p);

		ScannedPluginEntry entry;
		auto cit = m_cacheByPath.find(pStr);
		if (!forceRescan && cit != m_cacheByPath.end() && cit->second.mtimeEpochSec == mtime)
		{
			entry = cit->second;
			entry.quarantined = isQuarantined(pStr);
			++cacheHits;
		}
		else
		{
			entry.path = pStr;
			entry.name = p.stem().string();
			entry.format = detectFormatFromPath(pStr);
			entry.mtimeEpochSec = mtime;
			entry.quarantined = isQuarantined(pStr);
		}
		m_cacheByPath[pStr] = entry;
		results.push_back(entry);

		if (progressCb)
		{
			ScanProgress prog;
			prog.scannedCount = i + 1;
			prog.totalFound = discovered.size();
			prog.cacheHits = cacheHits;
			prog.currentPath = pStr;
			prog.finished = (i + 1 == discovered.size());
			progressCb(prog);
		}
	}

	m_cacheList = results;
	m_scanning.store(false);
	if (progressCb && discovered.empty())
	{
		ScanProgress prog;
		prog.finished = true;
		progressCb(prog);
	}
	return results;
}

void PluginAutoScanner::startAsyncScan(
	const std::function<void(const ScanProgress&)>& progressCb,
	const std::function<void(const std::vector<ScannedPluginEntry>&)>& doneCb,
	bool forceRescan)
{
	if (m_scanning.load()) { return; }
	std::thread([this, progressCb, doneCb, forceRescan]() {
		auto res = scanNow(progressCb, forceRescan);
		if (doneCb) { doneCb(res); }
	}).detach();
}

} // namespace lmms::studio

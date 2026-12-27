/*
 * ReaperFxChain.cpp - Reaper-style unlimited FX Chain engine & Add FX Browser catalog
 *
 * Clean-room original C++17 implementation for LMMS 1.3.0-alpha.2.
 * Pure ASCII; Windows 10 MSVC / MinGW-w64 safe.
 */

#include "ReaperFxChain.h"
#include "UnifiedPreset.h"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace lmms::studio
{

namespace
{

std::string toLowerAscii(std::string s)
{
	std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
		return static_cast<char>(std::tolower(c));
	});
	return s;
}

std::string formatToString(PluginFormat fmt)
{
	switch (fmt)
	{
	case PluginFormat::Vst3: return "VST3";
	case PluginFormat::Vst2: return "VST2";
	case PluginFormat::Lv2: return "LV2";
	case PluginFormat::Ladspa: return "LADSPA";
	default: return "Built-in";
	}
}

std::string escapeIni(const std::string& s)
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

std::string unescapeIni(const std::string& s)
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

std::string joinInts(const std::vector<int>& vals)
{
	std::ostringstream oss;
	for (std::size_t i = 0; i < vals.size(); ++i)
	{
		if (i > 0) { oss << ','; }
		oss << vals[i];
	}
	return oss.str();
}

std::vector<int> parseInts(const std::string& s)
{
	std::vector<int> out;
	std::istringstream iss(s);
	std::string part;
	while (std::getline(iss, part, ','))
	{
		if (!part.empty())
		{
			out.push_back(std::stoi(part));
		}
	}
	return out;
}

} // namespace

// ============================================================================
// FxPinRouting
// ============================================================================

void FxPinRouting::configureStereo12()
{
	numInputPins = 2;
	numOutputPins = 2;
	inputMap = {0, 1};
	outputMap = {0, 1};
}

void FxPinRouting::configureSidechain34()
{
	numInputPins = 4;
	numOutputPins = 2;
	inputMap = {0, 1, 2, 3};
	outputMap = {0, 1};
}

bool FxPinRouting::usesSidechain34() const
{
	if (numInputPins >= 4) { return true; }
	for (int pin : inputMap)
	{
		if (pin >= 2) { return true; }
	}
	return false;
}

std::string FxPinRouting::badgeText() const
{
	return std::to_string(numInputPins) + "/" + std::to_string(numOutputPins) + " in-out";
}

// ============================================================================
// FxBrowserCatalog
// ============================================================================

FxBrowserCatalog::FxBrowserCatalog()
{
	loadBuiltIns();
}

void FxBrowserCatalog::loadBuiltIns()
{
	addEntry({"builtin.spectralq4", "SpectralQ4", "LMMS Studio", "Built-in", true, 0});
	addEntry({"builtin.pitchcraft", "PitchCraft", "LMMS Studio", "Built-in", true, 0});
	addEntry({"builtin.studiosampler", "StudioSampler", "LMMS Studio", "Built-in", false, 0});
	addEntry({"builtin.compressor", "Studio Compressor", "LMMS Studio", "Built-in", false, 0});
	addEntry({"builtin.reverb", "Obsidian Verb", "LMMS Studio", "Built-in", false, 0});
	addEntry({"builtin.delay", "Tape Delay", "LMMS Studio", "Built-in", false, 0});
	addEntry({"builtin.limiter", "True Peak Limiter", "LMMS Studio", "Built-in", false, 0});
	addEntry({"builtin.saturator", "Warm Saturator", "LMMS Studio", "Built-in", false, 0});
}

void FxBrowserCatalog::importFromScanner(const PluginAutoScanner& scanner)
{
	for (const auto& plug : scanner.cachedPlugins())
	{
		if (plug.quarantined) { continue; }
		FxBrowserEntry e;
		e.pluginId = plug.path;
		e.displayName = plug.name;
		e.vendor = "External";
		e.format = formatToString(plug.format);
		e.isFavorite = false;
		e.recentRank = 0;
		addEntry(e);
	}
}

void FxBrowserCatalog::addEntry(const FxBrowserEntry& entry)
{
	for (auto& existing : m_entries)
	{
		if (existing.pluginId == entry.pluginId)
		{
			existing.displayName = entry.displayName;
			existing.vendor = entry.vendor;
			existing.format = entry.format;
			return;
		}
	}
	m_entries.push_back(entry);
}

void FxBrowserCatalog::setFavorite(const std::string& pluginId, bool favorite)
{
	for (auto& e : m_entries)
	{
		if (e.pluginId == pluginId)
		{
			e.isFavorite = favorite;
			return;
		}
	}
}

bool FxBrowserCatalog::isFavorite(const std::string& pluginId) const
{
	for (const auto& e : m_entries)
	{
		if (e.pluginId == pluginId) { return e.isFavorite; }
	}
	return false;
}

void FxBrowserCatalog::markUsed(const std::string& pluginId)
{
	for (auto& e : m_entries)
	{
		if (e.pluginId == pluginId)
		{
			e.recentRank = ++m_recentCounter;
			return;
		}
	}
}

std::vector<FxBrowserEntry> FxBrowserCatalog::filter(FxCategory category, const std::string& query) const
{
	const std::string q = toLowerAscii(query);
	std::vector<FxBrowserEntry> out;

	for (const auto& e : m_entries)
	{
		bool catOk = false;
		switch (category)
		{
		case FxCategory::All: catOk = true; break;
		case FxCategory::BuiltIn: catOk = (e.format == "Built-in"); break;
		case FxCategory::VST3: catOk = (e.format == "VST3"); break;
		case FxCategory::VST2: catOk = (e.format == "VST2"); break;
		case FxCategory::LV2: catOk = (e.format == "LV2"); break;
		case FxCategory::LADSPA: catOk = (e.format == "LADSPA"); break;
		case FxCategory::Favorites: catOk = e.isFavorite; break;
		case FxCategory::Recent: catOk = (e.recentRank > 0); break;
		}
		if (!catOk) { continue; }

		if (!q.empty())
		{
			const std::string hay = toLowerAscii(e.displayName + " " + e.vendor + " " + e.format + " " + e.pluginId);
			if (hay.find(q) == std::string::npos) { continue; }
		}
		out.push_back(e);
	}

	if (category == FxCategory::Recent)
	{
		std::sort(out.begin(), out.end(), [](const FxBrowserEntry& a, const FxBrowserEntry& b) {
			return a.recentRank > b.recentRank;
		});
	}
	return out;
}

// ============================================================================
// ReaperFxChain
// ============================================================================

ReaperFxChain::ChannelChain& ReaperFxChain::ensureChannel(std::uint32_t channelId)
{
	return m_chains[channelId];
}

const ReaperFxChain::ChannelChain* ReaperFxChain::findChannel(std::uint32_t channelId) const
{
	auto it = m_chains.find(channelId);
	return (it != m_chains.end()) ? &it->second : nullptr;
}

std::uint32_t ReaperFxChain::addFx(std::uint32_t channelId, const std::string& pluginId,
	const std::string& displayName, const std::string& format, const std::string& vendor)
{
	FxSlot slot;
	slot.instanceId = m_nextInstanceId++;
	slot.pluginId = pluginId;
	slot.displayName = displayName.empty() ? pluginId : displayName;
	slot.format = format.empty() ? "Built-in" : format;
	slot.vendor = vendor;
	slot.bypassed = false;
	slot.wetPercent = 100.0f;
	slot.deltaSolo = false;
	slot.cpuEstimatePercent = (slot.format == "Built-in") ? 0.4f : 1.2f;
	slot.pinRouting.configureStereo12();

	ensureChannel(channelId).slots.push_back(std::move(slot));
	return m_chains[channelId].slots.back().instanceId;
}

bool ReaperFxChain::removeFx(std::uint32_t channelId, std::uint32_t instanceId)
{
	auto it = m_chains.find(channelId);
	if (it == m_chains.end()) { return false; }
	auto& slots = it->second.slots;
	auto sit = std::find_if(slots.begin(), slots.end(),
		[instanceId](const FxSlot& s) { return s.instanceId == instanceId; });
	if (sit == slots.end()) { return false; }
	slots.erase(sit);
	return true;
}

std::uint32_t ReaperFxChain::duplicateFx(std::uint32_t channelId, std::uint32_t instanceId)
{
	auto it = m_chains.find(channelId);
	if (it == m_chains.end()) { return 0; }
	auto& slots = it->second.slots;
	auto sit = std::find_if(slots.begin(), slots.end(),
		[instanceId](const FxSlot& s) { return s.instanceId == instanceId; });
	if (sit == slots.end()) { return 0; }

	FxSlot copy = *sit;
	copy.instanceId = m_nextInstanceId++;
	const std::uint32_t newId = copy.instanceId;
	slots.insert(sit + 1, std::move(copy));
	return newId;
}

bool ReaperFxChain::moveFx(std::uint32_t channelId, std::size_t fromIndex, std::size_t toIndex)
{
	auto it = m_chains.find(channelId);
	if (it == m_chains.end()) { return false; }
	auto& slots = it->second.slots;
	if (fromIndex >= slots.size() || toIndex >= slots.size()) { return false; }
	if (fromIndex == toIndex) { return true; }

	FxSlot item = std::move(slots[fromIndex]);
	slots.erase(slots.begin() + static_cast<std::ptrdiff_t>(fromIndex));
	slots.insert(slots.begin() + static_cast<std::ptrdiff_t>(toIndex), std::move(item));
	return true;
}

bool ReaperFxChain::moveFxUp(std::uint32_t channelId, std::uint32_t instanceId)
{
	auto it = m_chains.find(channelId);
	if (it == m_chains.end()) { return false; }
	auto& slots = it->second.slots;
	for (std::size_t i = 0; i < slots.size(); ++i)
	{
		if (slots[i].instanceId == instanceId)
		{
			if (i == 0) { return false; }
			return moveFx(channelId, i, i - 1);
		}
	}
	return false;
}

bool ReaperFxChain::moveFxDown(std::uint32_t channelId, std::uint32_t instanceId)
{
	auto it = m_chains.find(channelId);
	if (it == m_chains.end()) { return false; }
	auto& slots = it->second.slots;
	for (std::size_t i = 0; i < slots.size(); ++i)
	{
		if (slots[i].instanceId == instanceId)
		{
			if (i + 1 >= slots.size()) { return false; }
			return moveFx(channelId, i, i + 1);
		}
	}
	return false;
}

FxSlot* ReaperFxChain::findFx(std::uint32_t channelId, std::uint32_t instanceId)
{
	auto it = m_chains.find(channelId);
	if (it == m_chains.end()) { return nullptr; }
	for (auto& s : it->second.slots)
	{
		if (s.instanceId == instanceId) { return &s; }
	}
	return nullptr;
}

const FxSlot* ReaperFxChain::findFx(std::uint32_t channelId, std::uint32_t instanceId) const
{
	const auto* ch = findChannel(channelId);
	if (!ch) { return nullptr; }
	for (const auto& s : ch->slots)
	{
		if (s.instanceId == instanceId) { return &s; }
	}
	return nullptr;
}

const std::vector<FxSlot>& ReaperFxChain::slotsForChannel(std::uint32_t channelId) const
{
	static const std::vector<FxSlot> kEmpty;
	const auto* ch = findChannel(channelId);
	return ch ? ch->slots : kEmpty;
}

bool ReaperFxChain::setFxBypassed(std::uint32_t channelId, std::uint32_t instanceId, bool bypassed)
{
	auto* s = findFx(channelId, instanceId);
	if (!s) { return false; }
	s->bypassed = bypassed;
	return true;
}

bool ReaperFxChain::setChainBypassed(std::uint32_t channelId, bool bypassed)
{
	ensureChannel(channelId).bypassed = bypassed;
	return true;
}

bool ReaperFxChain::isChainBypassed(std::uint32_t channelId) const
{
	const auto* ch = findChannel(channelId);
	return ch ? ch->bypassed : false;
}

bool ReaperFxChain::setFxWetPercent(std::uint32_t channelId, std::uint32_t instanceId, float wetPercent)
{
	auto* s = findFx(channelId, instanceId);
	if (!s) { return false; }
	s->wetPercent = std::clamp(wetPercent, 0.0f, 100.0f);
	return true;
}

bool ReaperFxChain::setFxDeltaSolo(std::uint32_t channelId, std::uint32_t instanceId, bool deltaSolo)
{
	auto* s = findFx(channelId, instanceId);
	if (!s) { return false; }
	s->deltaSolo = deltaSolo;
	return true;
}

bool ReaperFxChain::setFxPinRouting(std::uint32_t channelId, std::uint32_t instanceId, const FxPinRouting& pins)
{
	auto* s = findFx(channelId, instanceId);
	if (!s) { return false; }
	s->pinRouting = pins;
	return true;
}

bool ReaperFxChain::setFxParam(std::uint32_t channelId, std::uint32_t instanceId,
	const std::string& paramName, float normalizedValue)
{
	auto* s = findFx(channelId, instanceId);
	if (!s || paramName.empty()) { return false; }
	const float v = std::clamp(normalizedValue, 0.0f, 1.0f);
	s->params[paramName] = v;

	m_lastTouched.valid = true;
	m_lastTouched.channelId = channelId;
	m_lastTouched.fxInstanceId = instanceId;
	m_lastTouched.fxName = s->displayName;
	m_lastTouched.paramName = paramName;
	m_lastTouched.normalizedValue = v;
	return true;
}

float ReaperFxChain::totalCpuEstimate(std::uint32_t channelId) const
{
	const auto* ch = findChannel(channelId);
	if (!ch || ch->bypassed) { return 0.0f; }
	float sum = 0.0f;
	for (const auto& s : ch->slots)
	{
		if (!s.bypassed)
		{
			sum += s.cpuEstimatePercent;
		}
	}
	return sum;
}

float ReaperFxChain::applyWetDryOrDelta(float dry, float wet, float wetPercent, bool deltaSolo)
{
	const float mix = std::clamp(wetPercent, 0.0f, 100.0f) * 0.01f;
	if (deltaSolo)
	{
		// Phase-inverted dry subtracted from wet: hear only effect contribution
		return (wet - dry) * mix;
	}
	return dry * (1.0f - mix) + wet * mix;
}

void ReaperFxChain::applyStereoWetDryOrDelta(float dryL, float dryR, float wetL, float wetR,
	float wetPercent, bool deltaSolo, float& outL, float& outR)
{
	outL = applyWetDryOrDelta(dryL, wetL, wetPercent, deltaSolo);
	outR = applyWetDryOrDelta(dryR, wetR, wetPercent, deltaSolo);
}

std::uint32_t ReaperFxChain::createAutomationClipForLastTouched(
	HybridAutomationEngine& automation, const std::string& clipName, double lengthBars) const
{
	if (!m_lastTouched.valid) { return 0; }
	AutomationTarget target;
	target.scope = (m_lastTouched.channelId == kMasterChannelId)
		? AutomationTargetScope::Master
		: AutomationTargetScope::PluginFX;
	target.targetName = m_lastTouched.fxName;
	target.paramName = m_lastTouched.paramName;
	target.minValue = 0.0;
	target.maxValue = 1.0;

	automation.recordTouchedParameter(target);
	const std::string resolvedName = clipName.empty()
		? (m_lastTouched.fxName + " - " + m_lastTouched.paramName)
		: clipName;
	return automation.createAutomationClip(nullptr, resolvedName, target, lengthBars);
}

std::uint32_t ReaperFxChain::createInlineLaneForLastTouched(HybridAutomationEngine& automation) const
{
	if (!m_lastTouched.valid) { return 0; }
	AutomationTarget target;
	target.scope = (m_lastTouched.channelId == kMasterChannelId)
		? AutomationTargetScope::Master
		: AutomationTargetScope::PluginFX;
	target.targetName = m_lastTouched.fxName;
	target.paramName = m_lastTouched.paramName;
	target.minValue = 0.0;
	target.maxValue = 1.0;

	automation.recordTouchedParameter(target);
	return automation.createInlineLane(m_lastTouched.channelId, target);
}

std::string ReaperFxChain::saveChainPreset(std::uint32_t channelId, const std::string& presetName) const
{
	std::ostringstream oss;
	oss << "[FxChainPreset]\n";
	oss << "name=" << escapeIni(presetName) << '\n';
	oss << "bypassed=" << (isChainBypassed(channelId) ? 1 : 0) << '\n';

	const auto& slots = slotsForChannel(channelId);
	oss << "count=" << slots.size() << '\n';
	for (std::size_t i = 0; i < slots.size(); ++i)
	{
		const auto& s = slots[i];
		oss << "\n[FX." << i << "]\n";
		oss << "pluginId=" << escapeIni(s.pluginId) << '\n';
		oss << "displayName=" << escapeIni(s.displayName) << '\n';
		oss << "vendor=" << escapeIni(s.vendor) << '\n';
		oss << "format=" << escapeIni(s.format) << '\n';
		oss << "bypassed=" << (s.bypassed ? 1 : 0) << '\n';
		oss << "wetPercent=" << s.wetPercent << '\n';
		oss << "deltaSolo=" << (s.deltaSolo ? 1 : 0) << '\n';
		oss << "cpu=" << s.cpuEstimatePercent << '\n';
		oss << "activePreset=" << escapeIni(s.activePreset) << '\n';
		oss << "inPins=" << s.pinRouting.numInputPins << '\n';
		oss << "outPins=" << s.pinRouting.numOutputPins << '\n';
		oss << "inMap=" << joinInts(s.pinRouting.inputMap) << '\n';
		oss << "outMap=" << joinInts(s.pinRouting.outputMap) << '\n';
		for (const auto& kv : s.params)
		{
			oss << "param." << escapeIni(kv.first) << '=' << kv.second << '\n';
		}
	}
	return oss.str();
}

bool ReaperFxChain::loadChainPreset(std::uint32_t channelId, const std::string& iniData,
	std::string* outPresetName, bool replaceExisting)
{
	std::istringstream iss(iniData);
	std::string line;
	std::string section;
	bool sawHeader = false;
	bool chainBypassed = false;
	std::string presetName;
	std::vector<FxSlot> loaded;
	FxSlot* current = nullptr;

	while (std::getline(iss, line))
	{
		if (!line.empty() && line.back() == '\r') { line.pop_back(); }
		if (line.empty() || line[0] == ';' || line[0] == '#') { continue; }
		if (line.front() == '[' && line.back() == ']')
		{
			section = line.substr(1, line.size() - 2);
			if (section == "FxChainPreset")
			{
				sawHeader = true;
				current = nullptr;
			}
			else if (section.rfind("FX.", 0) == 0)
			{
				FxSlot slot;
				slot.instanceId = m_nextInstanceId++;
				loaded.push_back(std::move(slot));
				current = &loaded.back();
			}
			continue;
		}
		const std::size_t eq = line.find('=');
		if (eq == std::string::npos) { continue; }
		const std::string key = line.substr(0, eq);
		const std::string val = line.substr(eq + 1);

		if (section == "FxChainPreset")
		{
			if (key == "name") { presetName = unescapeIni(val); }
			else if (key == "bypassed") { chainBypassed = (val != "0"); }
		}
		else if (current != nullptr)
		{
			if (key == "pluginId") { current->pluginId = unescapeIni(val); }
			else if (key == "displayName") { current->displayName = unescapeIni(val); }
			else if (key == "vendor") { current->vendor = unescapeIni(val); }
			else if (key == "format") { current->format = unescapeIni(val); }
			else if (key == "bypassed") { current->bypassed = (val != "0"); }
			else if (key == "wetPercent") { current->wetPercent = std::clamp(std::stof(val), 0.0f, 100.0f); }
			else if (key == "deltaSolo") { current->deltaSolo = (val != "0"); }
			else if (key == "cpu") { current->cpuEstimatePercent = std::stof(val); }
			else if (key == "activePreset") { current->activePreset = unescapeIni(val); }
			else if (key == "inPins") { current->pinRouting.numInputPins = std::stoi(val); }
			else if (key == "outPins") { current->pinRouting.numOutputPins = std::stoi(val); }
			else if (key == "inMap") { current->pinRouting.inputMap = parseInts(val); }
			else if (key == "outMap") { current->pinRouting.outputMap = parseInts(val); }
			else if (key.rfind("param.", 0) == 0)
			{
				current->params[unescapeIni(key.substr(6))] = std::clamp(std::stof(val), 0.0f, 1.0f);
			}
		}
	}

	if (!sawHeader) { return false; }
	auto& ch = ensureChannel(channelId);
	if (replaceExisting) { ch.slots.clear(); }
	ch.bypassed = chainBypassed;
	for (auto& s : loaded)
	{
		ch.slots.push_back(std::move(s));
	}
	if (outPresetName) { *outPresetName = presetName; }
	return true;
}

std::string ReaperFxChain::saveChainLmx(std::uint32_t channelId, const std::string& presetName,
	const std::string& author, const std::vector<std::string>& tags) const
{
	UnifiedPresetHeader h;
	h.kind = PresetKind::FxChain;
	h.name = presetName;
	h.target = "fxchain";
	h.author = author;
	h.tags = tags;
	return UnifiedPreset::serializeFxChain(h, *this, channelId);
}

bool ReaperFxChain::loadChainLmx(std::uint32_t channelId, const std::string& lmxData,
	std::string* outPresetName, std::string* outError, bool replaceExisting)
{
	const LmxLoadResult res = UnifiedPreset::deserialize(lmxData, PresetKind::FxChain);
	if (!res.ok)
	{
		if (outError) { *outError = res.error; }
		return false;
	}
	if (!UnifiedPreset::applyFxChain(res, *this, channelId, replaceExisting))
	{
		if (outError) { *outError = "Failed to apply FX chain from LMX preset"; }
		return false;
	}
	if (outPresetName) { *outPresetName = res.header.name; }
	return true;
}

} // namespace lmms::studio

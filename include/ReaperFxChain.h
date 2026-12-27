/*
 * ReaperFxChain.h - Reaper-style unlimited FX Chain engine & Add FX Browser catalog
 *
 * Supports unlimited ordered FX slots per mixer channel (plus Master channel id 0),
 * drag/drop reorder, duplicate, individual/global bypass, per-FX Wet/Dry (0..100%),
 * Delta Solo (wet - dry), 1/2 + 3/4 sidechain channel pin routing, INI presets,
 * HybridAutomation last-touched parameter hook, and searchable PluginAutoScanner catalog.
 *
 * Clean-room original C++17 implementation for LMMS 1.3.0-alpha.2.
 * Zero Qt dependency; Windows 10 MSVC / MinGW-w64 safe (pure ASCII).
 */

#ifndef LMMS_REAPER_FX_CHAIN_H
#define LMMS_REAPER_FX_CHAIN_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "HybridAutomation.h"
#include "PluginAutoScanner.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace lmms::studio
{

enum class FxCategory : int
{
	All = 0,
	BuiltIn,
	VST3,
	VST2,
	LV2,
	LADSPA,
	Favorites,
	Recent
};

struct FxPinRouting
{
	int numInputPins = 2;             // 2 (stereo) or 4 (stereo + sidechain 3/4)
	int numOutputPins = 2;
	std::vector<int> inputMap{0, 1};  // logical FX input -> channel bus index (0=1L,1=2R,2=3SC_L,3=4SC_R)
	std::vector<int> outputMap{0, 1}; // logical FX output -> channel bus index

	void configureStereo12();
	void configureSidechain34();
	bool usesSidechain34() const;
	std::string badgeText() const;
};

struct FxSlot
{
	std::uint32_t instanceId = 0;
	std::string pluginId;
	std::string displayName;
	std::string vendor;
	std::string format;               // "Built-in", "VST3", "VST2", "LV2", "LADSPA"
	bool bypassed = false;
	float wetPercent = 100.0f;        // 0..100%
	bool deltaSolo = false;           // true: output = wet - dry
	float cpuEstimatePercent = 0.5f;
	std::string activePreset;
	FxPinRouting pinRouting;
	std::unordered_map<std::string, float> params;
};

struct LastTouchedParam
{
	bool valid = false;
	std::uint32_t channelId = 0;
	std::uint32_t fxInstanceId = 0;
	std::string fxName;
	std::string paramName;
	float normalizedValue = 0.0f;
};

struct FxBrowserEntry
{
	std::string pluginId;
	std::string displayName;
	std::string vendor;
	std::string format;               // "Built-in", "VST3", "VST2", "LV2", "LADSPA"
	bool isFavorite = false;
	int recentRank = 0;               // higher = more recent (0 = never used)
};

class FxBrowserCatalog
{
public:
	FxBrowserCatalog();

	void loadBuiltIns();
	void importFromScanner(const PluginAutoScanner& scanner);
	void addEntry(const FxBrowserEntry& entry);

	void setFavorite(const std::string& pluginId, bool favorite);
	bool isFavorite(const std::string& pluginId) const;
	void markUsed(const std::string& pluginId);

	std::vector<FxBrowserEntry> filter(FxCategory category, const std::string& query) const;
	const std::vector<FxBrowserEntry>& entries() const { return m_entries; }

private:
	int m_recentCounter = 0;
	std::vector<FxBrowserEntry> m_entries;
};

class ReaperFxChain
{
public:
	static constexpr std::uint32_t kMasterChannelId = 0;

	ReaperFxChain() = default;

	// Channel FX operations (unlimited ordered list)
	std::uint32_t addFx(std::uint32_t channelId, const std::string& pluginId,
		const std::string& displayName, const std::string& format = "Built-in",
		const std::string& vendor = "");
	bool removeFx(std::uint32_t channelId, std::uint32_t instanceId);
	std::uint32_t duplicateFx(std::uint32_t channelId, std::uint32_t instanceId);
	bool moveFx(std::uint32_t channelId, std::size_t fromIndex, std::size_t toIndex);
	bool moveFxUp(std::uint32_t channelId, std::uint32_t instanceId);
	bool moveFxDown(std::uint32_t channelId, std::uint32_t instanceId);

	FxSlot* findFx(std::uint32_t channelId, std::uint32_t instanceId);
	const FxSlot* findFx(std::uint32_t channelId, std::uint32_t instanceId) const;
	const std::vector<FxSlot>& slotsForChannel(std::uint32_t channelId) const;

	// Bypass, Wet/Dry mix, Delta Solo, Pin Routing
	bool setFxBypassed(std::uint32_t channelId, std::uint32_t instanceId, bool bypassed);
	bool setChainBypassed(std::uint32_t channelId, bool bypassed);
	bool isChainBypassed(std::uint32_t channelId) const;

	bool setFxWetPercent(std::uint32_t channelId, std::uint32_t instanceId, float wetPercent);
	bool setFxDeltaSolo(std::uint32_t channelId, std::uint32_t instanceId, bool deltaSolo);
	bool setFxPinRouting(std::uint32_t channelId, std::uint32_t instanceId, const FxPinRouting& pins);
	bool setFxParam(std::uint32_t channelId, std::uint32_t instanceId,
		const std::string& paramName, float normalizedValue);

	float totalCpuEstimate(std::uint32_t channelId) const;

	// DSP helper for Wet/Dry mix & Delta Solo (phase-inverted dry subtracted from wet)
	static float applyWetDryOrDelta(float dry, float wet, float wetPercent, bool deltaSolo);
	static void applyStereoWetDryOrDelta(float dryL, float dryR, float wetL, float wetR,
		float wetPercent, bool deltaSolo, float& outL, float& outR);

	// Last touched parameter hook -> HybridAutomation
	const LastTouchedParam& lastTouched() const { return m_lastTouched; }
	std::uint32_t createAutomationClipForLastTouched(HybridAutomationEngine& automation,
		const std::string& clipName = "", double lengthBars = 4.0) const;
	std::uint32_t createInlineLaneForLastTouched(HybridAutomationEngine& automation) const;

	// FX Chain Presets (INI/text serialization per channel or named chain preset)
	std::string saveChainPreset(std::uint32_t channelId, const std::string& presetName) const;
	bool loadChainPreset(std::uint32_t channelId, const std::string& iniData,
		std::string* outPresetName = nullptr, bool replaceExisting = true);

	// Unified .lmx preset adapters (alongside legacy INI helpers)
	std::string saveChainLmx(std::uint32_t channelId, const std::string& presetName,
		const std::string& author = "", const std::vector<std::string>& tags = {}) const;
	bool loadChainLmx(std::uint32_t channelId, const std::string& lmxData,
		std::string* outPresetName = nullptr, std::string* outError = nullptr,
		bool replaceExisting = true);

private:
	struct ChannelChain
	{
		bool bypassed = false;
		std::vector<FxSlot> slots;
	};

	ChannelChain& ensureChannel(std::uint32_t channelId);
	const ChannelChain* findChannel(std::uint32_t channelId) const;

	std::uint32_t m_nextInstanceId = 1;
	std::unordered_map<std::uint32_t, ChannelChain> m_chains;
	LastTouchedParam m_lastTouched{};
};

} // namespace lmms::studio

#endif // LMMS_REAPER_FX_CHAIN_H

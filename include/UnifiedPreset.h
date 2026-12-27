/*
 * UnifiedPreset.h - Unified .lmx preset file format for Plugins, Mixer Channels & FX Chains
 *
 * One single extension (.lmx) across the entire LMMS Studio overlay:
 *   - PresetKind::Plugin       (SpectralQ4, PitchCraft, StudioSampler, MidiSketch, or generic LMMS plugin ID)
 *   - PresetKind::MixerChannel (volume, pan, stereo width, pan law, mute/solo, sends/sidechain, linked FX chain)
 *   - PresetKind::FxChain      (ordered ReaperFxChain slots, wet/dry, delta solo, pins, bypass, per-FX params)
 *
 * Human-readable INI/key-value format with safe round-trip escaping,
 * type auto-detection on load, and explicit validation errors.
 *
 * Clean-room original C++17 implementation for LMMS 1.3.0-alpha.2.
 * Zero Qt dependency; Windows 10 MSVC / MinGW-w64 safe (pure ASCII).
 */

#ifndef LMMS_UNIFIED_PRESET_H
#define LMMS_UNIFIED_PRESET_H

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include "FlexibleRouting.h"
#include "ReaperFxChain.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace lmms::studio
{

enum class PresetKind : int
{
	Unknown = 0,
	Plugin,
	MixerChannel,
	FxChain
};

struct UnifiedPresetHeader
{
	std::string format = "LMX";
	int version = 1;
	PresetKind kind = PresetKind::Unknown;
	std::string name;
	std::string target;   // e.g. "SpectralQ4", "PitchCraft", "StudioSampler", "MidiSketch", "mixer", or plugin ID
	std::string author;
	std::vector<std::string> tags;
};

struct MixerChannelPresetData
{
	std::string name;
	std::uint32_t colorRgb = 0x38BDF8u;
	bool muted = false;
	bool solo = false;
	bool soloSafe = false;
	float volume = 1.0f;
	float pan = 0.0f;
	float stereoWidth = 1.0f;
	PanLaw panLaw = PanLaw::EqualPowerMinus3dB;
	std::vector<TrackSend> sends;
	bool hasFxChain = false;
};

struct LmxLoadResult
{
	bool ok = false;
	std::string error;
	UnifiedPresetHeader header;
	std::map<std::string, std::string> params;
	MixerChannelPresetData mixer;
	bool fxChainBypassed = false;
	std::vector<FxSlot> fxSlots;
};

class UnifiedPreset
{
public:
	static constexpr const char* kExtension = ".lmx";
	static constexpr const char* kFormatTag = "LMX";
	static constexpr int kCurrentVersion = 1;

	static std::string kindToString(PresetKind kind);
	static PresetKind stringToKind(const std::string& str);
	static bool isLmxPath(const std::string& path);

	// Safe round-trip escaping for INI values (backslash, newline, CR, '=', ';', '#')
	static std::string escapeValue(const std::string& raw);
	static std::string unescapeValue(const std::string& escaped);

	// Serialization
	static std::string serializePlugin(const UnifiedPresetHeader& header,
		const std::map<std::string, std::string>& params);

	static std::string serializeMixerChannel(const UnifiedPresetHeader& header,
		const MixerChannel& channel,
		const std::vector<TrackSend>& sends = {},
		const ReaperFxChain* fxChain = nullptr);

	static std::string serializeFxChain(const UnifiedPresetHeader& header,
		const ReaperFxChain& fxChain,
		std::uint32_t channelId);

	// Convenience plugin adapters for built-in studio plugins & generic plugin IDs
	static std::string savePluginParams(const std::string& targetPluginId,
		const std::string& presetName,
		const std::map<std::string, std::string>& params,
		const std::string& author = "",
		const std::vector<std::string>& tags = {});

	static bool loadPluginParams(const std::string& lmxText,
		const std::string& expectedTarget,
		std::map<std::string, std::string>& outParams,
		std::string* outError = nullptr,
		UnifiedPresetHeader* outHeader = nullptr);

	// Inspection & parsing (auto-detects kind when expectedKind == PresetKind::Unknown)
	static bool inspectHeader(const std::string& lmxText,
		UnifiedPresetHeader& outHeader,
		std::string* outError = nullptr);

	static LmxLoadResult deserialize(const std::string& lmxText,
		PresetKind expectedKind = PresetKind::Unknown);

	// Apply helpers
	static bool applyFxChain(const LmxLoadResult& loaded,
		ReaperFxChain& fxChain,
		std::uint32_t channelId,
		bool replaceExisting = true);

	static bool applyMixerChannel(const LmxLoadResult& loaded,
		MixerChannel& outChannel,
		std::vector<TrackSend>* outSends = nullptr,
		ReaperFxChain* outFxChain = nullptr);
};

} // namespace lmms::studio

#endif // LMMS_UNIFIED_PRESET_H

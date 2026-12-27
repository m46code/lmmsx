/*
 * UnifiedPreset.cpp - Unified .lmx preset format implementation
 *
 * Clean-room original C++17 implementation; pure ASCII for Windows 10 MSVC without /utf-8.
 */

#include "UnifiedPreset.h"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <sstream>

namespace lmms::studio
{

namespace
{

std::string toLowerAscii(std::string s)
{
	std::transform(s.begin(), s.end(), s.begin(),
		[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	return s;
}

std::string trimAscii(const std::string& s)
{
	std::size_t a = 0;
	while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) { ++a; }
	std::size_t b = s.size();
	while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) { --b; }
	return s.substr(a, b - a);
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
	std::string tok;
	while (std::getline(iss, tok, ','))
	{
		tok = trimAscii(tok);
		if (!tok.empty())
		{
			out.push_back(std::stoi(tok));
		}
	}
	return out;
}

std::string joinTags(const std::vector<std::string>& tags)
{
	std::ostringstream oss;
	for (std::size_t i = 0; i < tags.size(); ++i)
	{
		if (i > 0) { oss << ','; }
		oss << UnifiedPreset::escapeValue(tags[i]);
	}
	return oss.str();
}

std::vector<std::string> parseTags(const std::string& s)
{
	std::vector<std::string> out;
	if (s.empty()) { return out; }
	std::string cur;
	bool escaped = false;
	for (char c : s)
	{
		if (escaped)
		{
			cur.push_back('\\');
			cur.push_back(c);
			escaped = false;
		}
		else if (c == '\\')
		{
			escaped = true;
		}
		else if (c == ',')
		{
			std::string item = trimAscii(UnifiedPreset::unescapeValue(cur));
			if (!item.empty()) { out.push_back(item); }
			cur.clear();
		}
		else
		{
			cur.push_back(c);
		}
	}
	if (escaped) { cur.push_back('\\'); }
	std::string last = trimAscii(UnifiedPreset::unescapeValue(cur));
	if (!last.empty()) { out.push_back(last); }
	return out;
}

void writeHeader(std::ostringstream& oss, const UnifiedPresetHeader& header, PresetKind forcedKind)
{
	const PresetKind kind = (forcedKind != PresetKind::Unknown) ? forcedKind : header.kind;
	oss << "[LMX]\n";
	oss << "format=" << UnifiedPreset::kFormatTag << '\n';
	oss << "version=" << UnifiedPreset::kCurrentVersion << '\n';
	oss << "kind=" << UnifiedPreset::kindToString(kind) << '\n';
	oss << "name=" << UnifiedPreset::escapeValue(header.name) << '\n';
	oss << "target=" << UnifiedPreset::escapeValue(header.target) << '\n';
	oss << "author=" << UnifiedPreset::escapeValue(header.author) << '\n';
	oss << "tags=" << joinTags(header.tags) << '\n';
}

void writeFxSlots(std::ostringstream& oss, const ReaperFxChain& fxChain, std::uint32_t channelId)
{
	const auto& slots = fxChain.slotsForChannel(channelId);
	oss << "\n[FxChain]\n";
	oss << "bypassed=" << (fxChain.isChainBypassed(channelId) ? 1 : 0) << '\n';
	oss << "count=" << slots.size() << '\n';

	for (std::size_t i = 0; i < slots.size(); ++i)
	{
		const auto& s = slots[i];
		oss << "\n[FX." << i << "]\n";
		oss << "pluginId=" << UnifiedPreset::escapeValue(s.pluginId) << '\n';
		oss << "displayName=" << UnifiedPreset::escapeValue(s.displayName) << '\n';
		oss << "vendor=" << UnifiedPreset::escapeValue(s.vendor) << '\n';
		oss << "format=" << UnifiedPreset::escapeValue(s.format) << '\n';
		oss << "bypassed=" << (s.bypassed ? 1 : 0) << '\n';
		oss << "wetPercent=" << s.wetPercent << '\n';
		oss << "deltaSolo=" << (s.deltaSolo ? 1 : 0) << '\n';
		oss << "cpu=" << s.cpuEstimatePercent << '\n';
		oss << "activePreset=" << UnifiedPreset::escapeValue(s.activePreset) << '\n';
		oss << "inPins=" << s.pinRouting.numInputPins << '\n';
		oss << "outPins=" << s.pinRouting.numOutputPins << '\n';
		oss << "inMap=" << joinInts(s.pinRouting.inputMap) << '\n';
		oss << "outMap=" << joinInts(s.pinRouting.outputMap) << '\n';
		for (const auto& kv : s.params)
		{
			oss << "param." << UnifiedPreset::escapeValue(kv.first) << '=' << kv.second << '\n';
		}
	}
}

bool parseIntSafe(const std::string& val, int& out)
{
	try
	{
		std::size_t pos = 0;
		const int v = std::stoi(val, &pos);
		if (pos != val.size()) { return false; }
		out = v;
		return true;
	}
	catch (...)
	{
		return false;
	}
}

bool parseFloatSafe(const std::string& val, float& out)
{
	try
	{
		std::size_t pos = 0;
		const float v = std::stof(val, &pos);
		if (pos != val.size()) { return false; }
		out = v;
		return true;
	}
	catch (...)
	{
		return false;
	}
}

bool parseUInt32Safe(const std::string& val, std::uint32_t& out)
{
	try
	{
		std::size_t pos = 0;
		const unsigned long v = std::stoul(val, &pos);
		if (pos != val.size()) { return false; }
		out = static_cast<std::uint32_t>(v);
		return true;
	}
	catch (...)
	{
		return false;
	}
}

} // namespace

std::string UnifiedPreset::kindToString(PresetKind kind)
{
	switch (kind)
	{
	case PresetKind::Plugin: return "Plugin";
	case PresetKind::MixerChannel: return "MixerChannel";
	case PresetKind::FxChain: return "FxChain";
	default: return "Unknown";
	}
}

PresetKind UnifiedPreset::stringToKind(const std::string& str)
{
	const std::string low = toLowerAscii(trimAscii(str));
	if (low == "plugin") { return PresetKind::Plugin; }
	if (low == "mixerchannel" || low == "mixer") { return PresetKind::MixerChannel; }
	if (low == "fxchain" || low == "fx") { return PresetKind::FxChain; }
	return PresetKind::Unknown;
}

bool UnifiedPreset::isLmxPath(const std::string& path)
{
	const std::string low = toLowerAscii(path);
	const std::string ext = kExtension;
	return low.size() >= ext.size() && low.compare(low.size() - ext.size(), ext.size(), ext) == 0;
}

std::string UnifiedPreset::escapeValue(const std::string& raw)
{
	std::string out;
	out.reserve(raw.size());
	for (char c : raw)
	{
		switch (c)
		{
		case '\\': out += "\\\\"; break;
		case '\n': out += "\\n"; break;
		case '\r': out += "\\r"; break;
		case '=':  out += "\\e"; break;
		case ';':  out += "\\s"; break;
		case '#':  out += "\\h"; break;
		case ',':  out += "\\c"; break;
		default:   out.push_back(c); break;
		}
	}
	return out;
}

std::string UnifiedPreset::unescapeValue(const std::string& escaped)
{
	std::string out;
	out.reserve(escaped.size());
	for (std::size_t i = 0; i < escaped.size(); ++i)
	{
		if (escaped[i] == '\\' && i + 1 < escaped.size())
		{
			const char n = escaped[++i];
			switch (n)
			{
			case '\\': out.push_back('\\'); break;
			case 'n':  out.push_back('\n'); break;
			case 'r':  out.push_back('\r'); break;
			case 'e':  out.push_back('='); break;
			case 's':  out.push_back(';'); break;
			case 'h':  out.push_back('#'); break;
			case 'c':  out.push_back(','); break;
			default:   out.push_back(n); break;
			}
		}
		else
		{
			out.push_back(escaped[i]);
		}
	}
	return out;
}

std::string UnifiedPreset::serializePlugin(const UnifiedPresetHeader& header,
	const std::map<std::string, std::string>& params)
{
	std::ostringstream oss;
	writeHeader(oss, header, PresetKind::Plugin);
	oss << "\n[Params]\n";
	for (const auto& kv : params)
	{
		oss << escapeValue(kv.first) << '=' << escapeValue(kv.second) << '\n';
	}
	return oss.str();
}

std::string UnifiedPreset::serializeMixerChannel(const UnifiedPresetHeader& header,
	const MixerChannel& channel,
	const std::vector<TrackSend>& sends,
	const ReaperFxChain* fxChain)
{
	std::ostringstream oss;
	UnifiedPresetHeader h = header;
	if (h.target.empty()) { h.target = "mixer"; }
	if (h.name.empty()) { h.name = channel.name; }
	writeHeader(oss, h, PresetKind::MixerChannel);

	oss << "\n[MixerChannel]\n";
	oss << "name=" << escapeValue(channel.name) << '\n';
	oss << "colorRgb=" << channel.colorRgb << '\n';
	oss << "muted=" << (channel.muted ? 1 : 0) << '\n';
	oss << "solo=" << (channel.solo ? 1 : 0) << '\n';
	oss << "soloSafe=" << (channel.soloSafe ? 1 : 0) << '\n';
	oss << std::setprecision(6);
	oss << "volume=" << channel.volume << '\n';
	oss << "pan=" << channel.pan << '\n';
	oss << "stereoWidth=" << channel.stereoWidth << '\n';
	oss << "panLaw=" << static_cast<int>(channel.panLaw) << '\n';
	oss << "sendCount=" << sends.size() << '\n';
	oss << "hasFxChain=" << (fxChain ? 1 : 0) << '\n';

	for (std::size_t i = 0; i < sends.size(); ++i)
	{
		const auto& sd = sends[i];
		oss << "\n[Send." << i << "]\n";
		oss << "destTrackId=" << sd.destTrackId << '\n';
		oss << "tap=" << static_cast<int>(sd.tap) << '\n';
		oss << "gain=" << sd.gain << '\n';
		oss << "pan=" << sd.pan << '\n';
		oss << "srcChannelOffset=" << sd.srcChannelOffset << '\n';
		oss << "dstChannelOffset=" << sd.dstChannelOffset << '\n';
		oss << "muted=" << (sd.muted ? 1 : 0) << '\n';
	}

	if (fxChain)
	{
		writeFxSlots(oss, *fxChain, channel.id);
	}
	return oss.str();
}

std::string UnifiedPreset::serializeFxChain(const UnifiedPresetHeader& header,
	const ReaperFxChain& fxChain,
	std::uint32_t channelId)
{
	std::ostringstream oss;
	UnifiedPresetHeader h = header;
	if (h.target.empty()) { h.target = "fxchain"; }
	writeHeader(oss, h, PresetKind::FxChain);
	writeFxSlots(oss, fxChain, channelId);
	return oss.str();
}

std::string UnifiedPreset::savePluginParams(const std::string& targetPluginId,
	const std::string& presetName,
	const std::map<std::string, std::string>& params,
	const std::string& author,
	const std::vector<std::string>& tags)
{
	UnifiedPresetHeader h;
	h.kind = PresetKind::Plugin;
	h.name = presetName;
	h.target = targetPluginId;
	h.author = author;
	h.tags = tags;
	return serializePlugin(h, params);
}

bool UnifiedPreset::loadPluginParams(const std::string& lmxText,
	const std::string& expectedTarget,
	std::map<std::string, std::string>& outParams,
	std::string* outError,
	UnifiedPresetHeader* outHeader)
{
	const LmxLoadResult res = deserialize(lmxText, PresetKind::Plugin);
	if (!res.ok)
	{
		if (outError) { *outError = res.error; }
		return false;
	}
	if (!expectedTarget.empty() && toLowerAscii(res.header.target) != toLowerAscii(expectedTarget))
	{
		if (outError)
		{
			*outError = "Target mismatch: expected '" + expectedTarget
				+ "', got '" + res.header.target + "'";
		}
		return false;
	}
	outParams = res.params;
	if (outHeader) { *outHeader = res.header; }
	return true;
}

bool UnifiedPreset::inspectHeader(const std::string& lmxText,
	UnifiedPresetHeader& outHeader,
	std::string* outError)
{
	std::istringstream iss(lmxText);
	std::string line;
	std::string section;
	bool sawLmx = false;
	bool sawFormat = false;
	UnifiedPresetHeader h;

	while (std::getline(iss, line))
	{
		if (!line.empty() && line.back() == '\r') { line.pop_back(); }
		const std::string t = trimAscii(line);
		if (t.empty() || t[0] == ';' || t[0] == '#') { continue; }
		if (t.front() == '[' && t.back() == ']')
		{
			section = t.substr(1, t.size() - 2);
			if (section == "LMX") { sawLmx = true; }
			else if (sawLmx) { break; }
			continue;
		}
		if (section != "LMX") { continue; }
		const std::size_t eq = t.find('=');
		if (eq == std::string::npos) { continue; }
		const std::string key = trimAscii(t.substr(0, eq));
		const std::string val = t.substr(eq + 1);

		if (key == "format")
		{
			sawFormat = true;
			h.format = trimAscii(val);
			if (h.format != kFormatTag)
			{
				if (outError) { *outError = "Invalid LMX format tag: " + h.format; }
				return false;
			}
		}
		else if (key == "version")
		{
			int ver = 0;
			if (!parseIntSafe(trimAscii(val), ver) || ver <= 0)
			{
				if (outError) { *outError = "Invalid LMX version"; }
				return false;
			}
			if (ver > kCurrentVersion)
			{
				if (outError) { *outError = "Unsupported LMX version: " + std::to_string(ver); }
				return false;
			}
			h.version = ver;
		}
		else if (key == "kind") { h.kind = stringToKind(val); }
		else if (key == "name") { h.name = unescapeValue(val); }
		else if (key == "target") { h.target = unescapeValue(val); }
		else if (key == "author") { h.author = unescapeValue(val); }
		else if (key == "tags") { h.tags = parseTags(val); }
	}

	if (!sawLmx || !sawFormat)
	{
		if (outError) { *outError = "Missing [LMX] header or format=LMX field"; }
		return false;
	}
	if (h.kind == PresetKind::Unknown)
	{
		if (outError) { *outError = "Unknown or missing preset kind"; }
		return false;
	}
	outHeader = std::move(h);
	return true;
}

LmxLoadResult UnifiedPreset::deserialize(const std::string& lmxText, PresetKind expectedKind)
{
	LmxLoadResult res;
	if (!inspectHeader(lmxText, res.header, &res.error))
	{
		return res;
	}
	if (expectedKind != PresetKind::Unknown && res.header.kind != expectedKind)
	{
		res.error = "Preset kind mismatch: expected " + kindToString(expectedKind)
			+ ", got " + kindToString(res.header.kind);
		return res;
	}

	std::istringstream iss(lmxText);
	std::string line;
	std::string section;
	FxSlot* curFx = nullptr;
	TrackSend* curSend = nullptr;
	std::uint32_t nextFxId = 1;

	while (std::getline(iss, line))
	{
		if (!line.empty() && line.back() == '\r') { line.pop_back(); }
		const std::string t = trimAscii(line);
		if (t.empty() || t[0] == ';' || t[0] == '#') { continue; }
		if (t.front() == '[' && t.back() == ']')
		{
			section = t.substr(1, t.size() - 2);
			curFx = nullptr;
			curSend = nullptr;
			if (section.rfind("FX.", 0) == 0)
			{
				FxSlot slot;
				slot.instanceId = nextFxId++;
				res.fxSlots.push_back(std::move(slot));
				curFx = &res.fxSlots.back();
			}
			else if (section.rfind("Send.", 0) == 0)
			{
				TrackSend sd;
				res.mixer.sends.push_back(sd);
				curSend = &res.mixer.sends.back();
			}
			continue;
		}
		const std::size_t eq = t.find('=');
		if (eq == std::string::npos)
		{
			res.error = "Malformed line (missing '='): " + t;
			return res;
		}
		const std::string key = t.substr(0, eq);
		const std::string val = t.substr(eq + 1);

		if (section == "LMX")
		{
			continue;
		}
		else if (section == "Params")
		{
			res.params[unescapeValue(key)] = unescapeValue(val);
		}
		else if (section == "MixerChannel")
		{
			if (key == "name") { res.mixer.name = unescapeValue(val); }
			else if (key == "colorRgb") { parseUInt32Safe(val, res.mixer.colorRgb); }
			else if (key == "muted") { res.mixer.muted = (val != "0"); }
			else if (key == "solo") { res.mixer.solo = (val != "0"); }
			else if (key == "soloSafe") { res.mixer.soloSafe = (val != "0"); }
			else if (key == "volume")
			{
				if (!parseFloatSafe(val, res.mixer.volume))
				{
					res.error = "Invalid mixer volume value";
					return res;
				}
			}
			else if (key == "pan")
			{
				if (!parseFloatSafe(val, res.mixer.pan))
				{
					res.error = "Invalid mixer pan value";
					return res;
				}
			}
			else if (key == "stereoWidth")
			{
				if (!parseFloatSafe(val, res.mixer.stereoWidth))
				{
					res.error = "Invalid mixer stereoWidth value";
					return res;
				}
			}
			else if (key == "panLaw")
			{
				int pl = 1;
				if (parseIntSafe(val, pl)) { res.mixer.panLaw = static_cast<PanLaw>(std::clamp(pl, 0, 3)); }
			}
			else if (key == "hasFxChain") { res.mixer.hasFxChain = (val != "0"); }
		}
		else if (curSend != nullptr)
		{
			if (key == "destTrackId") { parseUInt32Safe(val, curSend->destTrackId); }
			else if (key == "tap")
			{
				int tp = 1;
				if (parseIntSafe(val, tp)) { curSend->tap = static_cast<SendTapPoint>(std::clamp(tp, 0, 2)); }
			}
			else if (key == "gain") { parseFloatSafe(val, curSend->gain); }
			else if (key == "pan") { parseFloatSafe(val, curSend->pan); }
			else if (key == "srcChannelOffset") { parseIntSafe(val, curSend->srcChannelOffset); }
			else if (key == "dstChannelOffset") { parseIntSafe(val, curSend->dstChannelOffset); }
			else if (key == "muted") { curSend->muted = (val != "0"); }
		}
		else if (section == "FxChain")
		{
			if (key == "bypassed") { res.fxChainBypassed = (val != "0"); }
		}
		else if (curFx != nullptr)
		{
			if (key == "pluginId") { curFx->pluginId = unescapeValue(val); }
			else if (key == "displayName") { curFx->displayName = unescapeValue(val); }
			else if (key == "vendor") { curFx->vendor = unescapeValue(val); }
			else if (key == "format") { curFx->format = unescapeValue(val); }
			else if (key == "bypassed") { curFx->bypassed = (val != "0"); }
			else if (key == "wetPercent")
			{
				float w = 100.0f;
				if (!parseFloatSafe(val, w))
				{
					res.error = "Invalid FX wetPercent value";
					return res;
				}
				curFx->wetPercent = std::clamp(w, 0.0f, 100.0f);
			}
			else if (key == "deltaSolo") { curFx->deltaSolo = (val != "0"); }
			else if (key == "cpu") { parseFloatSafe(val, curFx->cpuEstimatePercent); }
			else if (key == "activePreset") { curFx->activePreset = unescapeValue(val); }
			else if (key == "inPins") { parseIntSafe(val, curFx->pinRouting.numInputPins); }
			else if (key == "outPins") { parseIntSafe(val, curFx->pinRouting.numOutputPins); }
			else if (key == "inMap") { curFx->pinRouting.inputMap = parseInts(val); }
			else if (key == "outMap") { curFx->pinRouting.outputMap = parseInts(val); }
			else if (key.rfind("param.", 0) == 0)
			{
				float pv = 0.0f;
				if (parseFloatSafe(val, pv))
				{
					curFx->params[unescapeValue(key.substr(6))] = std::clamp(pv, 0.0f, 1.0f);
				}
			}
		}
	}

	res.ok = true;
	return res;
}

bool UnifiedPreset::applyFxChain(const LmxLoadResult& loaded,
	ReaperFxChain& fxChain,
	std::uint32_t channelId,
	bool replaceExisting)
{
	if (!loaded.ok) { return false; }
	if (loaded.header.kind != PresetKind::FxChain
		&& loaded.header.kind != PresetKind::MixerChannel)
	{
		return false;
	}
	if (replaceExisting)
	{
		// Remove existing slots cleanly via public API
		while (!fxChain.slotsForChannel(channelId).empty())
		{
			const std::uint32_t id = fxChain.slotsForChannel(channelId).front().instanceId;
			if (!fxChain.removeFx(channelId, id)) { break; }
		}
	}
	fxChain.setChainBypassed(channelId, loaded.fxChainBypassed);
	for (const auto& s : loaded.fxSlots)
	{
		const std::uint32_t id = fxChain.addFx(channelId, s.pluginId, s.displayName, s.format, s.vendor);
		fxChain.setFxBypassed(channelId, id, s.bypassed);
		fxChain.setFxWetPercent(channelId, id, s.wetPercent);
		fxChain.setFxDeltaSolo(channelId, id, s.deltaSolo);
		fxChain.setFxPinRouting(channelId, id, s.pinRouting);
		if (FxSlot* created = fxChain.findFx(channelId, id))
		{
			created->cpuEstimatePercent = s.cpuEstimatePercent;
			created->activePreset = s.activePreset;
		}
		for (const auto& kv : s.params)
		{
			fxChain.setFxParam(channelId, id, kv.first, kv.second);
		}
	}
	return true;
}

bool UnifiedPreset::applyMixerChannel(const LmxLoadResult& loaded,
	MixerChannel& outChannel,
	std::vector<TrackSend>* outSends,
	ReaperFxChain* outFxChain)
{
	if (!loaded.ok || loaded.header.kind != PresetKind::MixerChannel) { return false; }
	outChannel.name = loaded.mixer.name;
	outChannel.colorRgb = loaded.mixer.colorRgb;
	outChannel.muted = loaded.mixer.muted;
	outChannel.solo = loaded.mixer.solo;
	outChannel.soloSafe = loaded.mixer.soloSafe;
	outChannel.volume = loaded.mixer.volume;
	outChannel.pan = loaded.mixer.pan;
	outChannel.stereoWidth = loaded.mixer.stereoWidth;
	outChannel.panLaw = loaded.mixer.panLaw;
	if (outSends)
	{
		*outSends = loaded.mixer.sends;
	}
	if (outFxChain && loaded.mixer.hasFxChain)
	{
		applyFxChain(loaded, *outFxChain, outChannel.id, true);
	}
	return true;
}

} // namespace lmms::studio

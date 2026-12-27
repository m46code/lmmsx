/*
 * NoteTools.cpp - Pure C++17 Piano Roll helper engine implementation
 */

#include "NoteTools.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <random>
#include <set>

namespace lmms::studio
{

std::vector<int> NoteTools::scalePitchClasses(ScaleType scale)
{
	switch (scale)
	{
	case ScaleType::Major:           return {0, 2, 4, 5, 7, 9, 11};
	case ScaleType::Minor:           return {0, 2, 3, 5, 7, 8, 10};
	case ScaleType::HarmonicMinor:   return {0, 2, 3, 5, 7, 8, 11};
	case ScaleType::Dorian:          return {0, 2, 3, 5, 7, 9, 10};
	case ScaleType::Phrygian:        return {0, 1, 3, 5, 7, 8, 10};
	case ScaleType::Lydian:          return {0, 2, 4, 6, 7, 9, 11};
	case ScaleType::MinorPentatonic: return {0, 3, 5, 7, 10};
	case ScaleType::Blues:           return {0, 3, 5, 6, 7, 10};
	default:                         return {0, 2, 4, 5, 7, 9, 11};
	}
}

bool NoteTools::isKeyInScale(int midiKey, int rootPitchClass, ScaleType scale)
{
	const int root = ((rootPitchClass % 12) + 12) % 12;
	const int rel = (((midiKey % 12) + 12) % 12 - root + 12) % 12;
	const auto pcs = scalePitchClasses(scale);
	return std::find(pcs.begin(), pcs.end(), rel) != pcs.end();
}

std::vector<ToolNote> NoteTools::arpeggiate(const std::vector<ToolNote>& input, const ArpParams& params)
{
	if (input.empty()) { return {}; }
	const int stepTicks = std::max(1, params.stepTicks);
	const int octRange = std::clamp(params.octaveRange, 1, 4);
	const int repeats = std::clamp(params.repeats, 1, 4);
	const int noteLen = std::max(1, static_cast<int>(std::round(stepTicks * std::clamp(params.gate, 0.1, 1.0))));

	int minStart = input.front().startTick;
	int maxEnd = input.front().startTick + input.front().lengthTick;
	std::set<int> baseKeys;
	int avgVel = 0;
	for (const auto& n : input)
	{
		minStart = std::min(minStart, n.startTick);
		maxEnd = std::max(maxEnd, n.startTick + n.lengthTick);
		baseKeys.insert(n.key);
		avgVel += n.velocity;
	}
	avgVel = std::clamp(avgVel / static_cast<int>(input.size()), 1, 127);

	std::vector<int> pool;
	for (int oct = 0; oct < octRange; ++oct)
	{
		for (int k : baseKeys)
		{
			const int nk = k + oct * 12;
			if (nk >= 0 && nk <= 127) { pool.push_back(nk); }
		}
	}
	if (pool.empty()) { return {}; }

	std::vector<int> seq;
	switch (params.pattern)
	{
	case ArpPattern::Up:
		seq = pool;
		break;
	case ArpPattern::Down:
		seq.assign(pool.rbegin(), pool.rend());
		break;
	case ArpPattern::UpDown:
		seq = pool;
		for (int i = static_cast<int>(pool.size()) - 2; i > 0; --i)
		{
			seq.push_back(pool[static_cast<std::size_t>(i)]);
		}
		break;
	case ArpPattern::Alternate:
		{
			std::size_t lo = 0;
			std::size_t hi = pool.size() - 1;
			while (lo <= hi)
			{
				seq.push_back(pool[lo]);
				if (lo != hi) { seq.push_back(pool[hi]); }
				++lo;
				if (hi == 0) { break; }
				--hi;
			}
		}
		break;
	case ArpPattern::Random:
		{
			seq = pool;
			std::mt19937 rng(params.seed);
			std::shuffle(seq.begin(), seq.end(), rng);
		}
		break;
	}

	std::vector<ToolNote> out;
	int curTick = minStart;
	std::size_t idx = 0;
	while (curTick < maxEnd)
	{
		const int key = seq[idx % seq.size()];
		for (int r = 0; r < repeats && curTick < maxEnd; ++r)
		{
			ToolNote tn;
			tn.key = key;
			tn.startTick = curTick;
			tn.lengthTick = std::min(noteLen, std::max(1, maxEnd - curTick));
			tn.velocity = avgVel;
			out.push_back(tn);
			curTick += stepTicks;
		}
		++idx;
	}
	return out;
}

std::vector<ToolNote> NoteTools::strum(const std::vector<ToolNote>& input, const StrumParams& params)
{
	if (input.empty()) { return {}; }
	std::vector<ToolNote> out = input;

	// Group notes sharing the same startTick
	std::map<int, std::vector<std::size_t>> groups;
	for (std::size_t i = 0; i < out.size(); ++i)
	{
		groups[out[i].startTick].push_back(i);
	}

	for (auto& kv : groups)
	{
		auto& idxs = kv.second;
		if (idxs.size() < 2) { continue; }
		std::sort(idxs.begin(), idxs.end(), [&](std::size_t a, std::size_t b) {
			return params.timeOffsetTicks >= 0 ? (out[a].key < out[b].key) : (out[a].key > out[b].key);
		});
		const int step = std::abs(params.timeOffsetTicks);
		for (std::size_t k = 0; k < idxs.size(); ++k)
		{
			ToolNote& n = out[idxs[k]];
			const int shift = static_cast<int>(k) * step;
			const int origEnd = n.startTick + n.lengthTick;
			n.startTick += shift;
			if (params.preserveEnd)
			{
				n.lengthTick = std::max(1, origEnd - n.startTick);
			}
			const double t = (idxs.size() > 1) ? static_cast<double>(k) / static_cast<double>(idxs.size() - 1) : 0.0;
			n.velocity = std::clamp(n.velocity + static_cast<int>(std::round(params.velocityRamp * 30.0 * t)), 1, 127);
		}
	}
	return out;
}

std::vector<ToolNote> NoteTools::quantize(const std::vector<ToolNote>& input, const QuantizeParams& params)
{
	const int grid = std::max(1, params.gridTicks);
	const double s = std::clamp(params.strength, 0.0, 1.0);
	std::vector<ToolNote> out = input;
	for (auto& n : out)
	{
		const int snappedStart = static_cast<int>(std::round(static_cast<double>(n.startTick) / grid)) * grid;
		n.startTick = std::max(0, static_cast<int>(std::round(n.startTick + (snappedStart - n.startTick) * s)));
		if (params.quantizeLength)
		{
			const int snappedLen = std::max(grid, static_cast<int>(std::round(static_cast<double>(n.lengthTick) / grid)) * grid);
			n.lengthTick = std::max(1, static_cast<int>(std::round(n.lengthTick + (snappedLen - n.lengthTick) * s)));
		}
	}
	return out;
}

std::vector<ToolNote> NoteTools::humanize(const std::vector<ToolNote>& input, const HumanizeParams& params)
{
	std::mt19937 rng(params.seed);
	std::uniform_int_distribution<int> tDist(-std::abs(params.maxTimeJitterTicks), std::abs(params.maxTimeJitterTicks));
	std::uniform_int_distribution<int> vDist(-std::abs(params.maxVelocityJitter), std::abs(params.maxVelocityJitter));
	std::uniform_int_distribution<int> pDist(-std::abs(params.maxPanJitter), std::abs(params.maxPanJitter));

	std::vector<ToolNote> out = input;
	for (auto& n : out)
	{
		n.startTick = std::max(0, n.startTick + tDist(rng));
		n.velocity = std::clamp(n.velocity + vDist(rng), 1, 127);
		n.pan = std::clamp(n.pan + pDist(rng), -100, 100);
	}
	return out;
}

std::vector<ToolNote> NoteTools::flipHorizontal(const std::vector<ToolNote>& input)
{
	if (input.empty()) { return {}; }
	int minStart = input.front().startTick;
	int maxEnd = input.front().startTick + input.front().lengthTick;
	for (const auto& n : input)
	{
		minStart = std::min(minStart, n.startTick);
		maxEnd = std::max(maxEnd, n.startTick + n.lengthTick);
	}
	std::vector<ToolNote> out = input;
	for (auto& n : out)
	{
		const int origEnd = n.startTick + n.lengthTick;
		n.startTick = minStart + (maxEnd - origEnd);
	}
	return out;
}

std::vector<ToolNote> NoteTools::flipVertical(const std::vector<ToolNote>& input)
{
	if (input.empty()) { return {}; }
	int minKey = input.front().key;
	int maxKey = input.front().key;
	for (const auto& n : input)
	{
		minKey = std::min(minKey, n.key);
		maxKey = std::max(maxKey, n.key);
	}
	std::vector<ToolNote> out = input;
	for (auto& n : out)
	{
		n.key = std::clamp(minKey + (maxKey - n.key), 0, 127);
	}
	return out;
}

std::vector<ToolNote> NoteTools::chop(const std::vector<ToolNote>& input, int sliceTicks)
{
	const int slice = std::max(1, sliceTicks);
	std::vector<ToolNote> out;
	for (const auto& n : input)
	{
		int pos = n.startTick;
		const int end = n.startTick + n.lengthTick;
		while (pos < end)
		{
			ToolNote piece = n;
			piece.startTick = pos;
			piece.lengthTick = std::min(slice, end - pos);
			out.push_back(piece);
			pos += slice;
		}
	}
	return out;
}

} // namespace lmms::studio

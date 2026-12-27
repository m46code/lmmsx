/*
 * HybridAutomation.cpp - Clean-room C++17 Hybrid Automation Engine
 *
 * Pure ASCII string literals for Windows 10 MSVC without /utf-8.
 */

#include "HybridAutomation.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace lmms::studio
{

namespace
{

constexpr double kPi = 3.14159265358979323846;

double clampD(double v, double lo, double hi)
{
	return std::max(lo, std::min(hi, v));
}

double applyTension(double t, double tension)
{
	const double k = clampD(tension, -1.0, 1.0);
	const double expVal = std::pow(4.0, -k); // k=0 -> 1, k>0 -> faster ease, k<0 -> slower ease
	return std::pow(clampD(t, 0.0, 1.0), expVal);
}

std::vector<std::string> splitChar(const std::string& s, char delim)
{
	std::vector<std::string> out;
	std::string cur;
	for (char c : s)
	{
		if (c == delim)
		{
			out.push_back(cur);
			cur.clear();
		}
		else
		{
			cur.push_back(c);
		}
	}
	out.push_back(cur);
	return out;
}

} // namespace

void HybridAutomationEngine::sortPoints(std::vector<AutomationPoint>& pts)
{
	std::sort(pts.begin(), pts.end(),
		[](const AutomationPoint& a, const AutomationPoint& b) {
			if (std::abs(a.timeBars - b.timeBars) > 1e-9)
			{
				return a.timeBars < b.timeBars;
			}
			return a.id < b.id;
		});
}

double HybridAutomationEngine::evaluateSegment(double tNorm, double v0, double v1, double tension, AutomationCurveMode mode)
{
	const double t = clampD(tNorm, 0.0, 1.0);
	switch (mode)
	{
	case AutomationCurveMode::Hold:
		return (t >= 1.0) ? v1 : v0;

	case AutomationCurveMode::SingleCurve:
	{
		const double shaped = applyTension(t, tension);
		return v0 + (v1 - v0) * shaped;
	}

	case AutomationCurveMode::DoubleCurve:
	{
		double shaped = 0.0;
		if (t < 0.5)
		{
			shaped = 0.5 * applyTension(t * 2.0, tension);
		}
		else
		{
			shaped = 0.5 + 0.5 * (1.0 - applyTension((1.0 - t) * 2.0, tension));
		}
		return v0 + (v1 - v0) * shaped;
	}

	case AutomationCurveMode::Stairs:
	{
		const double steps = 4.0 + std::round(std::abs(tension) * 4.0);
		const double q = std::floor(t * steps) / steps;
		return v0 + (v1 - v0) * q;
	}

	case AutomationCurveMode::SmoothStairs:
	{
		const double steps = 4.0 + std::round(std::abs(tension) * 4.0);
		const double u = t * steps;
		const double idx = std::floor(u);
		const double frac = u - idx;
		const double s = frac * frac * (3.0 - 2.0 * frac);
		return v0 + (v1 - v0) * clampD((idx + s) / steps, 0.0, 1.0);
	}

	case AutomationCurveMode::Pulse:
	{
		const double duty = clampD(0.5 + tension * 0.4, 0.1, 0.9);
		return (t < duty) ? v0 : v1;
	}

	case AutomationCurveMode::Wave:
	{
		const double cycles = 2.0 + std::round((tension + 1.0) * 2.0);
		const double wave = 0.5 - 0.5 * std::cos(2.0 * kPi * cycles * t);
		return v0 + (v1 - v0) * wave;
	}

	case AutomationCurveMode::HalfSine:
	{
		const double s = std::sin(0.5 * kPi * applyTension(t, tension));
		return v0 + (v1 - v0) * s;
	}
	}
	return v0 + (v1 - v0) * t;
}

double HybridAutomationEngine::evaluatePoints(const std::vector<AutomationPoint>& points, double timeBars)
{
	if (points.empty()) { return 0.0; }
	if (timeBars <= points.front().timeBars) { return clampD(points.front().value, 0.0, 1.0); }
	if (timeBars >= points.back().timeBars) { return clampD(points.back().value, 0.0, 1.0); }

	for (std::size_t i = 0; i + 1 < points.size(); ++i)
	{
		const auto& a = points[i];
		const auto& b = points[i + 1];
		if (timeBars >= a.timeBars && timeBars <= b.timeBars)
		{
			const double span = b.timeBars - a.timeBars;
			if (span < 1e-9) { return clampD(b.value, 0.0, 1.0); }
			const double t = (timeBars - a.timeBars) / span;
			return clampD(evaluateSegment(t, a.value, b.value, a.tension, a.mode), 0.0, 1.0);
		}
	}
	return clampD(points.back().value, 0.0, 1.0);
}

const char* HybridAutomationEngine::curveModeName(AutomationCurveMode mode)
{
	switch (mode)
	{
	case AutomationCurveMode::SingleCurve: return "Single Curve";
	case AutomationCurveMode::DoubleCurve: return "Double Curve";
	case AutomationCurveMode::Hold: return "Hold";
	case AutomationCurveMode::Stairs: return "Stairs";
	case AutomationCurveMode::SmoothStairs: return "Smooth Stairs";
	case AutomationCurveMode::Pulse: return "Pulse";
	case AutomationCurveMode::Wave: return "Wave";
	case AutomationCurveMode::HalfSine: return "Half Sine";
	}
	return "Single Curve";
}

const char* HybridAutomationEngine::targetScopeName(AutomationTargetScope scope)
{
	switch (scope)
	{
	case AutomationTargetScope::Master: return "Master";
	case AutomationTargetScope::Sampler: return "Sampler";
	case AutomationTargetScope::Instrument: return "Instrument";
	case AutomationTargetScope::PluginFX: return "PluginFX";
	case AutomationTargetScope::Macro: return "Macro";
	}
	return "PluginFX";
}

void HybridAutomationEngine::recordTouchedParameter(const AutomationTarget& target)
{
	auto it = std::find(m_recentlyTouched.begin(), m_recentlyTouched.end(), target);
	if (it != m_recentlyTouched.end())
	{
		m_recentlyTouched.erase(it);
	}
	m_recentlyTouched.insert(m_recentlyTouched.begin(), target);
	if (m_recentlyTouched.size() > 16)
	{
		m_recentlyTouched.resize(16);
	}
}

std::uint32_t HybridAutomationEngine::createInlineLane(std::uint32_t trackId, const AutomationTarget& target)
{
	InlineAutomationLane lane;
	lane.laneId = m_nextLaneId++;
	lane.trackId = trackId;
	lane.target = target;
	lane.visible = true;
	lane.expanded = true;
	lane.overrideState = AutomationOverrideState::Clean;
	lane.paramId = makeParamId(target);
	lane.laneName = lane.paramId;
	recordTouchedParameter(target);
	m_lanes.push_back(std::move(lane));
	return m_lanes.back().laneId;
}

InlineAutomationLane* HybridAutomationEngine::findInlineLane(std::uint32_t laneId)
{
	for (auto& l : m_lanes)
	{
		if (l.laneId == laneId) { return &l; }
	}
	return nullptr;
}

const InlineAutomationLane* HybridAutomationEngine::findInlineLane(std::uint32_t laneId) const
{
	for (const auto& l : m_lanes)
	{
		if (l.laneId == laneId) { return &l; }
	}
	return nullptr;
}

std::vector<std::uint32_t> HybridAutomationEngine::lanesForTrack(std::uint32_t trackId) const
{
	std::vector<std::uint32_t> out;
	for (const auto& l : m_lanes)
	{
		if (l.trackId == trackId) { out.push_back(l.laneId); }
	}
	return out;
}

bool HybridAutomationEngine::setLaneVisible(std::uint32_t laneId, bool visible)
{
	auto* l = findInlineLane(laneId);
	if (!l) { return false; }
	l->visible = visible;
	return true;
}

bool HybridAutomationEngine::setLaneExpanded(std::uint32_t laneId, bool expanded)
{
	auto* l = findInlineLane(laneId);
	if (!l) { return false; }
	l->expanded = expanded;
	return true;
}

bool HybridAutomationEngine::setLaneOverrideState(std::uint32_t laneId, AutomationOverrideState state)
{
	auto* l = findInlineLane(laneId);
	if (!l) { return false; }
	l->overrideState = state;
	return true;
}

bool HybridAutomationEngine::reEnableAutomation(std::uint32_t laneId)
{
	auto* l = findInlineLane(laneId);
	if (!l) { return false; }
	l->overrideState = l->points.empty() ? AutomationOverrideState::Clean : AutomationOverrideState::Active;
	return true;
}

std::uint32_t HybridAutomationEngine::addLanePoint(std::uint32_t laneId, double timeBars, double value,
	AutomationCurveMode mode, double tension)
{
	auto* l = findInlineLane(laneId);
	if (!l) { return 0; }
	AutomationPoint pt;
	pt.id = m_nextPointId++;
	pt.timeBars = std::max(0.0, timeBars);
	pt.value = clampD(value, 0.0, 1.0);
	pt.mode = mode;
	pt.tension = clampD(tension, -1.0, 1.0);
	l->points.push_back(pt);
	sortPoints(l->points);
	l->overrideState = AutomationOverrideState::Active;
	return pt.id;
}

bool HybridAutomationEngine::moveLanePoint(std::uint32_t laneId, std::uint32_t pointId, double newTimeBars, double newValue)
{
	auto* l = findInlineLane(laneId);
	if (!l) { return false; }
	for (auto& pt : l->points)
	{
		if (pt.id == pointId)
		{
			pt.timeBars = std::max(0.0, newTimeBars);
			pt.value = clampD(newValue, 0.0, 1.0);
			sortPoints(l->points);
			return true;
		}
	}
	return false;
}

bool HybridAutomationEngine::deleteLanePoint(std::uint32_t laneId, std::uint32_t pointId)
{
	auto* l = findInlineLane(laneId);
	if (!l) { return false; }
	auto it = std::find_if(l->points.begin(), l->points.end(),
		[pointId](const AutomationPoint& p) { return p.id == pointId; });
	if (it == l->points.end()) { return false; }
	l->points.erase(it);
	if (l->points.empty()) { l->overrideState = AutomationOverrideState::Clean; }
	return true;
}

bool HybridAutomationEngine::setLaneSegmentTension(std::uint32_t laneId, std::uint32_t pointId, double tension)
{
	auto* l = findInlineLane(laneId);
	if (!l) { return false; }
	for (auto& pt : l->points)
	{
		if (pt.id == pointId)
		{
			pt.tension = clampD(tension, -1.0, 1.0);
			return true;
		}
	}
	return false;
}

bool HybridAutomationEngine::setLaneSegmentMode(std::uint32_t laneId, std::uint32_t pointId, AutomationCurveMode mode)
{
	auto* l = findInlineLane(laneId);
	if (!l) { return false; }
	for (auto& pt : l->points)
	{
		if (pt.id == pointId)
		{
			pt.mode = mode;
			return true;
		}
	}
	return false;
}

double HybridAutomationEngine::evaluateInlineLane(std::uint32_t laneId, double timeBars) const
{
	const auto* l = findInlineLane(laneId);
	if (!l || l->points.empty()) { return 0.0; }
	return evaluatePoints(l->points, timeBars);
}

std::size_t HybridAutomationEngine::moveInlinePointsWithClip(std::uint32_t trackId, double clipStartBar, double clipEndBar, double deltaBars)
{
	if (!m_lockEnvelopesToClips) { return 0; }
	std::size_t moved = 0;
	for (auto& l : m_lanes)
	{
		if (l.trackId != trackId) { continue; }
		for (auto& pt : l.points)
		{
			if (pt.timeBars >= clipStartBar && pt.timeBars <= clipEndBar)
			{
				pt.timeBars = std::max(0.0, pt.timeBars + deltaBars);
				++moved;
			}
		}
		sortPoints(l.points);
	}
	return moved;
}

std::uint32_t HybridAutomationEngine::createAutomationClip(PatternManager* pm, const std::string& name,
	const AutomationTarget& initialTarget, double lengthBars, std::uint32_t colorRgb)
{
	AutomationClipData cd;
	cd.clipObjectId = m_nextClipId++;
	cd.name = name.empty() ? (initialTarget.targetName + " - " + initialTarget.paramName) : name;
	cd.lengthBars = std::max(0.25, lengthBars);
	cd.minRange = 0.0;
	cd.maxRange = 1.0;
	cd.linkedTargets.push_back(initialTarget);
	if (pm)
	{
		cd.patternId = pm->createPatternWithCategory(cd.name, PatternCategory::Automation, 16, colorRgb);
	}
	recordTouchedParameter(initialTarget);
	m_clips.push_back(std::move(cd));
	return m_clips.back().clipObjectId;
}

AutomationClipData* HybridAutomationEngine::findAutomationClip(std::uint32_t clipObjectId)
{
	for (auto& c : m_clips)
	{
		if (c.clipObjectId == clipObjectId) { return &c; }
	}
	return nullptr;
}

const AutomationClipData* HybridAutomationEngine::findAutomationClip(std::uint32_t clipObjectId) const
{
	for (const auto& c : m_clips)
	{
		if (c.clipObjectId == clipObjectId) { return &c; }
	}
	return nullptr;
}

bool HybridAutomationEngine::setClipMinMax(std::uint32_t clipObjectId, double minRange, double maxRange)
{
	auto* c = findAutomationClip(clipObjectId);
	if (!c) { return false; }
	c->minRange = clampD(minRange, 0.0, 1.0);
	c->maxRange = clampD(maxRange, 0.0, 1.0);
	return true;
}

bool HybridAutomationEngine::linkClipToTarget(std::uint32_t clipObjectId, const AutomationTarget& target)
{
	auto* c = findAutomationClip(clipObjectId);
	if (!c) { return false; }
	if (std::find(c->linkedTargets.begin(), c->linkedTargets.end(), target) == c->linkedTargets.end())
	{
		c->linkedTargets.push_back(target);
	}
	recordTouchedParameter(target);
	return true;
}

std::uint32_t HybridAutomationEngine::cloneAutomationClip(std::uint32_t clipObjectId, PatternManager* pm, const std::string& newName)
{
	const auto* src = findAutomationClip(clipObjectId);
	if (!src) { return 0; }
	AutomationClipData copy = *src;
	copy.clipObjectId = m_nextClipId++;
	copy.name = newName.empty() ? (src->name + " (Unique)") : newName;
	if (pm && src->patternId != 0)
	{
		copy.patternId = pm->clonePattern(src->patternId, copy.name);
	}
	for (auto& pt : copy.points)
	{
		pt.id = m_nextPointId++;
	}
	m_clips.push_back(std::move(copy));
	return m_clips.back().clipObjectId;
}

std::uint32_t HybridAutomationEngine::addClipPoint(std::uint32_t clipObjectId, double relTimeBars, double value,
	AutomationCurveMode mode, double tension)
{
	auto* c = findAutomationClip(clipObjectId);
	if (!c) { return 0; }
	AutomationPoint pt;
	pt.id = m_nextPointId++;
	pt.timeBars = clampD(relTimeBars, 0.0, c->lengthBars);
	pt.value = clampD(value, 0.0, 1.0);
	pt.mode = mode;
	pt.tension = clampD(tension, -1.0, 1.0);
	c->points.push_back(pt);
	sortPoints(c->points);
	return pt.id;
}

bool HybridAutomationEngine::setClipPointModeAndTension(std::uint32_t clipObjectId, std::uint32_t pointId,
	AutomationCurveMode mode, double tension)
{
	auto* c = findAutomationClip(clipObjectId);
	if (!c) { return false; }
	for (auto& pt : c->points)
	{
		if (pt.id == pointId)
		{
			pt.mode = mode;
			pt.tension = clampD(tension, -1.0, 1.0);
			return true;
		}
	}
	return false;
}

double HybridAutomationEngine::evaluateAutomationClip(std::uint32_t clipObjectId, double relTimeBars) const
{
	const auto* c = findAutomationClip(clipObjectId);
	if (!c || c->points.empty()) { return 0.0; }
	const double norm = evaluatePoints(c->points, clampD(relTimeBars, 0.0, c->lengthBars));
	return c->minRange + norm * (c->maxRange - c->minRange);
}

std::string HybridAutomationEngine::serialize() const
{
	std::ostringstream oss;
	oss << std::fixed << std::setprecision(5);
	oss << "HAV1|" << m_nextLaneId << "|" << m_nextClipId << "|" << m_nextPointId
	    << "|" << (m_lockEnvelopesToClips ? 1 : 0) << "\n";
	for (const auto& l : m_lanes)
	{
		oss << "L|" << l.laneId << "|" << l.trackId << "|" << static_cast<int>(l.target.scope)
		    << "|" << l.target.targetName << "|" << l.target.paramName
		    << "|" << (l.visible ? 1 : 0) << "|" << (l.expanded ? 1 : 0)
		    << "|" << static_cast<int>(l.overrideState) << "\n";
		for (const auto& pt : l.points)
		{
			oss << "LP|" << l.laneId << "|" << pt.id << "|" << pt.timeBars << "|" << pt.value
			    << "|" << pt.tension << "|" << static_cast<int>(pt.mode) << "\n";
		}
	}
	for (const auto& c : m_clips)
	{
		oss << "A|" << c.clipObjectId << "|" << c.patternId << "|" << c.name
		    << "|" << c.lengthBars << "|" << c.minRange << "|" << c.maxRange << "\n";
		for (const auto& t : c.linkedTargets)
		{
			oss << "AT|" << c.clipObjectId << "|" << static_cast<int>(t.scope)
			    << "|" << t.targetName << "|" << t.paramName << "\n";
		}
		for (const auto& pt : c.points)
		{
			oss << "AP|" << c.clipObjectId << "|" << pt.id << "|" << pt.timeBars << "|" << pt.value
			    << "|" << pt.tension << "|" << static_cast<int>(pt.mode) << "\n";
		}
	}
	return oss.str();
}

bool HybridAutomationEngine::deserialize(const std::string& text)
{
	std::istringstream iss(text);
	std::string line;
	if (!std::getline(iss, line)) { return false; }
	const auto hdr = splitChar(line, '|');
	if (hdr.size() < 5 || hdr[0] != "HAV1") { return false; }

	m_lanes.clear();
	m_clips.clear();
	m_nextLaneId = static_cast<std::uint32_t>(std::stoul(hdr[1]));
	m_nextClipId = static_cast<std::uint32_t>(std::stoul(hdr[2]));
	m_nextPointId = static_cast<std::uint32_t>(std::stoul(hdr[3]));
	m_lockEnvelopesToClips = (std::stoi(hdr[4]) != 0);

	while (std::getline(iss, line))
	{
		if (line.empty()) { continue; }
		const auto t = splitChar(line, '|');
		if (t[0] == "L" && t.size() >= 9)
		{
			InlineAutomationLane l;
			l.laneId = static_cast<std::uint32_t>(std::stoul(t[1]));
			l.trackId = static_cast<std::uint32_t>(std::stoul(t[2]));
			l.target.scope = static_cast<AutomationTargetScope>(std::stoi(t[3]));
			l.target.targetName = t[4];
			l.target.paramName = t[5];
			l.visible = (std::stoi(t[6]) != 0);
			l.expanded = (std::stoi(t[7]) != 0);
			l.overrideState = static_cast<AutomationOverrideState>(std::stoi(t[8]));
			m_lanes.push_back(std::move(l));
		}
		else if (t[0] == "LP" && t.size() >= 7)
		{
			if (auto* l = findInlineLane(static_cast<std::uint32_t>(std::stoul(t[1]))))
			{
				AutomationPoint pt;
				pt.id = static_cast<std::uint32_t>(std::stoul(t[2]));
				pt.timeBars = std::stod(t[3]);
				pt.value = std::stod(t[4]);
				pt.tension = std::stod(t[5]);
				pt.mode = static_cast<AutomationCurveMode>(std::stoi(t[6]));
				l->points.push_back(pt);
			}
		}
		else if (t[0] == "A" && t.size() >= 7)
		{
			AutomationClipData c;
			c.clipObjectId = static_cast<std::uint32_t>(std::stoul(t[1]));
			c.patternId = static_cast<std::uint32_t>(std::stoul(t[2]));
			c.name = t[3];
			c.lengthBars = std::stod(t[4]);
			c.minRange = std::stod(t[5]);
			c.maxRange = std::stod(t[6]);
			m_clips.push_back(std::move(c));
		}
		else if (t[0] == "AT" && t.size() >= 5)
		{
			if (auto* c = findAutomationClip(static_cast<std::uint32_t>(std::stoul(t[1]))))
			{
				AutomationTarget tgt;
				tgt.scope = static_cast<AutomationTargetScope>(std::stoi(t[2]));
				tgt.targetName = t[3];
				tgt.paramName = t[4];
				c->linkedTargets.push_back(std::move(tgt));
			}
		}
		else if (t[0] == "AP" && t.size() >= 7)
		{
			if (auto* c = findAutomationClip(static_cast<std::uint32_t>(std::stoul(t[1]))))
			{
				AutomationPoint pt;
				pt.id = static_cast<std::uint32_t>(std::stoul(t[2]));
				pt.timeBars = std::stod(t[3]);
				pt.value = std::stod(t[4]);
				pt.tension = std::stod(t[5]);
				pt.mode = static_cast<AutomationCurveMode>(std::stoi(t[6]));
				c->points.push_back(pt);
			}
		}
	}
	return true;
}


const char* HybridAutomationEngine::mergeModeName(AutomationMergeMode mode)
{
	switch (mode)
	{
	case AutomationMergeMode::ReplaceLatest: return "ReplaceLatest";
	case AutomationMergeMode::Average: return "Average";
	case AutomationMergeMode::SumClamp: return "SumClamp";
	case AutomationMergeMode::Max: return "Max";
	case AutomationMergeMode::Min: return "Min";
	}
	return "ReplaceLatest";
}

std::string HybridAutomationEngine::makeParamId(const AutomationTarget& target)
{
	if (target.targetName.empty()) { return target.paramName; }
	if (target.paramName.empty()) { return target.targetName; }
	return target.targetName + ":" + target.paramName;
}

HybridAutomationEngine::EngineSnapshot HybridAutomationEngine::captureSnapshot() const
{
	EngineSnapshot snap;
	snap.nextLaneId = m_nextLaneId;
	snap.nextClipId = m_nextClipId;
	snap.nextPointId = m_nextPointId;
	snap.lanes = m_lanes;
	snap.clips = m_clips;
	return snap;
}

void HybridAutomationEngine::restoreSnapshot(const EngineSnapshot& snap)
{
	m_nextLaneId = snap.nextLaneId;
	m_nextClipId = snap.nextClipId;
	m_nextPointId = snap.nextPointId;
	m_lanes = snap.lanes;
	m_clips = snap.clips;
}

void HybridAutomationEngine::pushUndoSnapshot()
{
	m_undoStack.push_back(captureSnapshot());
	if (m_undoStack.size() > 64)
	{
		m_undoStack.erase(m_undoStack.begin());
	}
	m_redoStack.clear();
}

bool HybridAutomationEngine::undo()
{
	if (m_undoStack.empty()) { return false; }
	m_redoStack.push_back(captureSnapshot());
	restoreSnapshot(m_undoStack.back());
	m_undoStack.pop_back();
	return true;
}

bool HybridAutomationEngine::redo()
{
	if (m_redoStack.empty()) { return false; }
	m_undoStack.push_back(captureSnapshot());
	restoreSnapshot(m_redoStack.back());
	m_redoStack.pop_back();
	return true;
}

void HybridAutomationEngine::clearHistory()
{
	m_undoStack.clear();
	m_redoStack.clear();
}

std::uint32_t HybridAutomationEngine::mergeInlineLanes(
	const std::vector<std::uint32_t>& laneIds,
	AutomationMergeMode mode,
	std::string* outError)
{
	if (laneIds.size() < 2)
	{
		if (outError) { *outError = "Select at least 2 lanes to merge."; }
		return 0;
	}

	std::vector<const InlineAutomationLane*> sources;
	sources.reserve(laneIds.size());
	for (std::uint32_t id : laneIds)
	{
		const auto* l = findInlineLane(id);
		if (!l)
		{
			if (outError) { *outError = "One or more selected lanes do not exist."; }
			return 0;
		}
		sources.push_back(l);
	}

	const std::string refParam = sources[0]->paramId.empty()
		? makeParamId(sources[0]->target)
		: sources[0]->paramId;
	for (std::size_t i = 1; i < sources.size(); ++i)
	{
		const std::string p = sources[i]->paramId.empty()
			? makeParamId(sources[i]->target)
			: sources[i]->paramId;
		if (p != refParam)
		{
			if (outError) { *outError = "Cannot merge lanes targeting different parameters."; }
			return 0;
		}
	}

	pushUndoSnapshot();

	// Gather unique sorted timestamps across all lanes
	constexpr double kTimeEps = 1e-6;
	std::vector<double> times;
	for (const auto* s : sources)
	{
		for (const auto& pt : s->points)
		{
			times.push_back(pt.timeBars);
		}
	}
	std::sort(times.begin(), times.end());
	std::vector<double> uniqueTimes;
	for (double t : times)
	{
		if (uniqueTimes.empty() || std::abs(t - uniqueTimes.back()) > kTimeEps)
		{
			uniqueTimes.push_back(t);
		}
	}

	// Build merged breakpoints smartly:
	// - If only one lane covers t, take its exact value.
	// - If multiple lanes overlap at t, resolve using AutomationMergeMode.
	std::vector<AutomationPoint> mergedPts;
	mergedPts.reserve(uniqueTimes.size());
	for (double t : uniqueTimes)
	{
		std::vector<double> vals;
		AutomationCurveMode segMode = AutomationCurveMode::SingleCurve;
		double segTension = 0.0;
		bool hasExact = false;

		for (const auto* s : sources)
		{
			if (s->points.empty()) { continue; }
			const double tMin = s->points.front().timeBars - kTimeEps;
			const double tMax = s->points.back().timeBars + kTimeEps;
			if (t < tMin || t > tMax) { continue; }

			bool matched = false;
			for (const auto& pt : s->points)
			{
				if (std::abs(pt.timeBars - t) <= kTimeEps)
				{
					vals.push_back(pt.value);
					segMode = pt.mode;
					segTension = pt.tension;
					matched = true;
					hasExact = true;
					break;
				}
			}
			if (!matched)
			{
				vals.push_back(evaluatePoints(s->points, t));
			}
		}

		if (vals.empty()) { continue; }
		double outVal = vals.back();
		if (vals.size() > 1)
		{
			switch (mode)
			{
			case AutomationMergeMode::ReplaceLatest:
				outVal = vals.back();
				break;
			case AutomationMergeMode::Average:
			{
				double sum = 0.0;
				for (double v : vals) { sum += v; }
				outVal = sum / static_cast<double>(vals.size());
				break;
			}
			case AutomationMergeMode::SumClamp:
			{
				double sum = 0.0;
				for (double v : vals) { sum += v; }
				outVal = clampD(sum, 0.0, 1.0);
				break;
			}
			case AutomationMergeMode::Max:
			{
				outVal = vals[0];
				for (double v : vals) { if (v > outVal) { outVal = v; } }
				break;
			}
			case AutomationMergeMode::Min:
			{
				outVal = vals[0];
				for (double v : vals) { if (v < outVal) { outVal = v; } }
				break;
			}
			}
		}
		(void)hasExact;
		AutomationPoint mp;
		mp.id = m_nextPointId++;
		mp.timeBars = t;
		mp.value = clampD(outVal, 0.0, 1.0);
		mp.mode = segMode;
		mp.tension = segTension;
		mergedPts.push_back(mp);
	}

	const std::uint32_t keepId = laneIds[0];
	InlineAutomationLane* dst = findInlineLane(keepId);
	if (!dst) { return 0; }
	dst->points = std::move(mergedPts);
	dst->overrideState = dst->points.empty()
		? AutomationOverrideState::Clean
		: AutomationOverrideState::Active;
	sortPoints(dst->points);

	// Remove the other merged lanes
	m_lanes.erase(std::remove_if(m_lanes.begin(), m_lanes.end(),
		[&laneIds, keepId](const InlineAutomationLane& l) {
			if (l.laneId == keepId) { return false; }
			return std::find(laneIds.begin(), laneIds.end(), l.laneId) != laneIds.end();
		}),
		m_lanes.end());

	return keepId;
}

bool HybridAutomationEngine::splitInlineLaneAtPlayhead(
	std::uint32_t laneId,
	double playheadBars,
	std::uint32_t* outRightLaneId)
{
	auto* src = findInlineLane(laneId);
	if (!src || src->points.empty()) { return false; }

	constexpr double kEps = 1e-6;
	const double valAtSplit = evaluatePoints(src->points, playheadBars);
	const double tFirst = src->points.front().timeBars;
	const double tLast = src->points.back().timeBars;
	if (playheadBars <= tFirst + kEps || playheadBars >= tLast - kEps)
	{
		return false;
	}

	pushUndoSnapshot();
	src = findInlineLane(laneId);
	if (!src) { return false; }

	std::vector<AutomationPoint> leftPts;
	std::vector<AutomationPoint> rightPts;
	bool exactLeft = false;
	bool exactRight = false;

	for (const auto& pt : src->points)
	{
		if (pt.timeBars < playheadBars - kEps)
		{
			leftPts.push_back(pt);
		}
		else if (pt.timeBars > playheadBars + kEps)
		{
			rightPts.push_back(pt);
		}
		else
		{
			leftPts.push_back(pt);
			exactLeft = true;
			AutomationPoint copy = pt;
			copy.id = m_nextPointId++;
			rightPts.push_back(copy);
			exactRight = true;
		}
	}

	if (!exactLeft)
	{
		AutomationPoint bp;
		bp.id = m_nextPointId++;
		bp.timeBars = playheadBars;
		bp.value = clampD(valAtSplit, 0.0, 1.0);
		leftPts.push_back(bp);
	}
	if (!exactRight)
	{
		AutomationPoint bp;
		bp.id = m_nextPointId++;
		bp.timeBars = playheadBars;
		bp.value = clampD(valAtSplit, 0.0, 1.0);
		rightPts.insert(rightPts.begin(), bp);
	}

	InlineAutomationLane rightLane;
	rightLane.laneId = m_nextLaneId++;
	rightLane.trackId = src->trackId;
	rightLane.target = src->target;
	rightLane.paramId = src->paramId;
	rightLane.laneName = (src->laneName.empty() ? makeParamId(src->target) : src->laneName) + " (R)";
	rightLane.colorRgb = src->colorRgb;
	rightLane.visible = src->visible;
	rightLane.expanded = src->expanded;
	rightLane.drawStepMode = src->drawStepMode;
	rightLane.muted = src->muted;
	rightLane.overrideState = AutomationOverrideState::Active;
	rightLane.points = std::move(rightPts);
	sortPoints(rightLane.points);

	src->points = std::move(leftPts);
	sortPoints(src->points);

	const std::uint32_t rightId = rightLane.laneId;
	m_lanes.push_back(std::move(rightLane));
	if (outRightLaneId) { *outRightLaneId = rightId; }
	return true;
}

std::size_t HybridAutomationEngine::thinInlineLane(std::uint32_t laneId, double tolerance)
{
	auto* l = findInlineLane(laneId);
	if (!l || l->points.size() < 3) { return 0; }

	pushUndoSnapshot();
	l = findInlineLane(laneId);
	if (!l) { return 0; }

	const double tol = std::max(0.0, tolerance);
	std::vector<AutomationPoint> kept;
	kept.push_back(l->points.front());
	std::size_t removed = 0;

	for (std::size_t i = 1; i + 1 < l->points.size(); ++i)
	{
		const auto& prev = kept.back();
		const auto& cur = l->points[i];
		const auto& next = l->points[i + 1];
		const double span = next.timeBars - prev.timeBars;
		if (span <= 1e-9)
		{
			++removed;
			continue;
		}
		const double t = (cur.timeBars - prev.timeBars) / span;
		const double interp = prev.value + t * (next.value - prev.value);
		if (std::abs(cur.value - interp) <= tol)
		{
			++removed;
		}
		else
		{
			kept.push_back(cur);
		}
	}
	kept.push_back(l->points.back());
	l->points = std::move(kept);
	return removed;
}

std::size_t HybridAutomationEngine::quantizeInlineLane(std::uint32_t laneId, double gridStepBars)
{
	auto* l = findInlineLane(laneId);
	if (!l || l->points.empty() || gridStepBars <= 1e-6) { return 0; }

	pushUndoSnapshot();
	l = findInlineLane(laneId);
	if (!l) { return 0; }

	std::size_t changed = 0;
	for (auto& pt : l->points)
	{
		const double snapped = std::max(0.0, std::round(pt.timeBars / gridStepBars) * gridStepBars);
		if (std::abs(snapped - pt.timeBars) > 1e-9)
		{
			pt.timeBars = snapped;
			++changed;
		}
	}
	sortPoints(l->points);
	return changed;
}

bool HybridAutomationEngine::invertInlineLane(std::uint32_t laneId)
{
	auto* l = findInlineLane(laneId);
	if (!l || l->points.empty()) { return false; }

	pushUndoSnapshot();
	l = findInlineLane(laneId);
	if (!l) { return false; }
	for (auto& pt : l->points)
	{
		pt.value = clampD(1.0 - pt.value, 0.0, 1.0);
		pt.tension = -pt.tension;
	}
	return true;
}

bool HybridAutomationEngine::reverseInlineLane(std::uint32_t laneId)
{
	auto* l = findInlineLane(laneId);
	if (!l || l->points.size() < 2) { return false; }

	pushUndoSnapshot();
	l = findInlineLane(laneId);
	if (!l) { return false; }
	const double tMin = l->points.front().timeBars;
	const double tMax = l->points.back().timeBars;
	for (auto& pt : l->points)
	{
		pt.timeBars = tMin + (tMax - pt.timeBars);
	}
	sortPoints(l->points);
	return true;
}

bool HybridAutomationEngine::scaleRemapInlineLane(std::uint32_t laneId, double newMin, double newMax)
{
	auto* l = findInlineLane(laneId);
	if (!l || l->points.empty()) { return false; }

	pushUndoSnapshot();
	l = findInlineLane(laneId);
	if (!l) { return false; }
	const double lo = clampD(newMin, 0.0, 1.0);
	const double hi = clampD(newMax, 0.0, 1.0);
	for (auto& pt : l->points)
	{
		pt.value = clampD(lo + pt.value * (hi - lo), 0.0, 1.0);
	}
	return true;
}

bool HybridAutomationEngine::smoothInlineLane(std::uint32_t laneId, double strength)
{
	auto* l = findInlineLane(laneId);
	if (!l || l->points.size() < 2) { return false; }

	pushUndoSnapshot();
	l = findInlineLane(laneId);
	if (!l) { return false; }
	const double s = clampD(strength, 0.0, 1.0);
	std::vector<double> smoothed;
	smoothed.reserve(l->points.size());
	for (std::size_t i = 0; i < l->points.size(); ++i)
	{
		if (i == 0 || i + 1 == l->points.size())
		{
			smoothed.push_back(l->points[i].value);
		}
		else
		{
			const double avg = (l->points[i - 1].value + l->points[i].value + l->points[i + 1].value) / 3.0;
			smoothed.push_back(clampD(l->points[i].value * (1.0 - s) + avg * s, 0.0, 1.0));
		}
	}
	for (std::size_t i = 0; i < l->points.size(); ++i)
	{
		l->points[i].value = smoothed[i];
		l->points[i].tension *= (1.0 - s);
	}
	return true;
}

std::uint32_t HybridAutomationEngine::convertInlineLaneToAutomationClip(
	std::uint32_t laneId, PatternManager* pm, const std::string& clipName)
{
	const auto* src = findInlineLane(laneId);
	if (!src) { return 0; }

	pushUndoSnapshot();
	src = findInlineLane(laneId);
	if (!src) { return 0; }

	double tStart = 0.0;
	double lengthBars = 4.0;
	if (!src->points.empty())
	{
		tStart = src->points.front().timeBars;
		lengthBars = std::max(0.25, src->points.back().timeBars - tStart);
	}

	const std::string resolvedName = clipName.empty()
		? (src->laneName.empty() ? makeParamId(src->target) : src->laneName) + " Clip"
		: clipName;
	const std::uint32_t clipId = createAutomationClip(pm, resolvedName, src->target, lengthBars, src->colorRgb);
	auto* clip = findAutomationClip(clipId);
	if (!clip) { return 0; }

	for (const auto& pt : src->points)
	{
		AutomationPoint cp;
		cp.id = m_nextPointId++;
		cp.timeBars = std::max(0.0, pt.timeBars - tStart);
		cp.value = pt.value;
		cp.tension = pt.tension;
		cp.mode = pt.mode;
		clip->points.push_back(cp);
	}
	sortPoints(clip->points);
	return clipId;
}

std::uint32_t HybridAutomationEngine::duplicateInlineLane(std::uint32_t laneId)
{
	const auto* src = findInlineLane(laneId);
	if (!src) { return 0; }

	pushUndoSnapshot();
	src = findInlineLane(laneId);
	if (!src) { return 0; }

	InlineAutomationLane copy = *src;
	copy.laneId = m_nextLaneId++;
	copy.laneName = (src->laneName.empty() ? makeParamId(src->target) : src->laneName) + " Copy";
	copy.selected = false;
	for (auto& pt : copy.points)
	{
		pt.id = m_nextPointId++;
	}
	const std::uint32_t newId = copy.laneId;
	m_lanes.push_back(std::move(copy));
	return newId;
}

bool HybridAutomationEngine::setLaneMuted(std::uint32_t laneId, bool muted)
{
	auto* l = findInlineLane(laneId);
	if (!l) { return false; }
	pushUndoSnapshot();
	l = findInlineLane(laneId);
	if (!l) { return false; }
	l->muted = muted;
	return true;
}

bool HybridAutomationEngine::setLaneSelected(std::uint32_t laneId, bool selected)
{
	auto* l = findInlineLane(laneId);
	if (!l) { return false; }
	l->selected = selected;
	return true;
}

std::vector<std::uint32_t> HybridAutomationEngine::selectedLanesForTrack(std::uint32_t trackId) const
{
	std::vector<std::uint32_t> out;
	for (const auto& l : m_lanes)
	{
		if (l.trackId == trackId && l.selected)
		{
			out.push_back(l.laneId);
		}
	}
	return out;
}

bool HybridAutomationEngine::clearInlineLanePoints(std::uint32_t laneId)
{
	auto* l = findInlineLane(laneId);
	if (!l) { return false; }
	pushUndoSnapshot();
	l = findInlineLane(laneId);
	if (!l) { return false; }
	l->points.clear();
	l->overrideState = AutomationOverrideState::Clean;
	return true;
}

bool HybridAutomationEngine::deleteInlineLane(std::uint32_t laneId)
{
	auto it = std::find_if(m_lanes.begin(), m_lanes.end(),
		[laneId](const InlineAutomationLane& l) { return l.laneId == laneId; });
	if (it == m_lanes.end()) { return false; }
	pushUndoSnapshot();
	m_lanes.erase(std::remove_if(m_lanes.begin(), m_lanes.end(),
		[laneId](const InlineAutomationLane& l) { return l.laneId == laneId; }),
		m_lanes.end());
	return true;
}

bool HybridAutomationEngine::renameInlineLane(std::uint32_t laneId, const std::string& newName)
{
	auto* l = findInlineLane(laneId);
	if (!l || newName.empty()) { return false; }
	pushUndoSnapshot();
	l = findInlineLane(laneId);
	if (!l) { return false; }
	l->laneName = newName;
	return true;
}

bool HybridAutomationEngine::setInlineLaneColor(std::uint32_t laneId, std::uint32_t colorRgb)
{
	auto* l = findInlineLane(laneId);
	if (!l) { return false; }
	pushUndoSnapshot();
	l = findInlineLane(laneId);
	if (!l) { return false; }
	l->colorRgb = colorRgb;
	return true;
}

std::size_t HybridAutomationEngine::cleanEmptyLanes(std::uint32_t trackId)
{
	const std::size_t before = m_lanes.size();
	std::size_t emptyCount = 0;
	for (const auto& l : m_lanes)
	{
		if (l.points.empty() && (trackId == 0 || l.trackId == trackId))
		{
			++emptyCount;
		}
	}
	if (emptyCount == 0) { return 0; }

	pushUndoSnapshot();
	m_lanes.erase(std::remove_if(m_lanes.begin(), m_lanes.end(),
		[trackId](const InlineAutomationLane& l) {
			return l.points.empty() && (trackId == 0 || l.trackId == trackId);
		}),
		m_lanes.end());
	return before - m_lanes.size();
}

} // namespace lmms::studio

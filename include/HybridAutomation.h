/*
 * HybridAutomation.h - Clean-room C++17 Hybrid Automation Engine
 *
 * Combines:
 *   1. Ableton-style inline channel automation lanes (toggle, sub-lanes,
 *      active-parameter dot indicator, recently touched controls, breakpoint
 *      editing, segment tension, Draw/Step mode, Lock Envelopes to Clips).
 *   2. FL-style standalone Automation Clips registered in PatternManager
 *      under PatternCategory::Automation with 8 curve segment modes,
 *      Min/Max range scaling, Make Unique / clone, and multi-target binding.
 *
 * Zero Qt dependency; pure ASCII; Windows 10 MSVC / MinGW-w64 safe.
 */

#ifndef LMMS_HYBRID_AUTOMATION_H
#define LMMS_HYBRID_AUTOMATION_H

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include "PatternManager.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace lmms::studio
{

enum class AutomationCurveMode : int
{
	SingleCurve = 0,
	DoubleCurve,
	Hold,
	Stairs,
	SmoothStairs,
	Pulse,
	Wave,
	HalfSine
};

enum class AutomationTargetScope : int
{
	Master = 0,
	Sampler,
	Instrument,
	PluginFX,
	Macro
};

enum class AutomationOverrideState : int
{
	Clean = 0,       // Not modulated
	Active,          // Actively modulated (colored dot)
	Overridden       // Temporarily overridden by user touch (grey dot)
};

enum class AutomationMergeMode : int
{
	ReplaceLatest = 0,
	Average,
	SumClamp,
	Max,
	Min
};

struct AutomationPoint
{
	std::uint32_t id = 0;
	double timeBars = 0.0;       // Position in bars (global for inline, relative 0..length for clip)
	double value = 0.5;          // Normalized 0..1
	double tension = 0.0;        // -1.0..+1.0 curve bending
	AutomationCurveMode mode = AutomationCurveMode::SingleCurve;
};

struct AutomationTarget
{
	AutomationTargetScope scope = AutomationTargetScope::PluginFX;
	std::string targetName;      // e.g. "SpectralQ4", "PitchCraft", "Master"
	std::string paramName;       // e.g. "Band1.Freq", "Gain", "Cutoff"
	double minValue = 0.0;
	double maxValue = 1.0;

	bool operator==(const AutomationTarget& o) const
	{
		return scope == o.scope && targetName == o.targetName && paramName == o.paramName;
	}
};

// === 1. Ableton-style inline channel automation lane ===
struct InlineAutomationLane
{
	std::uint32_t laneId = 0;
	std::uint32_t trackId = 0;
	AutomationTarget target{};
	bool expanded = false;
	bool visible = false;
	bool drawStepMode = false;
	AutomationOverrideState overrideState = AutomationOverrideState::Clean;
	std::string paramId;          // Strictly one automation parameter ID per lane
	std::string laneName;         // Display name for Automation Lanes View
	std::uint32_t colorRgb = 0x38BDF8u;
	bool muted = false;           // Mute/Bypass lane
	bool selected = false;        // Multi-lane selection for Shift+Esc menu
	std::vector<AutomationPoint> points;
};

// === 2. FL-style standalone Automation Clip ===
struct AutomationClipData
{
	std::uint32_t clipObjectId = 0;
	std::uint32_t patternId = 0; // Registered in PatternManager as PatternCategory::Automation
	std::string name;
	double lengthBars = 4.0;
	double minRange = 0.0;       // Output scaling min (0..1)
	double maxRange = 1.0;       // Output scaling max (0..1)
	std::vector<AutomationTarget> linkedTargets; // Multi-target Link-to-Controller style
	std::vector<AutomationPoint> points;
};

class HybridAutomationEngine
{
public:
	HybridAutomationEngine() = default;

	// Curve evaluation helper (normalized 0..1 -> 0..1)
	static double evaluateSegment(double tNorm, double v0, double v1, double tension, AutomationCurveMode mode);
	static double evaluatePoints(const std::vector<AutomationPoint>& points, double timeBars);
	static const char* curveModeName(AutomationCurveMode mode);
	static const char* targetScopeName(AutomationTargetScope scope);

	// === Lock Envelopes to Clips ===
	void setLockEnvelopesToClips(bool locked) { m_lockEnvelopesToClips = locked; }
	bool lockEnvelopesToClips() const { return m_lockEnvelopesToClips; }

	// Recently touched controls (feeds quick parameter selector dropdown)
	void recordTouchedParameter(const AutomationTarget& target);
	const std::vector<AutomationTarget>& recentlyTouched() const { return m_recentlyTouched; }

	// === Ableton-style inline lanes ===
	std::uint32_t createInlineLane(std::uint32_t trackId, const AutomationTarget& target);
	InlineAutomationLane* findInlineLane(std::uint32_t laneId);
	const InlineAutomationLane* findInlineLane(std::uint32_t laneId) const;
	std::vector<std::uint32_t> lanesForTrack(std::uint32_t trackId) const;

	bool setLaneVisible(std::uint32_t laneId, bool visible);
	bool setLaneExpanded(std::uint32_t laneId, bool expanded);
	bool setLaneOverrideState(std::uint32_t laneId, AutomationOverrideState state);
	bool reEnableAutomation(std::uint32_t laneId);

	std::uint32_t addLanePoint(std::uint32_t laneId, double timeBars, double value,
		AutomationCurveMode mode = AutomationCurveMode::SingleCurve, double tension = 0.0);
	bool moveLanePoint(std::uint32_t laneId, std::uint32_t pointId, double newTimeBars, double newValue);
	bool deleteLanePoint(std::uint32_t laneId, std::uint32_t pointId);
	bool setLaneSegmentTension(std::uint32_t laneId, std::uint32_t pointId, double tension);
	bool setLaneSegmentMode(std::uint32_t laneId, std::uint32_t pointId, AutomationCurveMode mode);
	double evaluateInlineLane(std::uint32_t laneId, double timeBars) const;

	// Shifts breakpoints inside [clipStartBar, clipEndBar] when lockEnvelopesToClips == true
	std::size_t moveInlinePointsWithClip(std::uint32_t trackId, double clipStartBar, double clipEndBar, double deltaBars);

	// === FL-style standalone Automation Clips ===
	std::uint32_t createAutomationClip(PatternManager* pm, const std::string& name,
		const AutomationTarget& initialTarget, double lengthBars = 4.0, std::uint32_t colorRgb = 0xA78BFA);
	AutomationClipData* findAutomationClip(std::uint32_t clipObjectId);
	const AutomationClipData* findAutomationClip(std::uint32_t clipObjectId) const;

	bool setClipMinMax(std::uint32_t clipObjectId, double minRange, double maxRange);
	bool linkClipToTarget(std::uint32_t clipObjectId, const AutomationTarget& target);
	std::uint32_t cloneAutomationClip(std::uint32_t clipObjectId, PatternManager* pm, const std::string& newName = "");

	std::uint32_t addClipPoint(std::uint32_t clipObjectId, double relTimeBars, double value,
		AutomationCurveMode mode = AutomationCurveMode::SingleCurve, double tension = 0.0);
	bool setClipPointModeAndTension(std::uint32_t clipObjectId, std::uint32_t pointId,
		AutomationCurveMode mode, double tension);
	double evaluateAutomationClip(std::uint32_t clipObjectId, double relTimeBars) const;

	// === Shift+Esc Automation Lanes Command Menu operations (with Undo/Redo) ===
	static const char* mergeModeName(AutomationMergeMode mode);
	static std::string makeParamId(const AutomationTarget& target);

	std::uint32_t mergeInlineLanes(const std::vector<std::uint32_t>& laneIds,
		AutomationMergeMode mode = AutomationMergeMode::ReplaceLatest,
		std::string* outError = nullptr);
	bool splitInlineLaneAtPlayhead(std::uint32_t laneId, double playheadBars,
		std::uint32_t* outRightLaneId = nullptr);
	std::size_t thinInlineLane(std::uint32_t laneId, double tolerance = 0.01);
	std::size_t quantizeInlineLane(std::uint32_t laneId, double gridStepBars = 0.25);
	bool invertInlineLane(std::uint32_t laneId);
	bool reverseInlineLane(std::uint32_t laneId);
	bool scaleRemapInlineLane(std::uint32_t laneId, double newMin, double newMax);
	bool smoothInlineLane(std::uint32_t laneId, double strength = 0.5);
	std::uint32_t convertInlineLaneToAutomationClip(std::uint32_t laneId, PatternManager* pm,
		const std::string& clipName = "");

	std::uint32_t duplicateInlineLane(std::uint32_t laneId);
	bool setLaneMuted(std::uint32_t laneId, bool muted);
	bool setLaneSelected(std::uint32_t laneId, bool selected);
	std::vector<std::uint32_t> selectedLanesForTrack(std::uint32_t trackId) const;
	bool clearInlineLanePoints(std::uint32_t laneId);
	bool deleteInlineLane(std::uint32_t laneId);
	bool renameInlineLane(std::uint32_t laneId, const std::string& newName);
	bool setInlineLaneColor(std::uint32_t laneId, std::uint32_t colorRgb);
	std::size_t cleanEmptyLanes(std::uint32_t trackId = 0);

	// Undo / Redo snapshot support
	void pushUndoSnapshot();
	bool undo();
	bool redo();
	bool canUndo() const { return !m_undoStack.empty(); }
	bool canRedo() const { return !m_redoStack.empty(); }
	void clearHistory();

	// Deterministic text serialization / deserialization
	std::string serialize() const;
	bool deserialize(const std::string& text);

private:
	struct EngineSnapshot
	{
		std::uint32_t nextLaneId = 1;
		std::uint32_t nextClipId = 1;
		std::uint32_t nextPointId = 1;
		std::vector<InlineAutomationLane> lanes;
		std::vector<AutomationClipData> clips;
	};

	EngineSnapshot captureSnapshot() const;
	void restoreSnapshot(const EngineSnapshot& snap);
	static void sortPoints(std::vector<AutomationPoint>& pts);

	std::uint32_t m_nextLaneId = 1;
	std::uint32_t m_nextClipId = 1;
	std::uint32_t m_nextPointId = 1;
	bool m_lockEnvelopesToClips = true;
	std::vector<AutomationTarget> m_recentlyTouched;
	std::vector<InlineAutomationLane> m_lanes;
	std::vector<AutomationClipData> m_clips;
	std::vector<EngineSnapshot> m_undoStack;
	std::vector<EngineSnapshot> m_redoStack;
};

} // namespace lmms::studio

#endif // LMMS_HYBRID_AUTOMATION_H

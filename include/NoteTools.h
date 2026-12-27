/*
 * NoteTools.h - Pure C++17 Piano Roll helpers (Arp, Strum, Quantize, Humanize, Flip, Chop, Scale Highlight)
 *
 * Clean-room original C++17 implementation for LMMS 1.3.0-alpha.2.
 * Zero Qt dependency; Windows 10 MSVC / MinGW-w64 safe.
 */

#ifndef LMMS_NOTE_TOOLS_H
#define LMMS_NOTE_TOOLS_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <cstdint>
#include <vector>

namespace lmms::studio
{

struct ToolNote
{
	int key = 60;         // MIDI 0..127
	int startTick = 0;    // >= 0
	int lengthTick = 48;  // > 0
	int velocity = 100;   // 1..127
	int pan = 0;          // -100..100
};

enum class ArpPattern : int
{
	Up = 0,
	Down,
	UpDown,
	Alternate,
	Random
};

struct ArpParams
{
	ArpPattern pattern = ArpPattern::Up;
	int stepTicks = 12;     // 16th note when ticksPerBar == 192
	int octaveRange = 2;    // 1..4
	double gate = 0.85;     // 0.1..1.0
	int repeats = 1;        // 1..4
	std::uint32_t seed = 42;
};

struct StrumParams
{
	int timeOffsetTicks = 4;  // >0 = low-to-high, <0 = high-to-low
	double velocityRamp = 0.0; // -1.0 .. +1.0
	bool preserveEnd = false;
};

struct QuantizeParams
{
	int gridTicks = 12;
	double strength = 1.0;    // 0.0 .. 1.0
	bool quantizeLength = false;
};

struct HumanizeParams
{
	int maxTimeJitterTicks = 3;
	int maxVelocityJitter = 12;
	int maxPanJitter = 6;
	std::uint32_t seed = 1337;
};

enum class ScaleType : int
{
	Major = 0,
	Minor,
	HarmonicMinor,
	Dorian,
	Phrygian,
	Lydian,
	MinorPentatonic,
	Blues
};

class NoteTools
{
public:
	static std::vector<ToolNote> arpeggiate(const std::vector<ToolNote>& input, const ArpParams& params);
	static std::vector<ToolNote> strum(const std::vector<ToolNote>& input, const StrumParams& params);
	static std::vector<ToolNote> quantize(const std::vector<ToolNote>& input, const QuantizeParams& params);
	static std::vector<ToolNote> humanize(const std::vector<ToolNote>& input, const HumanizeParams& params);
	static std::vector<ToolNote> flipHorizontal(const std::vector<ToolNote>& input);
	static std::vector<ToolNote> flipVertical(const std::vector<ToolNote>& input);
	static std::vector<ToolNote> chop(const std::vector<ToolNote>& input, int sliceTicks);

	// Scale Highlighting helper for Piano Roll rendering
	static bool isKeyInScale(int midiKey, int rootPitchClass, ScaleType scale);
	static std::vector<int> scalePitchClasses(ScaleType scale);
};

} // namespace lmms::studio

#endif // LMMS_NOTE_TOOLS_H

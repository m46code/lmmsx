INCLUDE_DIRECTORIES("${CMAKE_CURRENT_SOURCE_DIR}")

BUILD_PLUGIN(pitchcraft
	PitchCraftDsp.cpp
	PitchCraftCanvas.cpp
	PitchCraftDialog.cpp
	MOCFILES
	PitchCraftCanvas.h
	PitchCraftDialog.h
	EMBEDDED_RESOURCES
	""
)

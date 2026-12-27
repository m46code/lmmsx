INCLUDE_DIRECTORIES("${CMAKE_CURRENT_SOURCE_DIR}")

BUILD_PLUGIN(studiosampler
	StudioSamplerDsp.cpp
	StudioSamplerDialog.cpp
	MOCFILES
	StudioSamplerDialog.h
	EMBEDDED_RESOURCES
	""
)

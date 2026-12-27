INCLUDE(BuildPlugin)
BUILD_PLUGIN(spectralq4
	SpectralQ4Dsp.cpp
	SpectralQ4Dsp.h
	SpectralQ4Effect.cpp
	SpectralQ4Effect.h
	SpectralQ4Controls.cpp
	SpectralQ4Controls.h
	SpectralQ4Dialog.cpp
	SpectralQ4Dialog.h
	MOCFILES SpectralQ4Controls.h SpectralQ4Dialog.h
)

# Fuentes del corte P4 (SP-12 / DMX / RZ-1). Se incluyen despues de
# DspSources.cmake para no tocar la lista general compartida con otros cortes.
list(APPEND MCX_CORE_DSP_SOURCES
    ../ABDShared/Code/SynthEngines/TrDrums/TrP4PcmGenerators.cpp
    ../ABDShared/Code/SynthEngines/TrDrums/TrDrumsRomSampleLoader.cpp
)

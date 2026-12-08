#ifndef NINEOHNINE_DISTRHO_PLUGIN_INFO_H
#define NINEOHNINE_DISTRHO_PLUGIN_INFO_H

#define DISTRHO_PLUGIN_BRAND "Helge Sverre"
#define DISTRHO_PLUGIN_NAME "NineOhNine"
#define DISTRHO_PLUGIN_URI "https://helgesver.re/plugins/nineohnine"
#define DISTRHO_PLUGIN_CLAP_ID "no.helgesverre.nineohnine"
#define DISTRHO_PLUGIN_CLAP_FEATURES "instrument", "drum-machine", "drum", "stereo"

#define DISTRHO_PLUGIN_BRAND_ID Hlgs
#define DISTRHO_PLUGIN_UNIQUE_ID N9o9
#define DISTRHO_PLUGIN_AU_TYPE aumu
#define DISTRHO_PLUGIN_VST3_CATEGORIES "Instrument|Drum|Stereo"
#define DISTRHO_PLUGIN_LV2_CATEGORY "lv2:InstrumentPlugin"

#define DISTRHO_PLUGIN_HAS_UI 1
#define DISTRHO_PLUGIN_IS_RT_SAFE 1
#define DISTRHO_PLUGIN_IS_SYNTH 1
#define DISTRHO_PLUGIN_NUM_INPUTS 0
// The stereo output and one output for each of the ten sound sources. A
// build with NINEOHNINE_STEREO_ONLY (the Audio Unit and the preview
// programs) has the stereo output only.
#ifdef NINEOHNINE_STEREO_ONLY
#define DISTRHO_PLUGIN_NUM_OUTPUTS 2
#else
#define DISTRHO_PLUGIN_NUM_OUTPUTS 12
#endif
#define DISTRHO_PLUGIN_WANT_MIDI_INPUT 1
#define DISTRHO_PLUGIN_WANT_PROGRAMS 1
#define DISTRHO_PLUGIN_WANT_STATE 1
#define DISTRHO_PLUGIN_WANT_FULL_STATE 1
// The sequencer follows the tempo and the position of the host.
#define DISTRHO_PLUGIN_WANT_TIMEPOS 1
// The editor reads the patterns and the playhead from the plugin instance.
#define DISTRHO_PLUGIN_WANT_DIRECT_ACCESS 1

#define DISTRHO_UI_DEFAULT_WIDTH 1280
#define DISTRHO_UI_DEFAULT_HEIGHT 820
#define DISTRHO_UI_FILE_BROWSER 0
#define DISTRHO_UI_USER_RESIZABLE 0
#define DISTRHO_UI_USE_NANOVG 1

#endif

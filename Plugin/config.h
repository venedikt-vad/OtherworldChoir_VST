#pragma once

#define PLUG_NAME "OtherworldChoir"
#define PLUG_MFR "VVAD"
#define PLUG_CLASS_NAME OtherworldChoir
#define PLUG_VERSION_HEX 0x00020100
#define PLUG_VERSION_STR "2.1.0"
// Keep the VST3 class IDs stable across vendor display name changes.
#define PLUG_UNIQUE_ID 'OwCh'
#define PLUG_MFR_ID 'OwAu'
#define PLUG_URL_STR ""
#define PLUG_EMAIL_STR ""
#define PLUG_COPYRIGHT_STR "OtherworldChoir contributors"
#define BUNDLE_NAME "OtherworldChoir"
#ifdef CLAP_API
// This is part of the published CLAP plug-in ID, not the display vendor.
#define BUNDLE_MFR "otherworldaudio"
#else
#define BUNDLE_MFR PLUG_MFR
#endif
#define BUNDLE_DOMAIN "com"
#define SHARED_RESOURCES_SUBPATH "OtherworldChoir"

#define PLUG_CHANNEL_IO "0-2"
#define PLUG_LATENCY 0
#define PLUG_TYPE 1
#define PLUG_DOES_MIDI_IN 1
#define PLUG_DOES_MIDI_OUT 0
#define PLUG_DOES_MPE 0
#define PLUG_DOES_STATE_CHUNKS 0
#define PLUG_HAS_UI 1
#define PLUG_WIDTH 920
#define PLUG_HEIGHT 706
#define PLUG_FPS 30
#define PLUG_SHARED_RESOURCES 0
#define PLUG_HOST_RESIZE 1
#define VST3_SUBCATEGORY "Instrument|Synth"

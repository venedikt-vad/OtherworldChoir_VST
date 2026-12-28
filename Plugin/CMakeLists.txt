set(IPLUG2_DIR "" CACHE PATH "iPlug2 checkout with the VST3 SDK installed")
if(NOT EXISTS "${IPLUG2_DIR}/iPlug2.cmake" OR
   NOT EXISTS "${IPLUG2_DIR}/Dependencies/IPlug/VST3_SDK/pluginterfaces/vst/ivstaudioprocessor.h")
  message(FATAL_ERROR "Set IPLUG2_DIR to a prepared iPlug2 checkout (see README.md)")
endif()
set(IPLUG2_CXX_STANDARD 20)
set(IGRAPHICS_BACKEND NANOVG)
set(IGRAPHICS_RENDERER GL2)
option(IPLUG_DEPLOY_PLUGINS "Deploy built plugins to system directories" OFF)
include("${IPLUG2_DIR}/iPlug2.cmake")
find_package(iPlug2 REQUIRED)

option(OTHERWORLD_BUILD_CLAP "Also build the CLAP instrument" OFF)
set(choir_formats VST3)
if(OTHERWORLD_BUILD_CLAP)
  if(NOT IPLUG2_CLAP_SUPPORTED)
    message(FATAL_ERROR "Install CLAP_SDK and CLAP_HELPERS in iPlug2 (see README.md)")
  endif()
  list(APPEND choir_formats CLAP)
endif()

iplug_add_plugin(OtherworldChoir FORMATS ${choir_formats}
  SOURCES OtherworldChoir.cpp OtherworldChoir.h Editor.cpp Editor.h config.h
  LINK OtherworldDSP OtherworldPresets comctl32)
install(FILES "$<TARGET_FILE:OtherworldChoir-vst3>"
  DESTINATION OtherworldChoir.vst3/Contents/x86_64-win COMPONENT VST3)

if(OTHERWORLD_BUILD_CLAP)
  # Both formats have the same output basename. Keep MSVC import libraries separate.
  set_target_properties(OtherworldChoir-clap PROPERTIES ARCHIVE_OUTPUT_NAME OtherworldChoir-clap)
  set(installer_artwork "${CMAKE_BINARY_DIR}/installer-artwork")
  add_custom_target(OtherworldInstaller
    COMMAND powershell.exe -NoProfile -ExecutionPolicy Bypass
      -File "${PROJECT_SOURCE_DIR}/Installer/Build-Artwork.ps1" -OutputDir "${installer_artwork}"
    COMMAND ISCC.exe /Qp "/DVersion=${PROJECT_VERSION}"
      "/DArtworkDir=${installer_artwork}"
      "/DVST3File=$<TARGET_FILE:OtherworldChoir-vst3>"
      "/DClapFile=$<TARGET_FILE:OtherworldChoir-clap>"
      "/O${CMAKE_BINARY_DIR}/installer" "${PROJECT_SOURCE_DIR}/OtherworldChoir.iss"
    DEPENDS OtherworldChoir-vst3 OtherworldChoir-clap
    VERBATIM)
endif()

if(BUILD_TESTING)
  add_executable(OtherworldVst3Smoke ../Tests/Vst3Smoke.cpp)
  target_compile_features(OtherworldVst3Smoke PRIVATE cxx_std_20)
  target_include_directories(OtherworldVst3Smoke PRIVATE "${IPLUG2_DIR}/Dependencies/IPlug/VST3_SDK" ../Core)
  target_link_libraries(OtherworldVst3Smoke PRIVATE user32)
  add_dependencies(OtherworldVst3Smoke OtherworldChoir-vst3)
  add_test(NAME OtherworldVst3Smoke COMMAND OtherworldVst3Smoke $<TARGET_FILE:OtherworldChoir-vst3>)
endif()

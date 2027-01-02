# Argo for Windows.
#
#   scripts\fetch-cef.ps1                       # once: downloads CEF into third_party\cef
#   cmake -S . -B build -G "Visual Studio 17 2022" -A x64
#   cmake --build build --config Release        # build\Release\argo.exe
#
# Without CEF, only the decisions in src/core and their tests build:
#   cmake -S . -B build-core -DARGO_CORE_ONLY=ON && cmake --build build-core && ctest --test-dir build-core
#
# -DARGO_SWIFT_CORE=ON also builds ArgoCore (core/Packages/ArgoCoreC) with Swift and
# puts ArgoCoreC with the Swift runtime beside argo.exe, so Argo uses the Mac app's own
# decisions. Without it Argo runs on the C++ stand-ins in src/core.
cmake_minimum_required(VERSION 3.21)
project(argo LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# CEF links the C runtime statically (/MT); everything else here must match.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# The sources and the words in them are UTF-8. Without this "\u2019" in a string is one Windows-1252 byte, which a
# page shows as a black diamond, or as "?" when Windows-1252 has no such character.
if(MSVC)
  add_compile_options(/utf-8)
endif()

option(ARGO_CORE_ONLY "Build only src/core and its tests, without CEF" OFF)
option(ARGO_SWIFT_CORE "Build ArgoCore with Swift and ship it beside Argo" OFF)

set(ARGO_VERSION "dev" CACHE STRING "Argo's version, as Copy Browser Info names it")
if(NOT ARGO_VERSION MATCHES "^(dev|[0-9]+(\\.[0-9]+)+)$")
  message(FATAL_ERROR "ARGO_VERSION is \"${ARGO_VERSION}\", not a version like 0.4.1 (PowerShell needs quotes around the "
                      "whole option: scripts/configure.ps1)")
endif()
set(ARGO_BUILD "" CACHE STRING "The build's number, shown after the version")
set(ARGO_UPDATE_FEED "https://github.com/Mega1X/argo-windows/releases/latest/download/argo-update.json"
    CACHE STRING "Where Check for Updates reads the newest release (src/shell/updates.cc)")

set(ARGO_UPDATE_KEY "" CACHE STRING
    "The public key an update must be signed with (scripts/new-update-key.ps1); empty: updates aren't checked for one")

# ---- Core: decisions with no window and no engine, each with a test ----------

add_library(argo_core STATIC
  src/core/address.cc
  src/core/find.cc
  src/core/zoom.cc
  src/core/media.cc
  src/core/save_page.cc
  src/core/incognito.cc
  src/core/downloads.cc
  src/core/argocore.cc
  src/core/sqlite_copy.cc
  src/core/bar_reveal.cc
  src/core/gestures.cc
  src/core/video_ad.cc
  src/core/now_playing.cc
  src/core/row_look.cc
  src/core/scroll_thumb.cc
  src/core/row_look.h
  src/core/profile.cc
  src/core/space_icon.cc
  src/core/start_page.cc
  src/core/tabs.cc
  src/core/shield.cc
  src/core/capture.cc
  src/core/about.cc
  src/core/app_menu.cc
  src/core/little.cc
  src/core/essentials.cc
  src/core/max.cc
  src/core/shared_launcher.cc
  src/core/update_signature.cc
)
target_include_directories(argo_core PUBLIC src)
target_link_libraries(argo_core PUBLIC ${CMAKE_DL_LIBS})
if(WIN32)
  target_link_libraries(argo_core PUBLIC bcrypt)
endif()

enable_testing()
add_executable(argo_core_tests tests/core_tests.cc)
target_link_libraries(argo_core_tests argo_core)
add_test(NAME core COMMAND argo_core_tests)

add_executable(argocore_tests tests/argocore_tests.cc)
target_link_libraries(argocore_tests argo_core)
target_compile_definitions(argocore_tests PRIVATE ARGO_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_test(NAME argocore-stand-ins COMMAND argocore_tests)

# ---- ArgoCore, built with Swift (core/Packages/ArgoCoreC) -------------------

if(ARGO_SWIFT_CORE)
  find_program(SWIFT_EXECUTABLE swift REQUIRED)
  set(ARGOCORE_PACKAGE "${CMAKE_CURRENT_SOURCE_DIR}/core/Packages/ArgoCoreC")
  set(ARGOCORE_SCRATCH "${CMAKE_BINARY_DIR}/argocore-swift")
  # ArgoCoreC and the Swift runtime it needs, gathered in one folder: the tests load
  # it from there, and the Windows build copies the folder beside argo.exe.
  set(ARGOCORE_STAGE "${CMAKE_BINARY_DIR}/argocore")
  # One compile job at a time: on Windows, parallel jobs stop with a bare fatalError.
  set(ARGOCORE_SWIFT_BUILD ${SWIFT_EXECUTABLE} build -c release -j 1
      --package-path "${ARGOCORE_PACKAGE}" --scratch-path "${ARGOCORE_SCRATCH}")
  execute_process(COMMAND ${ARGOCORE_SWIFT_BUILD} --show-bin-path
                  OUTPUT_VARIABLE ARGOCORE_BIN OUTPUT_STRIP_TRAILING_WHITESPACE
                  COMMAND_ERROR_IS_FATAL ANY)
  if(WIN32)
    set(ARGOCORE_LIBRARY_NAME "ArgoCoreC.dll")
    # The Swift runtime's DLLs: Swift\Runtimes\<version>\usr\bin, beside the
    # toolchain swift.exe comes from (Swift\Toolchains\<version>\usr\bin).
    if(NOT ARGO_SWIFT_RUNTIME_DIR)
      get_filename_component(_swift_bin "${SWIFT_EXECUTABLE}" DIRECTORY)
      get_filename_component(_swift_root "${_swift_bin}/../../../.." ABSOLUTE)
      file(GLOB _runtimes LIST_DIRECTORIES true "${_swift_root}/Runtimes/*/usr/bin")
      list(SORT _runtimes COMPARE NATURAL ORDER DESCENDING)
      list(GET _runtimes 0 ARGO_SWIFT_RUNTIME_DIR)
    endif()
    file(GLOB ARGOCORE_RUNTIME_DLLS "${ARGO_SWIFT_RUNTIME_DIR}/*.dll")
    if(NOT ARGOCORE_RUNTIME_DLLS)
      message(FATAL_ERROR "No Swift runtime DLLs in '${ARGO_SWIFT_RUNTIME_DIR}'; set ARGO_SWIFT_RUNTIME_DIR.")
    endif()
    message(STATUS "Swift runtime for ArgoCore: ${ARGO_SWIFT_RUNTIME_DIR}")
    # The Swift runtime needs the Visual C++ runtime (vcruntime140, msvcp140 and
    # friends), which a fresh Windows doesn't have: ship the copy from the compiler's
    # own redistributable folder beside it. argo.exe itself uses the static one (/MT).
    # The Universal CRT is part of Windows 10 and later.
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
    set(CMAKE_INSTALL_UCRT_LIBRARIES FALSE)
    set(CMAKE_INSTALL_DEBUG_LIBRARIES FALSE)
    include(InstallRequiredSystemLibraries)
    if(NOT CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS)
      message(FATAL_ERROR "The Visual C++ runtime's redistributable DLLs weren't found.")
    endif()
    message(STATUS "Visual C++ runtime for ArgoCore: ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS}")
    list(APPEND ARGOCORE_RUNTIME_DLLS ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS})
  else()
    set(ARGOCORE_LIBRARY_NAME "libArgoCoreC.so")
    set(ARGOCORE_RUNTIME_DLLS "")
  endif()
  file(GLOB_RECURSE ARGOCORE_SOURCES CONFIGURE_DEPENDS
       "${CMAKE_CURRENT_SOURCE_DIR}/core/Packages/ArgoCore/Sources/*.swift"
       "${ARGOCORE_PACKAGE}/Sources/*.swift")
  add_custom_command(
    OUTPUT "${ARGOCORE_STAGE}/${ARGOCORE_LIBRARY_NAME}"
    COMMAND ${ARGOCORE_SWIFT_BUILD} --product ArgoCoreC
    COMMAND ${CMAKE_COMMAND} -E make_directory "${ARGOCORE_STAGE}"
    COMMAND ${CMAKE_COMMAND} -E copy "${ARGOCORE_BIN}/${ARGOCORE_LIBRARY_NAME}" ${ARGOCORE_RUNTIME_DLLS} "${ARGOCORE_STAGE}/"
    DEPENDS ${ARGOCORE_SOURCES} "${ARGOCORE_PACKAGE}/Package.swift"
    COMMENT "Building ArgoCore with Swift"
    VERBATIM)
  add_custom_target(argocore_swift ALL DEPENDS "${ARGOCORE_STAGE}/${ARGOCORE_LIBRARY_NAME}")
  add_dependencies(argocore_tests argocore_swift)
  add_test(NAME argocore-swift COMMAND argocore_tests --require-library)
  set_tests_properties(argocore-swift PROPERTIES
    ENVIRONMENT "ARGO_CORE_LIBRARY=${ARGOCORE_STAGE}/${ARGOCORE_LIBRARY_NAME}")
endif()

if(ARGO_CORE_ONLY)
  return()
endif()

# ---- The browser, on CEF -----------------------------------------------------

set(CEF_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/cef" CACHE PATH "CEF binary distribution")
if(NOT EXISTS "${CEF_ROOT}/cmake/FindCEF.cmake")
  message(FATAL_ERROR
    "CEF is missing from ${CEF_ROOT}. Run scripts/fetch-cef.ps1 (Windows) or "
    "scripts/fetch-cef.sh (Linux), or pass -DARGO_CORE_ONLY=ON.")
endif()
list(APPEND CMAKE_MODULE_PATH "${CEF_ROOT}/cmake")
find_package(CEF REQUIRED)

# CEF's C++ wrapper, built from the distribution's sources.
add_subdirectory(${CEF_LIBCEF_DLL_WRAPPER_PATH} libcef_dll_wrapper)

# CEF's settings apply to the shell only: the core above builds with plain flags.
SET_CEF_TARGET_OUT_DIR()
ADD_LOGICAL_TARGET("libcef_lib" "${CEF_LIB_DEBUG}" "${CEF_LIB_RELEASE}")

set(ARGO_SHELL_SRCS
  src/shell/agent_pill.cc
  src/shell/agent_pill.h
  src/shell/agent_pipe.cc
  src/shell/agent_pipe.h
  src/shell/agent_tabs.cc
  src/shell/agents.cc
  src/shell/agents.h
  src/shell/about_window.cc
  src/shell/about_window.h
  src/shell/app.cc
  src/shell/app.h
  src/shell/browser_window.cc
  src/shell/browser_window.h
  src/shell/main.cc
  src/shell/block_lists.cc
  src/shell/clipboard.cc
  src/shell/clipboard.h
  src/shell/files.cc
  src/shell/site_shield.cc
  src/shell/helper_app.cc
  src/shell/helper_app.h
  src/shell/overlay_paint.cc
  src/shell/row_paint.cc
  src/shell/row_paint.h
  src/shell/app_menu.cc
  src/shell/changing_card.h
  src/shell/peek.cc
  src/shell/sidebar_mouse.cc
  src/shell/tab_bar.cc
  src/shell/now_playing.cc
  src/shell/toolbar.cc
  src/shell/folder_preview.cc
  src/shell/welcome.cc
  src/shell/pointer_press.cc
  src/shell/pointer_press.h
  src/shell/tab_key.cc
  src/shell/tab_key.h
  src/shell/site_shield.h
  src/shell/files.h
  src/shell/pc_state.cc
  src/shell/sync.cc
  src/shell/sync.h
  src/shell/pc_state.h
  src/shell/block_lists.h
  src/shell/request_filter.cc
  src/shell/request_filter.h
  src/shell/little_window.cc
  src/shell/ask_window.cc
  src/shell/model_bridge.cc
  src/shell/model_bridge.h
  src/shell/ask_window.h
  src/shell/boost_window.cc
  src/shell/boost_window.h
  src/shell/little_window.h
  src/shell/privacy_snapshot.cc
  src/shell/privacy_snapshot.h
  src/shell/site_controls.cc
  src/shell/site_controls.h
  src/shell/essentials_window.cc
  src/shell/essentials_window.h
  src/shell/shortcuts.cc
  src/shell/shortcuts.h
  src/shell/sign_in_warning.cc
  src/shell/ask_sheet.cc
  src/shell/page_asks.cc
  src/shell/page_menu.cc
  src/shell/site_icons.cc
  src/shell/tab_icon.cc
  src/shell/tab_icon_pixels.cc
  src/shell/full_screen_hint.cc
  src/shell/default_browser.cc
  src/shell/default_browser.h
  src/shell/devtools.cc
  src/shell/devtools.h
  src/shell/spaces_window.cc
  src/shell/spaces_window.h
  src/shell/sheet_color.h
  src/shell/window_fit.h
  src/shell/app_icon.cc
  src/shell/app_icon.h
  src/shell/updates.cc
  src/shell/updates.h
  src/shell/share.cc
  src/shell/share.h
  src/shell/link_preview.cc
  src/shell/link_preview.h
  src/shell/page_lens.cc
  src/shell/page_lens.h
  src/shell/live_folders.cc
  src/shell/live_folders.h
  src/shell/proof_engine.cc
  src/shell/proof_engine.h
  src/shell/proof_instruction.cc
  src/shell/proof_instruction.h
  src/shell/speak.cc
  src/shell/speak.h
  src/shell/search_page.cc
  src/shell/search_page.h
  src/shell/library.cc
  src/shell/library.h
  src/shell/sign_in_warning.h
  src/shell/ask_sheet.h
  src/shell/page_asks.h
  src/shell/page_menu.h
  src/shell/site_icons.h
  src/shell/tab_icon.h
  src/shell/tab_icon_pixels.h
  src/shell/full_screen_hint.h
)

if(OS_WINDOWS)
  if(USE_SANDBOX)
    # CEF's bootstrap.exe, renamed argo.exe, starts the sandbox and loads argo.dll.
    add_library(argo SHARED ${ARGO_SHELL_SRCS})
    SET_LIBRARY_TARGET_PROPERTIES(argo)
    COPY_SINGLE_FILE(argo "${CEF_BINARY_DIR}/bootstrap.exe" "${CEF_TARGET_OUT_DIR}/argo.exe")
    if(CMAKE_GENERATOR MATCHES "Visual Studio")
      set_target_properties(argo PROPERTIES VS_DEBUGGER_COMMAND "$<TARGET_FILE_DIR:argo>/argo.exe")
    endif()
  else()
    add_executable(argo WIN32 ${ARGO_SHELL_SRCS})
    SET_EXECUTABLE_TARGET_PROPERTIES(argo)
    ADD_WINDOWS_MANIFEST("${CMAKE_CURRENT_SOURCE_DIR}/resources/win" argo "exe")
  endif()
  add_dependencies(argo libcef_dll_wrapper)
  # Argo's version, for Copy Browser Info; a build without one says "dev".
  target_compile_definitions(argo PRIVATE ARGO_VERSION="${ARGO_VERSION}" ARGO_BUILD="${ARGO_BUILD}"
                                         ARGO_UPDATE_FEED="${ARGO_UPDATE_FEED}" ARGO_UPDATE_KEY="${ARGO_UPDATE_KEY}")
  # shell32 and ole32: the Downloads folder, and opening a download (src/shell/files.cc); advapi32: the registry
  # (src/shell/default_browser.cc); bcrypt: an update's SHA-256 (src/shell/updates.cc); runtimeobject: Windows' Share
  # window (src/shell/share.cc); windowscodecs: the Library's small copies of pictures, shlwapi: the app a file
  # opens in (src/shell/library.cc); wintrust, crypt32 and version: who an agent is (src/shell/agent_pipe.cc); d2d1 and dwrite: a tab's own icon (src/shell/tab_icon_pixels.cc); dwmapi: the title bar's colour (src/shell/row_paint.cc).
  target_link_libraries(argo argo_core libcef_lib libcef_dll_wrapper ${CEF_STANDARD_LIBS} shell32 ole32 advapi32 bcrypt
                        runtimeobject windowscodecs shlwapi d2d1 dwrite wintrust crypt32 version dwmapi)
  COPY_FILES(argo "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "${CEF_TARGET_OUT_DIR}")
  COPY_FILES(argo "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "${CEF_TARGET_OUT_DIR}")
  # Argo's icon: on argo.exe, which is bootstrap.exe copied and so can't take it at link time (tools/set_exe_icon.cc),
  # and next to it as a picture for the windows and the taskbar (src/shell/app_icon.cc).
  add_executable(set_exe_icon tools/set_exe_icon.cc)
  add_dependencies(argo set_exe_icon)
  add_custom_command(TARGET argo POST_BUILD
    COMMAND set_exe_icon "${CEF_TARGET_OUT_DIR}/argo.exe" "${CMAKE_CURRENT_SOURCE_DIR}/resources/win/argo.ico"
    COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/resources/win/argo.png" "${CEF_TARGET_OUT_DIR}/argo.png"
    VERBATIM)
  # argo-model.exe, argo-identity.exe (which sets it up) and its packages, beside argo.exe: Windows' on-device model for Max (src/model).
  add_subdirectory(src/model)
  set_target_properties(argo-model argo-identity PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CEF_TARGET_OUT_DIR}")
  add_dependencies(argo argo-model)
  # argo-speak.exe, beside argo.exe: Argo Speak's microphone and Whisper, on this PC (src/speak).
  add_subdirectory(src/speak)
  set_target_properties(argo-speak PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CEF_TARGET_OUT_DIR}")
  add_dependencies(argo argo-speak)
  # argo-mcp.exe, beside argo.exe: the bridge an agent starts to use Argo (src/agent).
  add_subdirectory(src/agent)
  set_target_properties(argo-mcp PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CEF_TARGET_OUT_DIR}")
  add_dependencies(argo argo-mcp)
  # Argo's ad and tracker lists, which ArgoCore's blocker reads at launch.
  add_custom_command(TARGET argo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/core/resources/blocklist"
            "${CEF_TARGET_OUT_DIR}/blocklist"
    VERBATIM)
  # Argo Proof: the Harper engine, its page and the scripts for Argo's world in a page (src/shell/proof_engine.cc).
  add_custom_command(TARGET argo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/resources/proof" "${CEF_TARGET_OUT_DIR}/proof"
    # Live folders' plugins (src/shell/live_folders.cc).
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/resources/live-folder-plugins"
            "${CEF_TARGET_OUT_DIR}/live-folder-plugins"
    VERBATIM)
  if(ARGO_SWIFT_CORE)
    add_dependencies(argo argocore_swift)
    add_custom_command(TARGET argo POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_directory "${ARGOCORE_STAGE}" "${CEF_TARGET_OUT_DIR}"
      VERBATIM)
  endif()
  if(USE_SANDBOX)
    SET_LPAC_ACLS(argo)
  endif()
elseif(OS_LINUX)
  # For development only: the same window on Linux, without the sandbox.
  add_executable(argo ${ARGO_SHELL_SRCS})
  SET_EXECUTABLE_TARGET_PROPERTIES(argo)
  add_dependencies(argo libcef_dll_wrapper)
  # Argo's version, for Copy Browser Info; a build without one says "dev".
  target_compile_definitions(argo PRIVATE ARGO_VERSION="${ARGO_VERSION}" ARGO_BUILD="${ARGO_BUILD}"
                                         ARGO_UPDATE_FEED="${ARGO_UPDATE_FEED}")
  target_link_libraries(argo argo_core libcef_lib libcef_dll_wrapper ${CEF_STANDARD_LIBS})
  set_target_properties(argo PROPERTIES INSTALL_RPATH "$ORIGIN" BUILD_WITH_INSTALL_RPATH TRUE)
  COPY_FILES(argo "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "${CEF_TARGET_OUT_DIR}")
  COPY_FILES(argo "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "${CEF_TARGET_OUT_DIR}")
  add_custom_command(TARGET argo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/resources/win/argo.png" "${CEF_TARGET_OUT_DIR}/argo.png"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/resources/proof" "${CEF_TARGET_OUT_DIR}/proof"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/resources/live-folder-plugins"
            "${CEF_TARGET_OUT_DIR}/live-folder-plugins"
    VERBATIM)
else()
  message(FATAL_ERROR "Argo for Windows builds on Windows, and on Linux for development.")
endif()

PRINT_CEF_CONFIG()

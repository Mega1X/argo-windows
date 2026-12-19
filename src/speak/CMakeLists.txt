# argo-speak.exe: Argo Speak's ears (speak.cc). It records the microphone and hears the words with OpenAI's Whisper
# Tiny English model through whisper.cpp, built here from the release the Mac builds (scripts/stage-argo-whisper.py:
# v1.9.5, its source archive's SHA-256), for the CPU only: no GPU runtime, no OpenMP, no plug-in loader and no model
# goes into the build. The model is downloaded once, when the person asks for it in Settings.
#
# Built with Argo on Windows, or on its own:
#   cmake -S src/speak -B build-speak -A x64 && cmake --build build-speak --config Release
cmake_minimum_required(VERSION 3.21)
project(argo_speak LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
# whisper.cpp and ggml ask for old CMake versions; they still take the C runtime chosen above (/MT, as CEF links).
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)
# whisper.cpp and ggml as static libraries in argo-speak.exe, for any x86-64 PC with AVX2 (argo-speak.exe checks).
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_SERVER OFF CACHE BOOL "" FORCE)
set(WHISPER_SDL2 OFF CACHE BOOL "" FORCE)
set(WHISPER_CURL OFF CACHE BOOL "" FORCE)
set(WHISPER_USE_SYSTEM_GGML OFF CACHE BOOL "" FORCE)
set(GGML_NATIVE OFF CACHE BOOL "" FORCE)
set(GGML_OPENMP OFF CACHE BOOL "" FORCE)
set(GGML_BACKEND_DL OFF CACHE BOOL "" FORCE)
set(GGML_CCACHE OFF CACHE BOOL "" FORCE)
set(GGML_VULKAN OFF CACHE BOOL "" FORCE)
set(GGML_CUDA OFF CACHE BOOL "" FORCE)
FetchContent_Declare(whisper
  URL https://github.com/ggml-org/whisper.cpp/archive/refs/tags/v1.9.5.tar.gz
  URL_HASH SHA256=ff1a9053feb509ff9d7729703355541ae9690073a6b1c40eb692c962e0dc1720
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(whisper)

add_executable(argo-speak speak.cc sha256.cc)
target_link_libraries(argo-speak PRIVATE whisper)
if(WIN32)
  target_compile_definitions(argo-speak PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
  target_compile_options(argo-speak PRIVATE /utf-8 /W4)
  # winmm: the microphone (waveIn); winhttp: the model's one download.
  target_link_libraries(argo-speak PRIVATE winmm winhttp)
endif()

# whisper.cpp's licence beside argo-speak.exe; the model's goes beside the model when it is downloaded.
add_custom_command(TARGET argo-speak POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy "${whisper_SOURCE_DIR}/LICENSE" "$<TARGET_FILE_DIR:argo-speak>/whisper.cpp-LICENSE.txt"
  VERBATIM)

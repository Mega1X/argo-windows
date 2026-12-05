# Argo for Windows.
#
#   scripts\fetch-cef.ps1                       # once: downloads CEF into third_party\cef
#   cmake -S . -B build -G "Visual Studio 17 2022" -A x64
#   cmake --build build --config Release        # build\Release\argo.exe
#
# Without CEF, only the decisions in src/core and their tests build:
#   cmake -S . -B build-core -DARGO_CORE_ONLY=ON && cmake --build build-core && ctest --test-dir build-core
cmake_minimum_required(VERSION 3.21)
project(argo LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# CEF links the C runtime statically (/MT); everything else here must match.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(ARGO_CORE_ONLY "Build only src/core and its tests, without CEF" OFF)

# ---- Core: decisions with no window and no engine, each with a test ----------

add_library(argo_core STATIC
  src/core/address.cc
  src/core/profile.cc
  src/core/start_page.cc
  src/core/tabs.cc
)
target_include_directories(argo_core PUBLIC src)

enable_testing()
add_executable(argo_core_tests tests/core_tests.cc)
target_link_libraries(argo_core_tests argo_core)
add_test(NAME core COMMAND argo_core_tests)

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
  src/shell/app.cc
  src/shell/app.h
  src/shell/browser_window.cc
  src/shell/browser_window.h
  src/shell/main.cc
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
  target_link_libraries(argo argo_core libcef_lib libcef_dll_wrapper ${CEF_STANDARD_LIBS})
  COPY_FILES(argo "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "${CEF_TARGET_OUT_DIR}")
  COPY_FILES(argo "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "${CEF_TARGET_OUT_DIR}")
  if(USE_SANDBOX)
    SET_LPAC_ACLS(argo)
  endif()
elseif(OS_LINUX)
  # For development only: the same window on Linux, without the sandbox.
  add_executable(argo ${ARGO_SHELL_SRCS})
  SET_EXECUTABLE_TARGET_PROPERTIES(argo)
  add_dependencies(argo libcef_dll_wrapper)
  target_link_libraries(argo argo_core libcef_lib libcef_dll_wrapper ${CEF_STANDARD_LIBS})
  set_target_properties(argo PROPERTIES INSTALL_RPATH "$ORIGIN" BUILD_WITH_INSTALL_RPATH TRUE)
  COPY_FILES(argo "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "${CEF_TARGET_OUT_DIR}")
  COPY_FILES(argo "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "${CEF_TARGET_OUT_DIR}")
else()
  message(FATAL_ERROR "Argo for Windows builds on Windows, and on Linux for development.")
endif()

PRINT_CEF_CONFIG()

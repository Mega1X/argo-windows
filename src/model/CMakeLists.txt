# argo-model.exe: Argo's door to Windows' on-device language model (Phi Silica, through the Windows App SDK's AI
# APIs). Windows lends the model only to a packaged app, so argo-model.exe carries the identity of a package with
# external location ("ArgoWindows", packaging/AppxManifest.xml) that it signs on the PC and registers itself when
# Max is turned on (argo-identity.exe --setup). Nothing here reaches the network: the model runs on the PC.
#
# Built with Argo on Windows, or on its own:
#   cmake -S src/model -B build-model -A x64 && cmake --build build-model --config Release
cmake_minimum_required(VERSION 3.21)
project(argo_model LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(NOT DEFINED ARGO_VERSION)
  set(ARGO_VERSION "dev")
endif()
# A package's version is four numbers: the release's three, then 0; a build from source is 0.0.1.0.
if(ARGO_VERSION MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)")
  set(ARGO_PACKAGE_VERSION "${CMAKE_MATCH_1}.${CMAKE_MATCH_2}.${CMAKE_MATCH_3}.0")
else()
  set(ARGO_PACKAGE_VERSION "0.0.1.0")
endif()

# The Windows App SDK pieces, from NuGet: the AI APIs' metadata, the runtime's framework package
# (which the identity package depends on and argo-model.exe installs), and C++/WinRT to project the APIs.
set(ARGO_WINAPPSDK_VERSION "2.7.2")
set(ARGO_CPPWINRT_VERSION "2.0.250303.1")
set(ARGO_NUGET_DIR "${CMAKE_BINARY_DIR}/nuget")
function(argo_nuget name version)
  string(TOLOWER "${name}" lower)
  set(dir "${ARGO_NUGET_DIR}/${lower}.${version}")
  if(NOT EXISTS "${dir}/.done")
    set(package "${ARGO_NUGET_DIR}/${lower}.${version}.nupkg")
    file(DOWNLOAD "https://api.nuget.org/v3-flatcontainer/${lower}/${version}/${lower}.${version}.nupkg" "${package}"
         STATUS status TLS_VERIFY ON)
    list(GET status 0 code)
    if(NOT code EQUAL 0)
      message(FATAL_ERROR "Couldn't download ${name} ${version}: ${status}")
    endif()
    file(ARCHIVE_EXTRACT INPUT "${package}" DESTINATION "${dir}")
    file(WRITE "${dir}/.done" "")
  endif()
  set(${name}_DIR "${dir}" PARENT_SCOPE)
endfunction()
argo_nuget(Microsoft.WindowsAppSDK.AI ${ARGO_WINAPPSDK_VERSION})
argo_nuget(Microsoft.WindowsAppSDK.Runtime ${ARGO_WINAPPSDK_VERSION})
argo_nuget(Microsoft.Windows.CppWinRT ${ARGO_CPPWINRT_VERSION})

# C++/WinRT headers for Windows (the SDK this build uses) and the Windows App SDK's AI APIs.
set(ARGO_WINRT_DIR "${CMAKE_BINARY_DIR}/winrt")
if(CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION)
  set(ARGO_WINRT_SDK "${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}")
else()
  set(ARGO_WINRT_SDK "sdk")
endif()
if(NOT EXISTS "${ARGO_WINRT_DIR}/winrt/Microsoft.Windows.AI.Text.h")
  execute_process(
    COMMAND "${Microsoft.Windows.CppWinRT_DIR}/bin/cppwinrt.exe"
            -input "${ARGO_WINRT_SDK}"
            -input "${Microsoft.WindowsAppSDK.AI_DIR}/metadata"
            -output "${ARGO_WINRT_DIR}"
    RESULT_VARIABLE projected)
  if(NOT projected EQUAL 0)
    message(FATAL_ERROR "cppwinrt couldn't project the Windows App SDK's APIs (${projected})")
  endif()
endif()

configure_file(argo-model.manifest.in "${CMAKE_CURRENT_BINARY_DIR}/argo-model.manifest" @ONLY)
add_executable(argo-model model.cc signing.cc "${CMAKE_CURRENT_BINARY_DIR}/argo-model.manifest")
target_include_directories(argo-model PRIVATE "${ARGO_WINRT_DIR}")
target_compile_definitions(argo-model PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE
                                              ARGO_PACKAGE_VERSION=L"${ARGO_PACKAGE_VERSION}")
target_compile_options(argo-model PRIVATE /EHsc /permissive- /bigobj /utf-8 /W4)
target_link_libraries(argo-model PRIVATE windowsapp crypt32 ncrypt ole32 shell32)

# argo-identity.exe: the same program without the package's name in its manifest, which sets up, updates and removes
# the package. A program that has the identity can't: Windows doesn't update a package that is running.
add_executable(argo-identity model.cc signing.cc)
target_include_directories(argo-identity PRIVATE "${ARGO_WINRT_DIR}")
target_compile_definitions(argo-identity PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE
                                                 ARGO_PACKAGE_VERSION=L"${ARGO_PACKAGE_VERSION}")
target_compile_options(argo-identity PRIVATE /EHsc /permissive- /bigobj /utf-8 /W4)
target_link_libraries(argo-identity PRIVATE windowsapp crypt32 ncrypt ole32 shell32)
add_dependencies(argo-model argo-identity)

# Beside argo-model.exe, in model\: the identity package (unsigned: each PC signs it with a key of its own) and the
# Windows App Runtime's framework package for x64.
find_program(ARGO_MAKEAPPX makeappx
  HINTS "$ENV{WindowsSdkVerBinPath}/x64"
        "C:/Program Files (x86)/Windows Kits/10/bin/${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}/x64")
if(NOT ARGO_MAKEAPPX)
  file(GLOB ARGO_MAKEAPPX_FOUND "C:/Program Files (x86)/Windows Kits/10/bin/*/x64/makeappx.exe")
  list(SORT ARGO_MAKEAPPX_FOUND)
  list(POP_BACK ARGO_MAKEAPPX_FOUND ARGO_MAKEAPPX)
endif()
if(NOT ARGO_MAKEAPPX)
  message(FATAL_ERROR "makeappx.exe (Windows SDK) not found")
endif()
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/../../packaging/AppxManifest.xml.in"
               "${CMAKE_CURRENT_BINARY_DIR}/package/AppxManifest.xml" @ONLY)
add_custom_command(TARGET argo-model POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:argo-model>/model"
  COMMAND "${ARGO_MAKEAPPX}" pack /o /nv /d "${CMAKE_CURRENT_BINARY_DIR}/package"
          /p "$<TARGET_FILE_DIR:argo-model>/model/argo-identity.msix"
  COMMAND ${CMAKE_COMMAND} -E copy
          "${Microsoft.WindowsAppSDK.Runtime_DIR}/tools/MSIX/win10-x64/Microsoft.WindowsAppRuntime.2.msix"
          "$<TARGET_FILE_DIR:argo-model>/model/Microsoft.WindowsAppRuntime.2.msix"
  COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/../../resources/win/argo.png"
          "$<TARGET_FILE_DIR:argo-model>/argo.png"
  VERBATIM)

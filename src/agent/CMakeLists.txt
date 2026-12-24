# argo-mcp.exe: the bridge an agent starts to use Argo's tabs (argo_mcp.cc), beside argo.exe.
cmake_minimum_required(VERSION 3.21)
project(argo_mcp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_executable(argo-mcp argo_mcp.cc)
target_compile_definitions(argo-mcp PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
target_compile_options(argo-mcp PRIVATE /utf-8 /W4)

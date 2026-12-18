cmake_minimum_required(VERSION 3.20)
project(WinPanel VERSION 1.2.2 LANGUAGES CXX RC)
if(NOT WIN32)
    message(FATAL_ERROR "WinPanel requires Windows.")
endif()
include(cmake/WBVersion.cmake)
find_program(DOTNET dotnet REQUIRED)
add_executable(WinPanel WIN32 src/windows/finalmouse_monitor.cpp
    src/drivers/finalmouse.cpp src/hid.cpp src/battery_history.cpp src/widget.cpp res/app.rc)
target_compile_features(WinPanel PRIVATE cxx_std_17)
target_include_directories(WinPanel PRIVATE res build)
target_compile_definitions(WinPanel PRIVATE UNICODE _UNICODE NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(WinPanel PRIVATE hid setupapi ole32 oleaut32 comctl32 gdi32 dwmapi)
if(MINGW)
    target_link_options(WinPanel PRIVATE -municode -static -s -Wl,--gc-sections)
elseif(MSVC)
    target_compile_options(WinPanel PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/utf-8>")
endif()
add_custom_target(History ALL
    COMMAND "${DOTNET}" publish "${CMAKE_CURRENT_SOURCE_DIR}/src/windows/History/WinPanel.History.csproj"
            -c Release "-p:Version=${WB_VERSION}" -o "$<TARGET_FILE_DIR:WinPanel>/History"
    VERBATIM)

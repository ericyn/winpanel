cmake_minimum_required(VERSION 3.20)
project(BatteryMonitor VERSION 1.0.4 LANGUAGES CXX RC)
if(NOT WIN32)
    message(FATAL_ERROR "Battery Monitor requires Windows.")
endif()
include(cmake/WBVersion.cmake)
find_program(DOTNET dotnet REQUIRED)
add_executable(BatteryMonitor WIN32 src/windows/finalmouse_monitor.cpp
    src/drivers/finalmouse.cpp src/hid.cpp src/battery_history.cpp src/widget.cpp res/app.rc)
target_compile_features(BatteryMonitor PRIVATE cxx_std_17)
target_include_directories(BatteryMonitor PRIVATE res build)
target_compile_definitions(BatteryMonitor PRIVATE UNICODE _UNICODE NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00)
target_link_libraries(BatteryMonitor PRIVATE hid setupapi ole32 oleaut32 comctl32 gdi32 dwmapi)
if(MINGW)
    target_link_options(BatteryMonitor PRIVATE -municode -static -s -Wl,--gc-sections)
elseif(MSVC)
    target_compile_options(BatteryMonitor PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/utf-8>")
endif()
add_custom_target(History ALL
    COMMAND "${DOTNET}" publish "${CMAKE_CURRENT_SOURCE_DIR}/src/windows/History/BatteryMonitor.History.csproj"
            -c Release "-p:Version=${WB_VERSION}" -o "$<TARGET_FILE_DIR:BatteryMonitor>/History"
    VERBATIM)

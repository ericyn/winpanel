# Windows x64. Run from an MSYS2 MinGW64 or UCRT64 shell with .NET 10 on PATH.
CXX ?= g++
WINDRES ?= windres
VERSION ?= 0.0.0
CHANNEL ?= dev
CXXFLAGS ?= -std=c++17 -Os -Wall -Wno-missing-field-initializers -ffunction-sections -fdata-sections -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00
LIBS := -lhid -lsetupapi -lole32 -loleaut32 -lcomctl32 -lgdi32 -ldwmapi
SRC := src/windows/finalmouse_monitor.cpp src/drivers/finalmouse.cpp src/hid.cpp src/battery_history.cpp src/widget.cpp
OBJ := $(patsubst src/%.cpp,build/%.o,$(SRC))
TESTS := alert_rules history_model runtime_estimate strip_place finalmouse_driver
BINS := $(addprefix build/,$(addsuffix _test.exe,$(TESTS)))

.PHONY: all history test test-ui FORCE
all: BatteryMonitor.exe history

history:
	dotnet publish src/windows/History/BatteryMonitor.History.csproj -c Release -o History

BatteryMonitor.exe: $(OBJ) build/mouse_res.o
	$(CXX) -municode -mwindows -static -s -Wl,--gc-sections $^ -o $@ $(LIBS)

build/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -municode -MMD -MP -c $< -o $@

-include $(OBJ:.o=.d)

build/version.h: scripts/generate-version.ps1 FORCE
	powershell.exe -NoProfile -ExecutionPolicy Bypass -File $< -Version "$(VERSION)" -Channel "$(CHANNEL)"

build/mouse_res.o: res/app.rc res/app.manifest res/battery-monitor.ico build/version.h
	$(WINDRES) -i $< -o $@ --include-dir res --include-dir build

build/finalmouse_driver_test.exe: src/drivers/finalmouse.cpp
build/%_test.exe: tests/%_test.cpp $(wildcard src/*.h src/drivers/*.h)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -static $(filter %.cpp,$^) -o $@

test: $(BINS)
	@set -e; for test in $^; do ./$$test; done

# Requires the Windows App Runtime and a Windows session. Uses no hardware.
test-ui: all
	$(CXX) $(CXXFLAGS) -DUNICODE -D_UNICODE -static tests/mouse_history_test.cpp build/battery_history.o build/mouse_res.o -o build/mouse_history_test.exe
	$(CXX) $(CXXFLAGS) -DUNICODE -D_UNICODE -static tests/taskbar_test.cpp build/mouse_res.o -o build/taskbar_test.exe $(LIBS)
	./build/taskbar_test.exe
	./History/BatteryMonitor.History.exe --test
	./build/mouse_history_test.exe

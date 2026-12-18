#include "battery_history.h"
#include "history_model.h"
#include "runtime_estimate.h"

#include <algorithm>
#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

namespace battery_history {
namespace {

Store g_store;
bool g_inMemory = false;
std::wstring g_file;
constexpr DWORD kMaxFileBytes = 4 * 1024 * 1024;
constexpr DWORD kCompactAfterBytes = 1024 * 1024;

int64_t UtcNow() { return static_cast<int64_t>(std::time(nullptr)); }

std::vector<Reading> ReadingsFor(const std::wstring& key, int64_t since, int64_t now) {
    return g_store.For<Reading>(key, since, now);
}

RuntimeEstimate ForecastFor(const std::wstring& key) {
    const int64_t now = UtcNow();
    return EstimateSortedRuntime(g_store.For<Reading>(key, now - kRetentionSeconds, now), now);
}

// Plain ASCII rows only, with a hex-encoded device key. No telemetry is uploaded.
std::wstring HistoryPath() {
    wchar_t appdata[MAX_PATH] = {};
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", appdata, MAX_PATH);
    if (!n || n >= MAX_PATH) return {};
    std::wstring folder = std::wstring(appdata) + L"\\WirelessBattery";
    if (!CreateDirectoryW(folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return {};
    return folder + L"\\battery_history.tsv";
}

bool WriteAll(HANDLE file, const std::string& data) {
    size_t offset = 0;
    while (offset < data.size()) {
        DWORD written = 0;
        DWORD count = static_cast<DWORD>(std::min<size_t>(data.size() - offset, 1 << 20));
        if (!WriteFile(file, data.data() + offset, count, &written, nullptr) || !written) return false;
        offset += written;
    }
    return true;
}

bool Rewrite() {
    if (g_file.empty()) return false;
    // Bound the on-disk file even if device keys are unusually long.
    std::string bytes = g_store.Serialize();
    while (bytes.size() > 2 * 1024 * 1024 && !g_store.samples.empty()) {
        const size_t drop = std::max<size_t>(1, g_store.samples.size() / 8);
        g_store.samples.erase(g_store.samples.begin(), g_store.samples.begin() + drop);
        bytes = g_store.Serialize();
    }
    const std::wstring temp = g_file + L".tmp";
    HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    const bool ok = WriteAll(file, bytes) && FlushFileBuffers(file);
    CloseHandle(file);
    if (!ok || !MoveFileExW(temp.c_str(), g_file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(temp.c_str());
        return false;
    }
    return true;
}

void Append(const Sample& s) {
    if (g_file.empty()) return;
    const std::string line = Encode(s);
    HANDLE file = CreateFileW(g_file.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
                              OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    const bool ok = WriteAll(file, line);
    LARGE_INTEGER size{};
    const bool compact = ok && GetFileSizeEx(file, &size) && size.QuadPart > kCompactAfterBytes;
    CloseHandle(file);
    if (compact) Rewrite();
}

void Load() {
    if (g_file.empty()) return;
    HANDLE file = CreateFileW(g_file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return; // first run
    LARGE_INTEGER length{};
    if (!GetFileSizeEx(file, &length) || length.QuadPart < 0 || length.QuadPart > kMaxFileBytes) {
        CloseHandle(file); g_file.clear(); return; // leave an unexpectedly large file untouched
    }
    std::string data(static_cast<size_t>(length.QuadPart), '\0');
    size_t offset = 0;
    bool ok = true;
    while (offset < data.size()) {
        DWORD got = 0;
        DWORD count = static_cast<DWORD>(std::min<size_t>(data.size()-offset, 1 << 20));
        if (!ReadFile(file, &data[offset], count, &got, nullptr) || !got) { ok = false; break; }
        offset += got;
    }
    CloseHandle(file);
    if (!ok) return;
    g_store.Load(data, UtcNow());
    if (data != g_store.Serialize()) Rewrite(); // remove expired/malformed/incomplete records at startup
}

std::wstring FormatRemaining(double hours) {
    // Rounded whole hours. Avoid giving a minute-accurate forecast from integer battery percentages.
    const int total = static_cast<int>(std::round(hours));
    const int days = total / 24;
    const int hrs = total % 24;
    if (total == 0) return L"<1 h";
    return (days ? L"~" + std::to_wstring(days) + L" d " : L"~") + std::to_wstring(hrs) + L" h";
}

} // namespace

void Initialize(bool inMemory) {
    g_inMemory = inMemory;
    g_store = Store{};
    g_file.clear();
    if (!inMemory) {
        g_file = HistoryPath();
        Load();
    }
}

bool ClearDevice(const std::wstring& key) {
    if (g_inMemory) return true;
    bool any = false;
    for (const auto& s : g_store.samples) any |= s.key == key;
    if (!any) return true;
    Store before = g_store;
    g_store.Clear(key);
    if (!Rewrite()) {
        g_store = std::move(before);
        return false;
    }
    return true;
}

void Observe(const std::wstring& key, int percent, bool charging) {
    if (g_inMemory) return;
    Sample s{key, UtcNow(), percent, charging};
    if (g_store.Record(s)) {
        Append(s);
    }
}

double HoursRemaining(const std::wstring& key) {
    if (key.empty()) return -1;
    const RuntimeEstimate forecast = ForecastFor(key);
    return forecast.state == RuntimeState::Ready ? forecast.hoursRemaining : -1;
}

std::wstring FormatHours(double hours) { return FormatRemaining(hours); }

std::vector<Point> Recent(const std::wstring& key, int hours) {
    std::vector<Point> out;
    if (key.empty() || hours <= 0) return out;
    const int64_t now = UtcNow();
    const auto points = ReadingsFor(key, now - static_cast<int64_t>(hours) * 3600, now);
    out.reserve(points.size());
    for (const auto& s : points)
        out.push_back({s.timestamp - now, s.percent, s.charging});
    return out;
}

const Store& GetStore() { return g_store; }

} // namespace battery_history
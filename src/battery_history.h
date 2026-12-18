#pragma once
#include <windows.h>
#include "history_model.h"

namespace battery_history {
void Initialize(bool inMemory);
void Observe(const std::wstring& key, int percent, bool charging);
const Store& GetStore();
bool ClearDevice(const std::wstring& key);
double HoursRemaining(const std::wstring& key);
std::wstring FormatHours(double hours);
struct Point { long long secondsAgo; int percent; bool charging; };
std::vector<Point> Recent(const std::wstring& key, int hours);
} // namespace battery_history

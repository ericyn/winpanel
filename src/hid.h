#pragma once
#include <windows.h>
extern "C" {
#include <hidsdi.h>
#include <hidpi.h>
}
#include <string>
#include <vector>

struct HidColl {
    std::wstring path;
    USHORT vid = 0, pid = 0;
    HIDP_CAPS caps{};
    USHORT page() const { return caps.UsagePage; }
    USHORT usage() const { return caps.Usage; }
    USHORT inLen() const { return caps.InputReportByteLength; }
    USHORT outLen() const { return caps.OutputReportByteLength; }
};

std::vector<HidColl> EnumHidForVendor(USHORT vendor);
std::wstring Hex4(USHORT value);

class HidDev {
public:
    HidDev() = default;
    ~HidDev() { Close(); }
    HidDev(const HidDev&) = delete;
    HidDev& operator=(const HidDev&) = delete;
    bool Open(const HidColl& c);
    void Close();
    bool ok() const { return h_ != INVALID_HANDLE_VALUE; }
    bool Write(const std::vector<BYTE>& data, int timeoutMs = 500);
    int Read(std::vector<BYTE>& buf, int timeoutMs);
private:
    HANDLE h_ = INVALID_HANDLE_VALUE;
    HidColl c_;
};

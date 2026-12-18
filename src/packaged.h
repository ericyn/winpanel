#pragma once
// Windows manages startup for packaged installations.
#include <windows.h>

namespace packaged {

inline bool IsPackaged() {
    static const int cached = [] {
        // GetCurrentPackageFullName: Windows 8+, in kernel32. Looked up so no newer import library is needed.
        using Fn = LONG(WINAPI*)(UINT32*, PWSTR);
        auto fn = reinterpret_cast<Fn>(reinterpret_cast<void*>(
            GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetCurrentPackageFullName")));
        if (!fn) return 0;
        UINT32 length = 0;
        // ERROR_INSUFFICIENT_BUFFER (122): there is a package name; APPMODEL_ERROR_NO_PACKAGE (15700): none.
        return fn(&length, nullptr) == ERROR_INSUFFICIENT_BUFFER ? 1 : 0;
    }();
    return cached != 0;
}

}  // namespace packaged

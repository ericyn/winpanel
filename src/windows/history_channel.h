#pragma once
#include <windows.h>
#include <cstddef>
#include <string>
#include <vector>

// The window inherits a private, page-backed mailbox, a mutex, a wake event
// and a wait-only reference to the monitor. No disk files or polling thread.
namespace history_ipc {
template<class Mailbox>
struct Channel {
    Channel() = default;
    Channel(const Channel&) = delete;
    Channel& operator=(const Channel&) = delete;
    HANDLE mapping{}, mutex{}, wake{}, peer{};
    Mailbox* box{};
    DWORD pid{};

    void Reset() {
        if (box) UnmapViewOfFile(box);
        box = nullptr;
        for (HANDLE h : {mapping, mutex, wake, peer}) if (h) CloseHandle(h);
        mapping = mutex = wake = peer = nullptr;
        pid = 0;
    }
    ~Channel() { Reset(); }

    bool Map() {
        box = static_cast<Mailbox*>(MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, sizeof(Mailbox)));
        return box != nullptr;
    }
    struct Lock {
        HANDLE mutex;
        DWORD status;
        explicit Lock(const Channel& c) : mutex(c.mutex), status(WaitForSingleObject(mutex, 500)) {}
        Lock(const Lock&) = delete;
        Lock& operator=(const Lock&) = delete;
        explicit operator bool() const { return status == WAIT_OBJECT_0; }
        ~Lock() {
            if (status == WAIT_OBJECT_0 || status == WAIT_ABANDONED) ReleaseMutex(mutex);
        }
    };

    bool Launch(const wchar_t* relative, const wchar_t* flag) {
        auto& c = *this;
        SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
        c.mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE | SEC_RESERVE, 0, sizeof(Mailbox), nullptr);
        c.mutex = CreateMutexW(&sa, FALSE, nullptr);
        c.wake = CreateEventW(&sa, FALSE, FALSE, nullptr);
        if (!c.mapping || !c.mutex || !c.wake || !c.Map() ||
            !VirtualAlloc(c.box, offsetof(Mailbox, data), MEM_COMMIT, PAGE_READWRITE)) return false;
        wchar_t path[32768]{};
        DWORD len = GetModuleFileNameW(nullptr, path, 32768);
        if (!len || len >= 32768) return false;
        std::wstring exe(path, len);
        if (*relative) exe = exe.substr(0, exe.rfind(L'\\') + 1) + relative;
        // Give the child only these handles, including a wait-only reference to us.
        HANDLE handles[] = {c.mapping, c.mutex, c.wake, nullptr};
        HANDLE self = GetCurrentProcess();
        if (!DuplicateHandle(self, self, self, &handles[3], SYNCHRONIZE, TRUE, 0)) return false;
        std::wstring command = L"\"" + exe + L"\" " + flag;
        for (HANDLE h : handles) command += L" " + std::to_wstring(reinterpret_cast<UINT_PTR>(h));

        STARTUPINFOEXW si{};
        si.StartupInfo.cb = sizeof(si);
        SIZE_T bytes = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &bytes);
        std::vector<unsigned char> storage(bytes);
        si.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
        PROCESS_INFORMATION pi{};
        if (InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &bytes)) {
            if (UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                          handles, sizeof(handles), nullptr, nullptr))
                CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, TRUE, EXTENDED_STARTUPINFO_PRESENT,
                               nullptr, nullptr, &si.StartupInfo, &pi);
            DeleteProcThreadAttributeList(si.lpAttributeList);
        }
        for (HANDLE h : handles) SetHandleInformation(h, HANDLE_FLAG_INHERIT, 0);
        CloseHandle(handles[3]);
        if (!pi.hProcess) return false;
        CloseHandle(pi.hThread);
        c.peer = pi.hProcess;
        c.pid = pi.dwProcessId;
        return true;
    }
};
} // namespace history_ipc

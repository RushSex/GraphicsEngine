#pragma once
#include <windows.h>
#include <wrl/client.h>
#include <d3d12.h>
#include <d3dcompiler.h>
#include <stdexcept>
#include <cstdio>
#ifndef __ID3D12InfoQueue1_INTERFACE_DEFINED__
#include <d3d12sdklayers.h>
#endif
#include <filesystem>
#include <fstream>
#include <mutex>
#include <atomic>

namespace ge::dx12 {
using Microsoft::WRL::ComPtr;

namespace diagnostics {
inline std::atomic_bool failed{false};

inline void log(const char* message, const bool reset = false) noexcept {
    try {
        static std::mutex guard;
        std::lock_guard lock(guard);
        wchar_t exe[32768]{};
        if (!GetModuleFileNameW(nullptr, exe, 32768)) {
            return;
        }
        const auto path = std::filesystem::path(exe).parent_path() / L"dx12.log";
        std::ofstream out(path, reset ? std::ios::trunc : std::ios::app);
        out << message << '\n';
    } catch (...) {
    }
}
#ifdef __ID3D12InfoQueue1_INTERFACE_DEFINED__
inline void CALLBACK
record(D3D12_MESSAGE_CATEGORY, const D3D12_MESSAGE_SEVERITY severity, const D3D12_MESSAGE_ID id, const LPCSTR text, void*) {
    if (severity > D3D12_MESSAGE_SEVERITY_WARNING) {
        return;
    }
    if (severity <= D3D12_MESSAGE_SEVERITY_ERROR) {
        failed = true;
    }
    char header[100];
    std::snprintf(header,
                  sizeof header,
                  "D3D12 %s #%d",
                  severity == D3D12_MESSAGE_SEVERITY_WARNING ? "WARNING" : "ERROR",
                  static_cast<int>(id));
    log(header);
    log(text ? text : "(no description)");
}
#endif
inline void attach(ID3D12Device* device) {
#ifdef __ID3D12InfoQueue1_INTERFACE_DEFINED__
    ComPtr<ID3D12InfoQueue1> info;
    DWORD cookie = 0;
    // Static callback has no per-renderer context and lives until device destruction.
    if (SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(&info))) &&
        SUCCEEDED(
            info->RegisterMessageCallback(record, D3D12_MESSAGE_CALLBACK_FLAG_NONE, nullptr, &cookie))) {
        log("D3D12 message capture enabled");
        return;
    }
#endif
    log("D3D12 message capture unavailable. Check Visual Studio Debug Output.");
}
} // namespace diagnostics

inline void checkResult(const char* call, const HRESULT hr, ID3DBlob* errors = nullptr) {
    if (SUCCEEDED(hr)) {
        return;
    }
    diagnostics::log(call);
    if (errors) {
        diagnostics::log(static_cast<const char*>(errors->GetBufferPointer()));
    }
    if (errors) {
        throw std::runtime_error(static_cast<const char*>(errors->GetBufferPointer()));
    }
    char message[512];
    std::snprintf(message, sizeof message, "%s\nDirectX error 0x%08X", call, static_cast<unsigned>(hr));
    diagnostics::log(message);
    throw std::runtime_error(message);
}
} // namespace ge::dx12

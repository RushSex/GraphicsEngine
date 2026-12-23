#pragma once
#include "Graphics/DirectX12/Diagnostics.hpp"
#include <dxgi1_6.h>

namespace ge::dx12 {
inline void createHardwareDevice(ComPtr<IDXGIFactory4>& factory, ComPtr<ID3D12Device>& device) {
    bool validate = GetEnvironmentVariableW(L"GE_DX12_TEST", nullptr, 0) > 0 ||
                    GetEnvironmentVariableW(L"GE_VALIDATE", nullptr, 0) > 0;
#ifndef NDEBUG
    validate = true;
#endif
    if (validate) {
        ComPtr<ID3D12Debug> debug;
        if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug)))) {
            debug->EnableDebugLayer();
            diagnostics::log("Debug layer active");
        } else {
            diagnostics::log("Debug layer unavailable");
        }
    }
    checkResult("CreateDXGIFactory1", CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
    for (UINT i = 0;; ++i) {
        ComPtr<IDXGIAdapter1> adapter;
        const HRESULT hr = factory->EnumAdapters1(i, &adapter);
        if (hr == DXGI_ERROR_NOT_FOUND) {
            break;
        }
        checkResult("EnumAdapters1", hr);
        DXGI_ADAPTER_DESC1 desc{};
        checkResult("GetDesc1", adapter->GetDesc1(&desc));
        if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) {
            continue;
        }
        if (SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device)))) {
            OutputDebugStringW(desc.Description);
            return;
        }
    }
    throw std::runtime_error("No hardware DirectX 12 adapter available.");
}

struct FenceEvent {
    HANDLE value = CreateEventW(nullptr, FALSE, FALSE, nullptr);

    FenceEvent() {
        if (!value) {
            throw std::runtime_error("CreateEvent failed");
        }
    }

    FenceEvent(const FenceEvent&) = delete;
    FenceEvent& operator=(const FenceEvent&) = delete;

    ~FenceEvent() {
        CloseHandle(value);
    }
};
} // namespace ge::dx12

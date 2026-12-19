#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "launcher/Platform.hpp"
#include "launcher/Screen.hpp"
#include "rendering/ui/Canvas.hpp"
#include "rendering/ui/Icons.hpp"
#include "rendering/ui/Language.hpp"
#include "rendering/ui/Preferences.hpp"

#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>

#include <imgui.h>
#include <imgui_impl_dx12.h>
#include <imgui_impl_win32.h>

#include <array>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

namespace {

using Microsoft::WRL::ComPtr;
using namespace cortisol;

constexpr UINT kBufferCount = 2;
constexpr UINT kSrvCount = 64;

struct Graphics {
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<IDXGISwapChain3> swap_chain;
    ComPtr<ID3D12DescriptorHeap> rtv_heap;
    ComPtr<ID3D12DescriptorHeap> srv_heap;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> list;
    ComPtr<ID3D12Fence> fence;
    HANDLE fence_event = nullptr;
    UINT64 fence_value = 0;
    std::array<ComPtr<ID3D12Resource>, kBufferCount> buffers;
    std::array<D3D12_CPU_DESCRIPTOR_HANDLE, kBufferCount> rtvs{};
    UINT srv_next = 0;
};

Graphics graphics;

void wait_idle() {
    graphics.queue->Signal(graphics.fence.Get(), ++graphics.fence_value);
    if (graphics.fence->GetCompletedValue() < graphics.fence_value) {
        graphics.fence->SetEventOnCompletion(graphics.fence_value, graphics.fence_event);
        WaitForSingleObject(graphics.fence_event, INFINITE);
    }
}

void create_targets() {
    const UINT size = graphics.device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    D3D12_CPU_DESCRIPTOR_HANDLE handle = graphics.rtv_heap->GetCPUDescriptorHandleForHeapStart();
    for (UINT index = 0; index < kBufferCount; ++index) {
        graphics.swap_chain->GetBuffer(index, IID_PPV_ARGS(&graphics.buffers[index]));
        graphics.device->CreateRenderTargetView(graphics.buffers[index].Get(), nullptr, handle);
        graphics.rtvs[index] = handle;
        handle.ptr += size;
    }
}

bool create_graphics(HWND window) {
    ComPtr<IDXGIFactory4> factory;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) ||
        FAILED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&graphics.device)))) {
        return false;
    }

    D3D12_COMMAND_QUEUE_DESC queue_desc{};
    D3D12_DESCRIPTOR_HEAP_DESC rtv_desc{D3D12_DESCRIPTOR_HEAP_TYPE_RTV, kBufferCount, D3D12_DESCRIPTOR_HEAP_FLAG_NONE,
                                        0};
    D3D12_DESCRIPTOR_HEAP_DESC srv_desc{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, kSrvCount,
                                        D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0};
    if (FAILED(graphics.device->CreateCommandQueue(&queue_desc, IID_PPV_ARGS(&graphics.queue))) ||
        FAILED(graphics.device->CreateDescriptorHeap(&rtv_desc, IID_PPV_ARGS(&graphics.rtv_heap))) ||
        FAILED(graphics.device->CreateDescriptorHeap(&srv_desc, IID_PPV_ARGS(&graphics.srv_heap))) ||
        FAILED(graphics.device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                                                       IID_PPV_ARGS(&graphics.allocator))) ||
        FAILED(graphics.device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, graphics.allocator.Get(), nullptr,
                                                  IID_PPV_ARGS(&graphics.list))) ||
        FAILED(graphics.list->Close()) ||
        FAILED(graphics.device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&graphics.fence)))) {
        return false;
    }
    graphics.fence_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);

    DXGI_SWAP_CHAIN_DESC1 swap_desc{};
    swap_desc.BufferCount = kBufferCount;
    swap_desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    swap_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swap_desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    swap_desc.SampleDesc.Count = 1;
    ComPtr<IDXGISwapChain1> swap_chain;
    if (FAILED(
            factory->CreateSwapChainForHwnd(graphics.queue.Get(), window, &swap_desc, nullptr, nullptr, &swap_chain)) ||
        FAILED(swap_chain.As(&graphics.swap_chain))) {
        return false;
    }
    create_targets();
    return true;
}

void render_frame() {
    ImGui_ImplDX12_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    launcher::screen::render();
    ImGui::Render();

    const UINT index = graphics.swap_chain->GetCurrentBackBufferIndex();
    graphics.allocator->Reset();
    graphics.list->Reset(graphics.allocator.Get(), nullptr);
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = graphics.buffers[index].Get();
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
    graphics.list->ResourceBarrier(1, &barrier);
    constexpr float clear[] = {0.1F, 0.098F, 0.1F, 1.0F};
    graphics.list->ClearRenderTargetView(graphics.rtvs[index], clear, 0, nullptr);
    graphics.list->OMSetRenderTargets(1, &graphics.rtvs[index], FALSE, nullptr);
    ID3D12DescriptorHeap* heaps[] = {graphics.srv_heap.Get()};
    graphics.list->SetDescriptorHeaps(1, heaps);
    ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), graphics.list.Get());
    std::swap(barrier.Transition.StateBefore, barrier.Transition.StateAfter);
    graphics.list->ResourceBarrier(1, &barrier);
    graphics.list->Close();
    ID3D12CommandList* lists[] = {graphics.list.Get()};
    graphics.queue->ExecuteCommandLists(1, lists);
    graphics.swap_chain->Present(1, 0);
    wait_idle();
}

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    if (ImGui_ImplWin32_WndProcHandler(window, message, wparam, lparam)) {
        return 1;
    }
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    ImGui_ImplWin32_EnableDpiAwareness();
    const float dpi = ImGui_ImplWin32_GetDpiScaleForMonitor(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY));
    const float scale = 1.6F * dpi;
    const int width = static_cast<int>(launcher::screen::size.x * scale);
    const int height = static_cast<int>(launcher::screen::size.y * scale);

    WNDCLASSEXW window_class{};
    window_class.cbSize = sizeof(window_class);
    window_class.lpfnWndProc = window_proc;
    window_class.hInstance = instance;
    window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    window_class.lpszClassName = L"CortisolLauncher";
    RegisterClassExW(&window_class);

    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    HWND window = CreateWindowExW(WS_EX_APPWINDOW, window_class.lpszClassName, L"Cortisol", WS_POPUP | WS_MINIMIZEBOX,
                                  (work.left + work.right - width) / 2, (work.top + work.bottom - height) / 2, width,
                                  height, nullptr, nullptr, instance, nullptr);
    if (window == nullptr || !create_graphics(window)) {
        MessageBoxW(nullptr, L"Could not start Direct3D 12.", L"Cortisol", MB_ICONERROR);
        return 1;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    rendering::ui::canvas::load_fonts(io.Fonts);
    rendering::ui::icons::load(io.Fonts);
    rendering::ui::preferences::load();
    rendering::ui::language::load();
    ImGui_ImplWin32_Init(window);

    ImGui_ImplDX12_InitInfo info;
    info.Device = graphics.device.Get();
    info.CommandQueue = graphics.queue.Get();
    info.NumFramesInFlight = kBufferCount;
    info.RTVFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
    info.SrvDescriptorHeap = graphics.srv_heap.Get();
    info.SrvDescriptorAllocFn = [](ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE* cpu,
                                   D3D12_GPU_DESCRIPTOR_HANDLE* gpu) {
        const UINT size = graphics.device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        const UINT index = graphics.srv_next < kSrvCount ? graphics.srv_next++ : kSrvCount - 1;
        *cpu = graphics.srv_heap->GetCPUDescriptorHandleForHeapStart();
        *gpu = graphics.srv_heap->GetGPUDescriptorHandleForHeapStart();
        cpu->ptr += static_cast<SIZE_T>(index) * size;
        gpu->ptr += static_cast<UINT64>(index) * size;
    };
    info.SrvDescriptorFreeFn = [](ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE, D3D12_GPU_DESCRIPTOR_HANDLE) {
    };
    ImGui_ImplDX12_Init(&info);

    launcher::platform::attach(window);
    launcher::screen::init();
    ShowWindow(window, show);
    UpdateWindow(window);

    MSG message{};
    while (message.message != WM_QUIT) {
        if (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
            continue;
        }
        render_frame();
    }

    wait_idle();
    ImGui_ImplDX12_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    DestroyWindow(window);
    return 0;
}

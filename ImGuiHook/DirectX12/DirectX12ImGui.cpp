#include "DirectX12.h"
#include "DirectX12ImGui.h"

#include "../Directories/ImGui/imgui.h"
#include "../Directories/ImGui/imgui_impl_dx12.h"
#include "../Directories/ImGui/imgui_impl_win32.h"
#include "../Directories/Menu/Menu.h"

Menu menu = Menu();

bool ShowMenu = true;
bool ImGui_Initialised = false;

namespace Process {
	DWORD ID;
	HANDLE Handle;
	HWND Hwnd;
	HMODULE Module;
	WNDPROC WndProc;
	int WindowWidth;
	int WindowHeight;
	LPCSTR Title;
	LPCSTR ClassName;
	LPCSTR Path;
}

namespace DirectX12Interface {
	ID3D12Device* Device = nullptr;
	ID3D12DescriptorHeap* DescriptorHeapImGuiRender;
	ID3D12DescriptorHeap* DescriptorHeapBackBuffers;
	ID3D12GraphicsCommandList* CommandList;
	ID3D12CommandQueue* CommandQueue;

	ID3D12Fence* Fence = nullptr;
    UINT64 submitted = 0;
    bool disabled = false;
    struct _FrameContext {
        UINT64 fenceValue = 0;
		ID3D12CommandAllocator* CommandAllocator;

		D3D12_CPU_DESCRIPTOR_HANDLE DescriptorHandle;
	};

	uintx_t BuffersCounts = -1;
	_FrameContext* FrameContext;
}



extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
LRESULT APIENTRY WndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
	if (ShowMenu && ((uMsg >= WM_MOUSEFIRST && uMsg <= WM_MOUSELAST) || (uMsg >= WM_KEYFIRST && uMsg <= WM_KEYLAST))) {
		ImGui_ImplWin32_WndProcHandler(hwnd, uMsg, wParam, lParam);
		if (menu.isWindowHovered) {
			return true;
		}
		if (menu.isItemHovered) {
			return true;
		}
	}

	return CallWindowProc(Process::WndProc, hwnd, uMsg, wParam, lParam);
}

HRESULT APIENTRY MJPresent(IDXGISwapChain3* pSwapChain, UINT SyncInterval, UINT Flags) {
	if (!ImGui_Initialised) {
		if (SUCCEEDED(pSwapChain->GetDevice(__uuidof(ID3D12Device), (void**)&DirectX12Interface::Device))) {
			ImGui::CreateContext();

			ImGuiIO& io = ImGui::GetIO(); (void)io;
			ImGui::GetIO().WantCaptureMouse || ImGui::GetIO().WantTextInput || ImGui::GetIO().WantCaptureKeyboard;
			io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

			DXGI_SWAP_CHAIN_DESC Desc;
			pSwapChain->GetDesc(&Desc);
			Desc.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
			Desc.OutputWindow = Process::Hwnd;
			Desc.Windowed = ((GetWindowLongPtr(Process::Hwnd, GWL_STYLE) & WS_POPUP) != 0) ? false : true;


			DirectX12Interface::BuffersCounts = Desc.BufferCount;
			DirectX12Interface::FrameContext = new DirectX12Interface::_FrameContext[DirectX12Interface::BuffersCounts];

			D3D12_DESCRIPTOR_HEAP_DESC DescriptorImGuiRender = {};
			DescriptorImGuiRender.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
			DescriptorImGuiRender.NumDescriptors = DirectX12Interface::BuffersCounts;
			DescriptorImGuiRender.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;

			if (DirectX12Interface::Device->CreateDescriptorHeap(&DescriptorImGuiRender, IID_PPV_ARGS(&DirectX12Interface::DescriptorHeapImGuiRender)) != S_OK)
				return oPresent(pSwapChain, SyncInterval, Flags);

			if (FAILED(DirectX12Interface::Device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&DirectX12Interface::Fence))))
                return oPresent(pSwapChain, SyncInterval, Flags);
            for (UINT i = 0; i < Desc.BufferCount; ++i) {
                if (FAILED(DirectX12Interface::Device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                    IID_PPV_ARGS(&DirectX12Interface::FrameContext[i].CommandAllocator))))
                    return oPresent(pSwapChain, SyncInterval, Flags);
            }
            auto Allocator = DirectX12Interface::FrameContext[0].CommandAllocator;
            if (DirectX12Interface::Device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, Allocator, NULL, IID_PPV_ARGS(&DirectX12Interface::CommandList)) != S_OK ||
				DirectX12Interface::CommandList->Close() != S_OK)
				return oPresent(pSwapChain, SyncInterval, Flags);

			D3D12_DESCRIPTOR_HEAP_DESC DescriptorBackBuffers;
			DescriptorBackBuffers.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
			DescriptorBackBuffers.NumDescriptors = DirectX12Interface::BuffersCounts;
			DescriptorBackBuffers.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
			DescriptorBackBuffers.NodeMask = 1;

            if (FAILED(DirectX12Interface::Device->CreateDescriptorHeap(&DescriptorBackBuffers, IID_PPV_ARGS(&DirectX12Interface::DescriptorHeapBackBuffers))))
				return oPresent(pSwapChain, SyncInterval, Flags);

			auto RTVHandle = DirectX12Interface::DescriptorHeapBackBuffers->GetCPUDescriptorHandleForHeapStart();
			const auto RTVDescriptorSize = DirectX12Interface::Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

			for (size_t i = 0; i < DirectX12Interface::BuffersCounts; i++) {
				DirectX12Interface::FrameContext[i].DescriptorHandle = RTVHandle;
				RTVHandle.ptr += RTVDescriptorSize;
			}

			ImGui_ImplWin32_Init(Process::Hwnd);
			ImGui_ImplDX12_Init(DirectX12Interface::Device, DirectX12Interface::BuffersCounts, DXGI_FORMAT_R8G8B8A8_UNORM, DirectX12Interface::DescriptorHeapImGuiRender, DirectX12Interface::DescriptorHeapImGuiRender->GetCPUDescriptorHandleForHeapStart(), DirectX12Interface::DescriptorHeapImGuiRender->GetGPUDescriptorHandleForHeapStart());
			ImGui_ImplDX12_CreateDeviceObjects();
			ImGui::GetIO().ImeWindowHandle = Process::Hwnd;
			Process::WndProc = (WNDPROC)SetWindowLongPtr(Process::Hwnd, GWLP_WNDPROC, (__int3264)(LONG_PTR)WndProc);
            ImGui_Initialised = true;
        }
    }

    using namespace DirectX12Interface;
    if (!ImGui_Initialised || !CommandQueue || disabled)
        return oPresent(pSwapChain, SyncInterval, Flags);
    const UINT index = pSwapChain->GetCurrentBackBufferIndex();
    if (index >= BuffersCounts) return oPresent(pSwapChain, SyncInterval, Flags);
    auto& CurrentFrameContext = FrameContext[index];
    // Skip overlay work while the GPU still owns this allocator or ImGui frame.
    const UINT64 completed = Fence->GetCompletedValue();
    if (completed == UINT64_MAX || completed < CurrentFrameContext.fenceValue ||
        submitted - completed >= BuffersCounts)
        return oPresent(pSwapChain, SyncInterval, Flags);

    menu.Tick();
	if (menu.TogglePressed()) ShowMenu = !ShowMenu;
	ImGui_ImplDX12_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();
	//ImGui::GetIO().MouseDrawCursor = ShowMenu;
	if (ShowMenu == true) {
		//ImGui::ShowDemoWindow();
		menu.Render(NULL, "DirectX 12");
	}
	ImGui::EndFrame();

	ImGui::Render();
    if (!ImGui::GetDrawData()->TotalVtxCount || FAILED(CurrentFrameContext.CommandAllocator->Reset()) ||
        FAILED(CommandList->Reset(CurrentFrameContext.CommandAllocator, nullptr)))
        return oPresent(pSwapChain, SyncInterval, Flags);

    ID3D12Resource* backBuffer = nullptr;
    if (FAILED(pSwapChain->GetBuffer(index, IID_PPV_ARGS(&backBuffer)))) {
        CommandList->Close();
        return oPresent(pSwapChain, SyncInterval, Flags);
    }
    Device->CreateRenderTargetView(backBuffer, nullptr, CurrentFrameContext.DescriptorHandle);
    D3D12_RESOURCE_BARRIER Barrier;
	Barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	Barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
	Barrier.Transition.pResource = backBuffer;
	Barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
	Barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
	Barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;


	DirectX12Interface::CommandList->ResourceBarrier(1, &Barrier);
	DirectX12Interface::CommandList->OMSetRenderTargets(1, &CurrentFrameContext.DescriptorHandle, FALSE, nullptr);
	DirectX12Interface::CommandList->SetDescriptorHeaps(1, &DirectX12Interface::DescriptorHeapImGuiRender);

	ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), DirectX12Interface::CommandList);
	Barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
	Barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
	DirectX12Interface::CommandList->ResourceBarrier(1, &Barrier);
	backBuffer->Release(); // Swap chain owns the buffer until resize.
    if (FAILED(CommandList->Close())) return oPresent(pSwapChain, SyncInterval, Flags);
    ID3D12CommandList* lists[] = { CommandList };
    CommandQueue->ExecuteCommandLists(1, lists);
    CurrentFrameContext.fenceValue = ++submitted;
    if (FAILED(CommandQueue->Signal(Fence, submitted))) disabled = true;
    return oPresent(pSwapChain, SyncInterval, Flags);
}

void MJExecuteCommandLists(ID3D12CommandQueue* queue, UINT NumCommandLists, ID3D12CommandList* const* ppCommandLists) {
	if (!DirectX12Interface::CommandQueue && queue->GetDesc().Type == D3D12_COMMAND_LIST_TYPE_DIRECT) {
        queue->AddRef();
        DirectX12Interface::CommandQueue = queue;
    }

	oExecuteCommandLists(queue, NumCommandLists, ppCommandLists);
}

void APIENTRY MJDrawInstanced(ID3D12GraphicsCommandList* dCommandList, UINT VertexCountPerInstance, UINT InstanceCount, UINT StartVertexLocation, UINT StartInstanceLocation) {
	return oDrawInstanced(dCommandList, VertexCountPerInstance, InstanceCount, StartVertexLocation, StartInstanceLocation);
}

void APIENTRY MJDrawIndexedInstanced(ID3D12GraphicsCommandList* dCommandList, UINT IndexCountPerInstance, UINT InstanceCount, UINT StartIndexLocation, INT BaseVertexLocation, UINT StartInstanceLocation) {
	return oDrawIndexedInstanced(dCommandList, IndexCountPerInstance, InstanceCount, StartIndexLocation, BaseVertexLocation, StartInstanceLocation);
}

DWORD WINAPI MainThread(LPVOID lpParameter) {
	Log("MainThread started, waiting for menu key");
	while (!menu.TogglePressed()) {
		Sleep(1);
	}
	Log("Menu key detected, waiting for game window focus");
	bool WindowFocus = false;
	while (WindowFocus == false) {
		DWORD ForegroundWindowProcessID;
		GetWindowThreadProcessId(GetForegroundWindow(), &ForegroundWindowProcessID);
		if (GetCurrentProcessId() == ForegroundWindowProcessID) {

			Process::ID = GetCurrentProcessId();
			Process::Handle = GetCurrentProcess();
			Process::Hwnd = GetForegroundWindow();

			RECT TempRect;
			GetWindowRect(Process::Hwnd, &TempRect);
			Process::WindowWidth = TempRect.right - TempRect.left;
			Process::WindowHeight = TempRect.bottom - TempRect.top;

			char TempTitle[MAX_PATH] = {};
			GetWindowTextA(Process::Hwnd, TempTitle, sizeof(TempTitle));
			Process::Title = TempTitle;

			char TempClassName[MAX_PATH] = {};
			GetClassNameA(Process::Hwnd, TempClassName, sizeof(TempClassName));
			Process::ClassName = TempClassName;

			char TempPath[MAX_PATH] = {};
			GetModuleFileNameExA(Process::Handle, NULL, TempPath, sizeof(TempPath));
			Process::Path = TempPath;

			Log("Window focus acquired: hwnd=0x%p title=\"%s\" class=\"%s\"", (void*)Process::Hwnd, TempTitle, TempClassName);
			WindowFocus = true;
		}
	}
	bool InitHook = false;
	while (InitHook == false) {
		if (DirectX12::Init() == true) {
			Log("DirectX12::Init() succeeded, installing hooks");
			bool h1 = CreateHook(54,  (void**)&oExecuteCommandLists,    MJExecuteCommandLists);
			bool h2 = CreateHook(140, (void**)&oPresent,                 MJPresent);
			bool h3 = CreateHook(84,  (void**)&oDrawInstanced,           MJDrawInstanced);
			bool h4 = CreateHook(85,  (void**)&oDrawIndexedInstanced,    MJDrawIndexedInstanced);
			Log("Hooks installed: ExecuteCommandLists=%d Present=%d DrawInstanced=%d DrawIndexedInstanced=%d", (int)h1, (int)h2, (int)h3, (int)h4);
			InitHook = true;
		} else {
			Log("DirectX12::Init() failed, retrying...");
			Sleep(100);
		}
	}
	return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD dwReason, LPVOID lpReserved) {
	switch (dwReason) {
	case DLL_PROCESS_ATTACH:
		DisableThreadLibraryCalls(hModule);
		gLogModule = hModule;
		gLogTag = "DX12";
		Log("DLL attached");
		if (ChecktDirectXVersion(DirectXVersion.D3D12) == true) {
			Log("D3D12 detected, starting MainThread");
			Process::Module = hModule;
			CreateThread(0, 0, MainThread, 0, 0, 0);
		} else {
			Log("ChecktDirectXVersion(D3D12) returned false — thread not started");
		}
		break;
	case DLL_PROCESS_DETACH:
		FreeLibraryAndExitThread(hModule, TRUE);
		DisableAll();
		break;
	case DLL_THREAD_ATTACH:
		break;
	case DLL_THREAD_DETACH:
		break;
	default:
		break;
	}
	return TRUE;
}
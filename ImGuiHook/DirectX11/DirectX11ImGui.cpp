#include "DirectX11.h"
#include "DirectX11ImGui.h"

#include "../Directories/ImGui/imgui.h"
#include "../Directories/ImGui/imgui_impl_dx11.h"
#include "../Directories/ImGui/imgui_impl_win32.h"
#include "../Directories/Menu/Menu.h"
#include "../Directories/Menu/TextEditor.h"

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

namespace DirectX11Interface {
	ID3D11Device* Device;
	ID3D11DeviceContext* DeviceContext;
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

HRESULT APIENTRY MJPresent(IDXGISwapChain* pSwapChain, UINT SyncInterval, UINT Flags) {
	if (!ImGui_Initialised) {
		if (SUCCEEDED(pSwapChain->GetDevice(__uuidof(ID3D11Device), (void**)&DirectX11Interface::Device))){
			ImGui::CreateContext();

			ImGuiIO& io = ImGui::GetIO(); (void)io;
			ImGui::GetIO().WantCaptureMouse || ImGui::GetIO().WantTextInput || ImGui::GetIO().WantCaptureKeyboard;
			io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

			DirectX11Interface::Device->GetImmediateContext(&DirectX11Interface::DeviceContext);

			DXGI_SWAP_CHAIN_DESC Desc;
			pSwapChain->GetDesc(&Desc);
			WindowHwnd = Desc.OutputWindow;

			ImGui_ImplWin32_Init(WindowHwnd);
			ImGui_ImplDX11_Init(DirectX11Interface::Device, DirectX11Interface::DeviceContext);
			ImGui_ImplDX11_CreateDeviceObjects();
			ImGui::GetIO().ImeWindowHandle = Process::Hwnd;
			Process::WndProc = (WNDPROC)SetWindowLongPtr(Process::Hwnd, GWLP_WNDPROC, (__int3264)(LONG_PTR)WndProc);
			ImGui_Initialised = true;
		}
	}

	if (!ImGui_Initialised) return oIDXGISwapChainPresent(pSwapChain, SyncInterval, Flags);
    menu.Tick();
	if (menu.TogglePressed()) ShowMenu = !ShowMenu;
	ImGui_ImplDX11_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();
	//ImGui::GetIO().MouseDrawCursor = ShowMenu;
	if (ShowMenu == true) {
		//ImGui::ShowDemoWindow();
		menu.Render(NULL, "DirectX 11");
	}
	ImGui::EndFrame();
	ImGui::Render();
	if (ImGui::GetDrawData()->TotalVtxCount) {
        ID3D11Texture2D* buffer = nullptr;
        if (SUCCEEDED(pSwapChain->GetBuffer(0, IID_PPV_ARGS(&buffer)))) {
            ID3D11RenderTargetView* target = nullptr;
            HRESULT hr = DirectX11Interface::Device->CreateRenderTargetView(buffer, nullptr, &target);
            buffer->Release();
            if (SUCCEEDED(hr)) {
                auto ctx = DirectX11Interface::DeviceContext;
                ID3D11RenderTargetView* previous[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT] = {};
                ID3D11DepthStencilView* depth = nullptr;
                ctx->OMGetRenderTargets(ARRAYSIZE(previous), previous, &depth);
                ctx->OMSetRenderTargets(1, &target, nullptr);
                ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
                ctx->OMSetRenderTargets(ARRAYSIZE(previous), previous, depth);
                for (auto view : previous) if (view) view->Release();
                if (depth) depth->Release();
                target->Release();
            }
        }
    }
    return oIDXGISwapChainPresent(pSwapChain, SyncInterval, Flags);
}

void APIENTRY MJDrawIndexed(ID3D11DeviceContext* pContext, UINT IndexCount, UINT StartIndexLocation, INT BaseVertexLocation) {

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

			char TempTitle[MAX_PATH] = {};
			GetWindowTextA(Process::Hwnd, TempTitle, sizeof(TempTitle));
			Log("Window focus acquired: hwnd=0x%p title=\"%s\"", (void*)Process::Hwnd, TempTitle);

			WindowFocus = true;
		}
	}

	bool InitHook = false;
	while (InitHook == false) {
		if (DirectX11::Init() == true) {
			Log("DirectX11::Init() succeeded, installing hooks");
			bool h1 = CreateHook(8,  (void**)&oIDXGISwapChainPresent, MJPresent);
			bool h2 = CreateHook(12, (void**)&oID3D11DrawIndexed,      MJDrawIndexed);
			Log("Hooks installed: Present=%d DrawIndexed=%d", (int)h1, (int)h2);
			InitHook = true;
		} else {
			Log("DirectX11::Init() failed, retrying...");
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
		gLogTag = "DX11";
		Log("DLL attached");
		if (ChecktDirectXVersion(DirectXVersion.D3D11) == true) {
			Log("D3D11 detected, starting MainThread");
			Process::Module = hModule;
			CreateThread(0, 0, MainThread, 0, 0, 0);
		} else {
			Log("ChecktDirectXVersion(D3D11) returned false — thread not started");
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
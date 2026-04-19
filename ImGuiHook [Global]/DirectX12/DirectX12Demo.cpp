#include "DirectX12.h"
#include "DirectX12Demo.h"
#include "../Directories/ImGui/imgui.h"
#include "../Directories/ImGui/imgui_impl_dx12.h"
#include "../Directories/ImGui/imgui_impl_win32.h"
#include "../PsoSDK/SDK.hpp"
#include "../cheat.h"
#include "../PsoSDK/SDK/Engine_parameters.hpp"
#include "../Directories/MinHook/Include/MinHook.h"

bool ShowMenu = false;
bool ImGui_Initialised = false;
Cheat cheat;

// Helper function to convert FString to std::string
std::string FStringToString(const SDK::FString& fstr) {
    std::string result;
    for (int i = 0; i < 256 && fstr[i] != 0; i++) { // Safe limit to prevent infinite loop
        result += (char)fstr[i];
    }
    return result;
}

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
	ID3D12DescriptorHeap* DescriptorHeapBackBuffers;
	ID3D12DescriptorHeap* DescriptorHeapImGuiRender;
	ID3D12GraphicsCommandList* CommandList;
	ID3D12CommandQueue* CommandQueue;

	struct _FrameContext {
		ID3D12CommandAllocator* CommandAllocator;
		ID3D12Resource* Resource;
		D3D12_CPU_DESCRIPTOR_HANDLE DescriptorHandle;
	};

	uintx_t BuffersCounts = -1;
	_FrameContext* FrameContext;
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
LRESULT APIENTRY WndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
	if (ShowMenu) {
		ImGui_ImplWin32_WndProcHandler(hwnd, uMsg, wParam, lParam);
		return true;
	}
	return CallWindowProc(Process::WndProc, hwnd, uMsg, wParam, lParam);
}
static SDK::APOV_Controller_C* GetLocalPovController()
{
	SDK::UWorld* World = SDK::UWorld::GetWorld();
	if (!World || !World->OwningGameInstance) {
		return nullptr;
	}
	SDK::APlayerController* BaseController = SDK::UGameplayStatics::GetPlayerController(World, 0);
	if (!BaseController || !BaseController->IsA(SDK::APOV_Controller_C::StaticClass())) {
		return nullptr;
	}
	return static_cast<SDK::APOV_Controller_C*>(BaseController);
}
static SDK::APlayerController* GetLocalPlayerController()
{
	SDK::UWorld* World = SDK::UWorld::GetWorld();
	if (!World || !World->OwningGameInstance) {
		return nullptr;
	}
	return SDK::UGameplayStatics::GetPlayerController(World, 0);
}
static SDK::APOV_Character_C* GetLocalPovCharacter(SDK::APOV_Controller_C* LocalController)
{
	if (!LocalController) {
		return nullptr;
	}
	if (LocalController->POV_Character) {
		return LocalController->POV_Character;
	}
	if (LocalController->AcknowledgedPawn) {
		return static_cast<SDK::APOV_Character_C*>(LocalController->AcknowledgedPawn);
	}
	return nullptr;
}
static SDK::APOV_Character_C* GetLocalPovCharacterFromPlayerController()
{
	SDK::APlayerController* PlayerController = GetLocalPlayerController();
	if (!PlayerController || !PlayerController->AcknowledgedPawn) {

		return nullptr;
	}

	if (!PlayerController->AcknowledgedPawn->IsA(SDK::APOV_Character_C::StaticClass())) {

		return nullptr;
	}
	return static_cast<SDK::APOV_Character_C*>(PlayerController->AcknowledgedPawn);
}
#include <deque>
#include <string>
#include <mutex>

struct LogEntry {
	std::string text;
};

std::deque<LogEntry> guiLogs;
std::mutex logMutex;

// Log ekleme yard�mc� fonksiyonu
void AddGuiLog(const char* format, ...) {
	char buffer[1024];
	va_list args;
	va_start(args, format);
	vsnprintf(buffer, sizeof(buffer), format, args);
	va_end(args);

	std::lock_guard<std::mutex> lock(logMutex);
	guiLogs.push_back({ buffer });
	if (guiLogs.size() > 50) { // Son 50 logu tut, performans� koru
		guiLogs.pop_front();
	}
}
static constexpr float kForcedSprintSpeed = 800.0f;
static constexpr float kForcedSprintAcceleration = 2048.0f;
HRESULT APIENTRY MJPresent(IDXGISwapChain3* pSwapChain, UINT SyncInterval, UINT Flags) {
	if (!ImGui_Initialised) {
		if (SUCCEEDED(pSwapChain->GetDevice(__uuidof(ID3D12Device), (void**)&DirectX12Interface::Device))) {
			ImGui::CreateContext();

			ImGuiIO& io = ImGui::GetIO(); (void)io;
			ImGui::GetIO().WantCaptureMouse || ImGui::GetIO().WantTextInput || ImGui::GetIO().WantCaptureKeyboard;
			io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
			io.IniFilename = NULL;

			auto& colors = ImGui::GetStyle().Colors;
			ImGuiStyle* Style = &ImGui::GetStyle();
			Style->WindowPadding = { 10.f, 10.f };
			Style->PopupRounding = 0.f;
			Style->FramePadding = { 8.f, 4.f };
			Style->ItemSpacing = { 10.f, 8.f };
			Style->ItemInnerSpacing = { 6.f, 6.f };
			Style->TouchExtraPadding = { 0.f, 0.f };
			Style->IndentSpacing = 21.f;
			Style->ScrollbarSize = 15.f;
			Style->GrabMinSize = 8.f;
			Style->WindowBorderSize = 1.f;
			Style->ChildBorderSize = 0.f;
			Style->PopupBorderSize = 1.f;
			Style->FrameBorderSize = 0.f;
			Style->TabBorderSize = 0.f;
			Style->WindowRounding = 6.f;
			Style->ChildRounding = 0.f;
			Style->FrameRounding = 0.f;
			Style->ScrollbarRounding = 0.f;
			Style->GrabRounding = 5.f;
			Style->TabRounding = 5.f;
			Style->WindowTitleAlign = { 0.5f, 0.5f };
			Style->ButtonTextAlign = { 0.5f, 0.5f };
			Style->DisplaySafeAreaPadding = { 3.f, 3.f };
			colors[ImGuiCol_Text] = ImVec4{ 0.85f, 0.85f, 0.88f, 1.0f };
			colors[ImGuiCol_TextDisabled] = ImVec4{ 0.45f, 0.45f, 0.50f, 1.0f };
			colors[ImGuiCol_WindowBg] = ImVec4{ 0.02f, 0.02f, 0.03f, 1.0f };
			colors[ImGuiCol_ChildBg] = ImVec4{ 0.02f, 0.02f, 0.03f, 1.0f };
			colors[ImGuiCol_PopupBg] = ImVec4{ 0.02f, 0.02f, 0.03f, 1.0f };
			colors[ImGuiCol_Border] = ImVec4{ 0.10f, 0.10f, 0.12f, 1.0f };
			colors[ImGuiCol_BorderShadow] = ImVec4{ 0.00f, 0.00f, 0.00f, 0.0f };
			colors[ImGuiCol_FrameBg] = ImVec4{ 0.05f, 0.05f, 0.07f, 1.0f };
			colors[ImGuiCol_FrameBgHovered] = ImVec4{ 0.07f, 0.07f, 0.09f, 1.0f };
			colors[ImGuiCol_FrameBgActive] = ImVec4{ 0.09f, 0.09f, 0.11f, 1.0f };
			colors[ImGuiCol_TitleBg] = ImVec4{ 0.02f, 0.02f, 0.03f, 1.0f };
			colors[ImGuiCol_TitleBgActive] = ImVec4{ 0.04f, 0.04f, 0.06f, 1.0f };
			colors[ImGuiCol_TitleBgCollapsed] = ImVec4{ 0.01f, 0.01f, 0.02f, 1.0f };
			colors[ImGuiCol_MenuBarBg] = ImVec4{ 0.02f, 0.02f, 0.03f, 1.0f };
			colors[ImGuiCol_Header] = ImVec4{ 0.05f, 0.05f, 0.07f, 1.0f };
			colors[ImGuiCol_HeaderHovered] = ImVec4{ 0.07f, 0.07f, 0.09f, 1.0f };
			colors[ImGuiCol_HeaderActive] = ImVec4{ 0.09f, 0.09f, 0.11f, 1.0f };
			colors[ImGuiCol_SliderGrab] = ImVec4{ 0.40f, 0.30f, 0.50f, 1.0f };
			colors[ImGuiCol_SliderGrabActive] = ImVec4{ 0.50f, 0.40f, 0.60f, 1.0f };
			colors[ImGuiCol_Button] = ImVec4{ 0.03f, 0.03f, 0.05f, 1.0f };
			colors[ImGuiCol_ButtonHovered] = ImVec4{ 0.07f, 0.07f, 0.09f, 1.0f };
			colors[ImGuiCol_ButtonActive] = ImVec4{ 0.09f, 0.09f, 0.11f, 1.0f };
			colors[ImGuiCol_ScrollbarBg] = ImVec4{ 0.02f, 0.02f, 0.03f, 1.0f };
			colors[ImGuiCol_ScrollbarGrab] = ImVec4{ 0.05f, 0.05f, 0.07f, 1.0f };
			colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4{ 0.07f, 0.07f, 0.09f, 1.0f };
			colors[ImGuiCol_ScrollbarGrabActive] = ImVec4{ 0.09f, 0.09f, 0.11f, 1.0f };
			colors[ImGuiCol_Tab] = ImVec4{ 0.05f, 0.05f, 0.07f, 1.0f };
			colors[ImGuiCol_TabHovered] = ImVec4{ 0.07f, 0.07f, 0.09f, 1.0f };
			colors[ImGuiCol_TabActive] = ImVec4{ 0.09f, 0.09f, 0.11f, 1.0f };
			colors[ImGuiCol_TabUnfocused] = ImVec4{ 0.03f, 0.03f, 0.05f, 1.0f };
			colors[ImGuiCol_TabUnfocusedActive] = ImVec4{ 0.05f, 0.05f, 0.07f, 1.0f };
			colors[ImGuiCol_ResizeGrip] = ImVec4{ 0.40f, 0.30f, 0.50f, 0.25f };
			colors[ImGuiCol_ResizeGripHovered] = ImVec4{ 0.40f, 0.30f, 0.50f, 0.67f };
			colors[ImGuiCol_ResizeGripActive] = ImVec4{ 0.50f, 0.40f, 0.60f, 0.95f };
			colors[ImGuiCol_PlotLines] = ImVec4{ 0.40f, 0.30f, 0.50f, 1.0f };
			colors[ImGuiCol_PlotLinesHovered] = ImVec4{ 0.50f, 0.40f, 0.60f, 1.0f };
			colors[ImGuiCol_PlotHistogram] = ImVec4{ 0.40f, 0.30f, 0.50f, 1.0f };
			colors[ImGuiCol_PlotHistogramHovered] = ImVec4{ 0.50f, 0.40f, 0.60f, 1.0f };
			colors[ImGuiCol_ModalWindowDimBg] = ImVec4{ 0.02f, 0.02f, 0.03f, 0.75f };
			colors[ImGuiCol_DragDropTarget] = ImVec4{ 0.40f, 0.30f, 0.50f, 1.0f };
			colors[ImGuiCol_NavHighlight] = ImVec4{ 0.40f, 0.30f, 0.50f, 1.0f };
			colors[ImGuiCol_NavWindowingHighlight] = ImVec4{ 0.40f, 0.30f, 0.50f, 1.0f };
			colors[ImGuiCol_NavWindowingDimBg] = ImVec4{ 0.02f, 0.02f, 0.03f, 0.75f };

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

			ID3D12CommandAllocator* Allocator;
			if (DirectX12Interface::Device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&Allocator)) != S_OK)
				return oPresent(pSwapChain, SyncInterval, Flags);

			for (size_t i = 0; i < DirectX12Interface::BuffersCounts; i++) {
				DirectX12Interface::FrameContext[i].CommandAllocator = Allocator;
			}

			if (DirectX12Interface::Device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, Allocator, NULL, IID_PPV_ARGS(&DirectX12Interface::CommandList)) != S_OK ||
				DirectX12Interface::CommandList->Close() != S_OK)
				return oPresent(pSwapChain, SyncInterval, Flags);

			D3D12_DESCRIPTOR_HEAP_DESC DescriptorBackBuffers;
			DescriptorBackBuffers.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
			DescriptorBackBuffers.NumDescriptors = DirectX12Interface::BuffersCounts;
			DescriptorBackBuffers.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
			DescriptorBackBuffers.NodeMask = 1;

			if (DirectX12Interface::Device->CreateDescriptorHeap(&DescriptorBackBuffers, IID_PPV_ARGS(&DirectX12Interface::DescriptorHeapBackBuffers)) != S_OK)
				return oPresent(pSwapChain, SyncInterval, Flags);

			const auto RTVDescriptorSize = DirectX12Interface::Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
			D3D12_CPU_DESCRIPTOR_HANDLE RTVHandle = DirectX12Interface::DescriptorHeapBackBuffers->GetCPUDescriptorHandleForHeapStart();

			for (size_t i = 0; i < DirectX12Interface::BuffersCounts; i++) {
				ID3D12Resource* pBackBuffer = nullptr;
				DirectX12Interface::FrameContext[i].DescriptorHandle = RTVHandle;
				pSwapChain->GetBuffer(i, IID_PPV_ARGS(&pBackBuffer));
				DirectX12Interface::Device->CreateRenderTargetView(pBackBuffer, nullptr, RTVHandle);
				DirectX12Interface::FrameContext[i].Resource = pBackBuffer;
				RTVHandle.ptr += RTVDescriptorSize;
			}

			ImGui_ImplWin32_Init(Process::Hwnd);
			ImGui_ImplDX12_Init(DirectX12Interface::Device, DirectX12Interface::BuffersCounts, DXGI_FORMAT_R8G8B8A8_UNORM, DirectX12Interface::DescriptorHeapImGuiRender, DirectX12Interface::DescriptorHeapImGuiRender->GetCPUDescriptorHandleForHeapStart(), DirectX12Interface::DescriptorHeapImGuiRender->GetGPUDescriptorHandleForHeapStart());
			ImGui_ImplDX12_CreateDeviceObjects();
			ImGui::GetIO().ImeWindowHandle = Process::Hwnd;
			Process::WndProc = (WNDPROC)SetWindowLongPtr(Process::Hwnd, GWLP_WNDPROC, (__int3264)(LONG_PTR)WndProc);
		}
		ImGui_Initialised = true;
	}

	if (DirectX12Interface::CommandQueue == nullptr)
		return oPresent(pSwapChain, SyncInterval, Flags);

	// FOV Changer
	{
		static bool FovWasEnabled = false;
		static bool FovCapturedForEnable = false;
		static float SavedFov = 90.0f;
		static float SavedDefaultFov = 90.0f;
		SDK::UWorld* World = SDK::UWorld::GetWorld();
		if (World && World->OwningGameInstance) {
			SDK::APlayerController* MyController = SDK::UGameplayStatics::GetPlayerController(World, 0);
			if (MyController && MyController->PlayerCameraManager) {
				SDK::APlayerCameraManager* CamMgr = MyController->PlayerCameraManager;
				if (cheat.fovcheat && !FovWasEnabled) {
					FovWasEnabled = true;
					FovCapturedForEnable = false;
				}
				if (!cheat.fovcheat && FovWasEnabled) {
					if (FovCapturedForEnable) {
						MyController->FOV(SavedFov);
						CamMgr->DefaultFOV = SavedDefaultFov;
						CamMgr->ViewTarget.POV.FOV = SavedFov;
					}
					FovWasEnabled = false;
					FovCapturedForEnable = false;
				}
				if (cheat.fovcheat) {
					if (!FovCapturedForEnable) {
						SavedFov = CamMgr->GetFOVAngle();
						SavedDefaultFov = CamMgr->DefaultFOV;
						if (SavedFov < 1.0f || SavedFov > 180.0f) {
							SavedFov = 90.0f;
						}
						cheat.fovvalue = SavedFov;
						FovCapturedForEnable = true;
					}
					float safeFOV = cheat.fovvalue;
					if (safeFOV < 1.0f) safeFOV = 1.0f;
					if (safeFOV > 180.0f) safeFOV = 180.0f;
					MyController->FOV(safeFOV);
					CamMgr->DefaultFOV = safeFOV;
					CamMgr->ViewTarget.POV.FOV = safeFOV;
				}
			}
		}
		if (!cheat.fovcheat) {
			FovWasEnabled = false;
			FovCapturedForEnable = false;
		}
	}

	// Power Shot
	{
		static bool ShotWasEnabled = false;
		static bool ShotCaptured = false;
		static double SavedKickPower = 1.0;
		static double SavedHoldingKickChargePower = 1.0;
		static float SavedKickTimelinePower = 1.0f;
		static float SavedTimelinePower = 1.0f;
		SDK::APOV_Controller_C* LocalController = GetLocalPovController();
		SDK::APOV_Character_C* LocalCharacter = GetLocalPovCharacter(LocalController);

		if (cheat.shotpowerboost && LocalController && LocalCharacter) {
			if (!ShotCaptured) {
				SavedKickPower = LocalController->KickPower > 0.0 ? LocalController->KickPower : 1.0;
				SavedHoldingKickChargePower = LocalCharacter->HoldingKickChargePower > 0.0 ? LocalCharacter->HoldingKickChargePower : SavedKickPower;
				SavedKickTimelinePower = LocalController->KickTimeline_KickPower_3C4A84CD47138EBE240479B5368A1F50;
				SavedTimelinePower = LocalController->Timeline_KickPower_439ECCDC486A2B106F0AB6B2B4AAF5F5;
				ShotCaptured = true;
			}
			ShotWasEnabled = true;
			const double Multiplier = cheat.shotpowervalue < 0.1f ? 0.1 : (cheat.shotpowervalue > 10.0f ? 10.0 : cheat.shotpowervalue);
			LocalController->KickPower = SavedKickPower * Multiplier;
			LocalController->KickTimeline_KickPower_3C4A84CD47138EBE240479B5368A1F50 = static_cast<float>(SavedKickTimelinePower * Multiplier);
			LocalController->Timeline_KickPower_439ECCDC486A2B106F0AB6B2B4AAF5F5 = static_cast<float>(SavedTimelinePower * Multiplier);
			LocalCharacter->HoldingKickChargePower = SavedHoldingKickChargePower * Multiplier;
			LocalCharacter->KickCoolDown = false;
		}
		else if (ShotWasEnabled) {
			if (LocalController) {
				LocalController->KickPower = SavedKickPower;
				LocalController->KickTimeline_KickPower_3C4A84CD47138EBE240479B5368A1F50 = SavedKickTimelinePower;
				LocalController->Timeline_KickPower_439ECCDC486A2B106F0AB6B2B4AAF5F5 = SavedTimelinePower;
			}
			if (LocalCharacter) {
				LocalCharacter->HoldingKickChargePower = SavedHoldingKickChargePower;
			}
			ShotWasEnabled = false;
			ShotCaptured = false;
		}
	}

	// NO SLOW
	{
		static bool NoSlowWasEnabled = false;
		static float SavedGroundFriction = 8.0f;
		static float SavedBrakingDecelerationWalking = 2048.0f;
		static float SavedMaxWalkSpeed = 0.0f;
		static float SavedMaxAcceleration = 0.0f;
		static bool NoSlowCaptured = false;
		SDK::APOV_Character_C* LocalCharacter = GetLocalPovCharacterFromPlayerController();

		if (cheat.noslow && LocalCharacter) {
			if (!NoSlowCaptured && LocalCharacter->CharacterMovement) {
				SavedGroundFriction = LocalCharacter->CharacterMovement->GroundFriction;
				SavedBrakingDecelerationWalking = LocalCharacter->CharacterMovement->BrakingDecelerationWalking;
				SavedMaxWalkSpeed = LocalCharacter->CharacterMovement->MaxWalkSpeed;
				SavedMaxAcceleration = LocalCharacter->CharacterMovement->MaxAcceleration;
				NoSlowCaptured = true;
			}
			NoSlowWasEnabled = true;
			LocalCharacter->CustomTimeDilation = 1.0f;
			LocalCharacter->InTouchSlowdown = false;
			LocalCharacter->SpeedFailed = 0;
			LocalCharacter->TouchDecelFailed = 0;
			LocalCharacter->AccelerationFailed = 0;
			LocalCharacter->MaxAccelerationFailed = 0;
			LocalCharacter->Sprinting = true;
			LocalCharacter->SprintButtonPressedVar = true;
			if (LocalCharacter->CharacterMovement) {
				if (LocalCharacter->CharacterMovement->GroundFriction < SavedGroundFriction) {
					LocalCharacter->CharacterMovement->GroundFriction = SavedGroundFriction;
				}
				if (LocalCharacter->CharacterMovement->BrakingDecelerationWalking < SavedBrakingDecelerationWalking) {
					LocalCharacter->CharacterMovement->BrakingDecelerationWalking = SavedBrakingDecelerationWalking;
				}
				if (LocalCharacter->CharacterMovement->MaxWalkSpeed < kForcedSprintSpeed) {
					LocalCharacter->CharacterMovement->MaxWalkSpeed = kForcedSprintSpeed;
				}
				if (LocalCharacter->CharacterMovement->MaxAcceleration < kForcedSprintAcceleration) {
					LocalCharacter->CharacterMovement->MaxAcceleration = kForcedSprintAcceleration;
				}
			}
		}
		else if (NoSlowWasEnabled) {
			if (LocalCharacter) {
				LocalCharacter->CustomTimeDilation = 1.0f;
				if (LocalCharacter->CharacterMovement && NoSlowCaptured) {
					LocalCharacter->CharacterMovement->GroundFriction = SavedGroundFriction;
					LocalCharacter->CharacterMovement->BrakingDecelerationWalking = SavedBrakingDecelerationWalking;
					if (SavedMaxWalkSpeed > 0.0f) {
						LocalCharacter->CharacterMovement->MaxWalkSpeed = SavedMaxWalkSpeed;
					}
					if (SavedMaxAcceleration > 0.0f) {
						LocalCharacter->CharacterMovement->MaxAcceleration = SavedMaxAcceleration;
					}
				}
			}
			NoSlowWasEnabled = false;
			NoSlowCaptured = false;
		}
	}

	// INF STAMINA
	{
		static bool InfStamWasEnabled = false;
		SDK::APOV_Character_C* LocalCharacter = GetLocalPovCharacterFromPlayerController();

		if (cheat.infinitestamina && LocalCharacter) {
			InfStamWasEnabled = true;
			LocalCharacter->Stamina = 100.0;
			LocalCharacter->StaminaCooldown = false;
			LocalCharacter->Sprinting = true;
			LocalCharacter->SprintButtonPressedVar = true;
			if (LocalCharacter->CharacterMovement) {
				if (LocalCharacter->CharacterMovement->MaxWalkSpeed < kForcedSprintSpeed) {
					LocalCharacter->CharacterMovement->MaxWalkSpeed = kForcedSprintSpeed;
				}
				if (LocalCharacter->CharacterMovement->MaxAcceleration < kForcedSprintAcceleration) {
					LocalCharacter->CharacterMovement->MaxAcceleration = kForcedSprintAcceleration;
				}
			}
		}
		else if (InfStamWasEnabled) {
			InfStamWasEnabled = false;
		}
	}

	// INVINCIBILITY
	{
		SDK::APOV_Character_C* LocalCharacter = GetLocalPovCharacterFromPlayerController();
		
		if (cheat.invincibility && LocalCharacter) {
			// Disable slide tackle ability
			LocalCharacter->SlideTackleActive = false;
			
			// Disable all hitbox collisions to prevent tackle
			if (LocalCharacter->HeadingHitbox) {
				LocalCharacter->HeadingHitbox->SetCollisionEnabled(SDK::ECollisionEnabled::NoCollision);
			}
			if (LocalCharacter->BallCollisionHitbox) {
				LocalCharacter->BallCollisionHitbox->SetCollisionEnabled(SDK::ECollisionEnabled::NoCollision);
			}
			if (LocalCharacter->BicycleHitbox) {
				LocalCharacter->BicycleHitbox->SetCollisionEnabled(SDK::ECollisionEnabled::NoCollision);
			}
			if (LocalCharacter->GkDivingHitbox) {
				LocalCharacter->GkDivingHitbox->SetCollisionEnabled(SDK::ECollisionEnabled::NoCollision);
			}
			if (LocalCharacter->GkStandingHitbox) {
				LocalCharacter->GkStandingHitbox->SetCollisionEnabled(SDK::ECollisionEnabled::NoCollision);
			}
			if (LocalCharacter->KickHitbox) {
				LocalCharacter->KickHitbox->SetCollisionEnabled(SDK::ECollisionEnabled::NoCollision);
			}
		}
	}

	// AIRBREAK
	{
		SDK::APOV_Character_C* LocalCharacter = GetLocalPovCharacterFromPlayerController();
		if (cheat.airbreak && LocalCharacter) {
			SDK::FVector currentPos = LocalCharacter->K2_GetActorLocation();

			float moveSpeed = cheat.airbreak_speed;
			SDK::FRotator cameraRotation = { 0, 0, 0 };
			
			SDK::APlayerController* playerController = GetLocalPlayerController();
			if (playerController && playerController->PlayerCameraManager) {
				SDK::FRotator camRot = playerController->PlayerCameraManager->GetCameraRotation();
				float yaw = camRot.Yaw * (3.14159265359f / 180.0f);

				if (GetAsyncKeyState('W') & 0x8000) {
					currentPos.X += sinf(yaw) * moveSpeed;
					currentPos.Y += cosf(yaw) * moveSpeed;
				}
				if (GetAsyncKeyState('S') & 0x8000) {
					currentPos.X -= sinf(yaw) * moveSpeed;
					currentPos.Y -= cosf(yaw) * moveSpeed;
				}
				if (GetAsyncKeyState('D') & 0x8000) {
					currentPos.X += cosf(yaw) * moveSpeed;
					currentPos.Y -= sinf(yaw) * moveSpeed;
				}
				if (GetAsyncKeyState('A') & 0x8000) {
					currentPos.X -= cosf(yaw) * moveSpeed;
					currentPos.Y += sinf(yaw) * moveSpeed;
				}
				if (GetAsyncKeyState(VK_SPACE) & 0x8000) {
					currentPos.Z += moveSpeed;
				}
				if (GetAsyncKeyState(VK_CONTROL) & 0x8000) {
					currentPos.Z -= moveSpeed;
				}

				LocalCharacter->K2_SetActorLocation(currentPos, false, nullptr, true);
				if (LocalCharacter->CharacterMovement) {
					LocalCharacter->CharacterMovement->Velocity = { 0, 0, 0 };
				}
			}
		}
	}


	if (GetAsyncKeyState(VK_INSERT) & 1) ShowMenu = !ShowMenu;
	ImGui_ImplDX12_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();
	ImGui::GetIO().MouseDrawCursor = ShowMenu;
	if (ShowMenu == true) {
		ImGui::SetNextWindowSize(ImVec2(380, 300));
		if (ImGui::Begin("Dream Engine", 0, ImGuiWindowFlags_NoCollapse)) {
			if (ImGui::BeginTabBar("##qweqwe")) {
				if (ImGui::BeginTabItem("Player")) {
					ImGui::Checkbox("FOV Changer", &cheat.fovcheat);
					if (cheat.fovcheat) {
						ImGui::SliderFloat("FOV Value", &cheat.fovvalue, 1.0f, 180.0f);
					}
					ImGui::Checkbox("Power Shot", &cheat.shotpowerboost);
					if (cheat.shotpowerboost) {
						ImGui::SliderFloat("Shot Multiplier", &cheat.shotpowervalue, 1.0f, 10.0f, "%.2fx");
					}
					ImGui::Checkbox("No Slow", &cheat.noslow);
					ImGui::Checkbox("Infinite Stamina", &cheat.infinitestamina);
					ImGui::Checkbox("Invincibility", &cheat.invincibility);
					ImGui::Checkbox("Airbreak", &cheat.airbreak);
					if (cheat.airbreak) {
						ImGui::SliderFloat("Airbreak Speed", &cheat.airbreak_speed, 0.1f, 50.0f, "%.1f");
					}

					ImGui::EndTabItem();
				}
				if (ImGui::BeginTabItem("Player List")) {
					ImGui::BeginChild("PlayerListRegion", ImVec2(ImGui::GetContentRegionAvail().x, ImGui::GetContentRegionAvail().y), true);
					
					SDK::UWorld* World = SDK::UWorld::GetWorld();
					if (World) {
						SDK::TArray<SDK::AActor*> AllPlayers;
						SDK::UGameplayStatics::GetAllActorsOfClass(World, SDK::APOV_Character_C::StaticClass(), &AllPlayers);
						
						for (int i = 0; i < AllPlayers.Num(); i++) {
							SDK::APOV_Character_C* Player = static_cast<SDK::APOV_Character_C*>(AllPlayers[i]);
							if (Player) {
								// Get player location
								SDK::FVector PlayerLocation = Player->K2_GetActorLocation();
								
								// Display player info
								std::string playerName = "Player";
								// Try to get player name from PlayerState
								if (Player->Controller && Player->Controller->PlayerState) {
									SDK::FString playerNameStr = Player->Controller->PlayerState->PlayerNamePrivate;
									if (playerNameStr.IsValid()) {
										playerName = FStringToString(playerNameStr);
									}
								}
								ImGui::Text("%s %d", playerName.c_str(), i + 1);
								ImGui::Text("Location: X=%.1f, Y=%.1f, Z=%.1f", PlayerLocation.X, PlayerLocation.Y, PlayerLocation.Z);
								
								// Teleport button
								ImGui::SameLine();
								char buttonLabel[32];
								sprintf_s(buttonLabel, "Teleport##%d", i);
								if (ImGui::Button(buttonLabel)) {
									// Teleport local player to this player's location
									SDK::APOV_Character_C* LocalCharacter = GetLocalPovCharacterFromPlayerController();
									if (LocalCharacter) {
										LocalCharacter->K2_SetActorLocation(PlayerLocation, false, nullptr, true);
										AddGuiLog("Teleported to player %d", i + 1);
									}
								}
								
								ImGui::Separator();
							}
						}
						
						if (AllPlayers.Num() == 0) {
							ImGui::Text("No players found");
						}
					} else {
						ImGui::Text("World not available");
					}
					
					ImGui::EndChild();
					ImGui::EndTabItem();
				}
				if (ImGui::BeginTabItem("Logs")) {
					ImGui::BeginChild("LogRegion", ImVec2(ImGui::GetContentRegionAvail().x, ImGui::GetContentRegionAvail().y), true, ImGuiWindowFlags_HorizontalScrollbar);
					{
						std::lock_guard<std::mutex> lock(logMutex);
						for (const auto& log : guiLogs) {
							ImGui::TextUnformatted(log.text.c_str());
						}
						if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
							ImGui::SetScrollHereY(1.0f);
					}
					ImGui::EndChild();
					ImGui::EndTabItem();
				}
				ImGui::EndTabBar();
			}
			ImGui::End();
		}
	}
	ImGui::EndFrame();

	DirectX12Interface::_FrameContext& CurrentFrameContext = DirectX12Interface::FrameContext[pSwapChain->GetCurrentBackBufferIndex()];
	CurrentFrameContext.CommandAllocator->Reset();

	D3D12_RESOURCE_BARRIER Barrier;
	Barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	Barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
	Barrier.Transition.pResource = CurrentFrameContext.Resource;
	Barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
	Barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
	Barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;

	DirectX12Interface::CommandList->Reset(CurrentFrameContext.CommandAllocator, nullptr);
	DirectX12Interface::CommandList->ResourceBarrier(1, &Barrier);
	DirectX12Interface::CommandList->OMSetRenderTargets(1, &CurrentFrameContext.DescriptorHandle, FALSE, nullptr);
	DirectX12Interface::CommandList->SetDescriptorHeaps(1, &DirectX12Interface::DescriptorHeapImGuiRender);

	ImGui::Render();
	ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), DirectX12Interface::CommandList);
	Barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
	Barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
	DirectX12Interface::CommandList->ResourceBarrier(1, &Barrier);
	DirectX12Interface::CommandList->Close();
	DirectX12Interface::CommandQueue->ExecuteCommandLists(1, reinterpret_cast<ID3D12CommandList* const*>(&DirectX12Interface::CommandList));
	return oPresent(pSwapChain, SyncInterval, Flags);
}
void MJExecuteCommandLists(ID3D12CommandQueue* queue, UINT NumCommandLists, ID3D12CommandList* ppCommandLists) {
	if (!DirectX12Interface::CommandQueue)
		DirectX12Interface::CommandQueue = queue;

	oExecuteCommandLists(queue, NumCommandLists, ppCommandLists);
}
void APIENTRY MJDrawInstanced(ID3D12GraphicsCommandList* dCommandList, UINT VertexCountPerInstance, UINT InstanceCount, UINT StartVertexLocation, UINT StartInstanceLocation) {
	return oDrawInstanced(dCommandList, VertexCountPerInstance, InstanceCount, StartVertexLocation, StartInstanceLocation);
}
void APIENTRY MJDrawIndexedInstanced(ID3D12GraphicsCommandList* dCommandList, UINT IndexCountPerInstance, UINT InstanceCount, UINT StartIndexLocation, INT BaseVertexLocation, UINT StartInstanceLocation) {
	return oDrawIndexedInstanced(dCommandList, IndexCountPerInstance, InstanceCount, StartIndexLocation, BaseVertexLocation, StartInstanceLocation);
}
#include <windows.h>
#include <vector>
#include <Psapi.h>
uintptr_t FindPattern(const char* moduleName, const char* pattern) {
    auto get_module_base_and_size = [](const char* modName, uintptr_t& base, uintptr_t& size) {
        MODULEINFO modInfo = { 0 };
        HMODULE hModule = GetModuleHandleA(modName);
        if (hModule) {
            GetModuleInformation(GetCurrentProcess(), hModule, &modInfo, sizeof(modInfo));
            base = (uintptr_t)modInfo.lpBaseOfDll;
            size = (uintptr_t)modInfo.SizeOfImage;
            return true;
        }
        return false;
        };

    uintptr_t rangeStart, rangeSize;
    if (!get_module_base_and_size(moduleName, rangeStart, rangeSize)) return 0;

    // Pattern'i byte dizisine d�n��t�r
    std::vector<int> patternBytes;
    char* start = const_cast<char*>(pattern);
    char* end = const_cast<char*>(pattern) + strlen(pattern);

    for (char* current = start; current < end; ++current) {
        if (*current == '?') {
            current++;
            patternBytes.push_back(-1); // Wildcard i�in -1
        }
        else {
            patternBytes.push_back(strtoul(current, &current, 16));
        }
    }

    // Bellekte aramay� yap
    uintptr_t rangeEnd = rangeStart + rangeSize;
    auto data = reinterpret_cast<uint8_t*>(rangeStart);
    size_t patternSize = patternBytes.size();

    for (size_t i = 0; i < rangeSize - patternSize; ++i) {
        bool found = true;
        for (size_t j = 0; j < patternSize; ++j) {
            if (patternBytes[j] != -1 && data[i + j] != patternBytes[j]) {
                found = false;
                break;
            }
        }
        if (found) {
            return rangeStart + i; // Fonksiyonun ba�lang�� adresini d�nd�r
        }
    }
    return 0;
}
#include <windows.h>
#include <immintrin.h>
// ANTICHEAT
typedef __int64(__thiscall* tExecuteBasicBan)(__int64 a1, DWORD* a2, DWORD* a3, int a4);
tExecuteBasicBan oExecuteBasicBan;
__int64 __fastcall hExecuteBasicBan(__int64 a1, DWORD* a2, DWORD* a3, int a4) {
	return false;
}

typedef __int64(__thiscall* tProcessPlayerBan)(__int64 a1, __int64 a2, int a3, __int64 a4, DWORD* a5, int a6, double a7, double a8, double a9, double a10, double a11, double a12, __m128 a13, int a14, int a15, int a16, int a17, DWORD* a18, DWORD* a19, int a20, char a21);
tProcessPlayerBan oProcessPlayerBan;
__int64 __fastcall hProcessPlayerBan(__int64 a1, __int64 a2, int a3, __int64 a4, DWORD* a5, int a6, double a7, double a8, double a9, double a10, double a11, double a12, __m128 a13, int a14, int a15, int a16, int a17, DWORD* a18, DWORD* a19, int a20, char a21) {
	return false;
}

typedef __int64(__thiscall* tExecuteForensicDataCollection)(double a1, double a2, double a3, double a4, double a5, double a6, __m128 a7, __int64 a8, __int64 a9, int a10, __int64 a11, DWORD* a12, int a13, int a14, int a15, int a16, int a17, __int64 a18, DWORD* a19, DWORD* a20, DWORD* a21, DWORD* a22, DWORD* a23, unsigned int a24, unsigned int a25, __int64 a26, __int64 a27);
tExecuteForensicDataCollection oExecuteForensicDataCollection;
__int64 __fastcall hExecuteForensicDataCollection(double a1, double a2, double a3, double a4, double a5, double a6, __m128 a7, __int64 a8, __int64 a9, int a10, __int64 a11, DWORD* a12, int a13, int a14, int a15, int a16, int a17, __int64 a18, DWORD* a19, DWORD* a20, DWORD* a21, DWORD* a22, DWORD* a23, unsigned int a24, unsigned int a25, __int64 a26, __int64 a27) {
	return false;
}

//



void SetupHook() {
	{
		uintptr_t ExecuteBasicBan = FindPattern("ProSoccerOnline-Win64-Shipping.exe", "40 53 55 56 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 84 24 ? ? ? ? 48 8B 01 4D 8B F0 44 89 4C 24 ? 4C 8B FA 4C 8B E1 FF 90 ? ? ? ? 4C 8B A8 ? ? ? ? 49 8B CD E8 ? ? ? ? 48 8B E8 E8 ? ? ? ? 48 8D 15 ? ? ? ? 48 8B C8 48 8B D8 E8 ? ? ? ? E8 ? ? ? ? 48 8B D0 48 8D 4C 24 ? E8 ? ? ? ? 48 8D 4C 24 ? 48 89 5C 24 ? E8 ? ? ? ? 48 83 BC 24 ? ? ? ? ? 48 8B F8 74 ? 48 8B 94 24 ? ? ? ? 48 8D 8C 24 ? ? ? ? 48 85 D2 48 0F 45 CA 48 8B 11 FF 52 ? B9 ? ? ? ? E8 ? ? ? ? 48 8B F0 48 85 C0 74 ? 49 8B D6 48 8D 4C 24 ? E8 ? ? ? ? 49 8B D7 48 8D 4C 24 ? 48 8B D8 E8 ? ? ? ? 8B 4C 24 ? 4C 8D 47 ? 89 4C 24 ? 4C 8B C8 48 8B CE 48 89 5C 24 ? 48 8B D5 E8 ? ? ? ? 48 8B D8 EB ? 33 DB 48 8B 07 49 8B D5 48 8B CF FF 90 ? ? ? ? 48 8D 4F ? 49 8B D4 E8 ? ? ? ? 48 8B 4D ? 48 8B D3 E8 ? ? ? ? 48 8B 07 48 8B CF FF 90 ? ? ? ? 49 8B 0F 48 85 C9 74 ? E8 ? ? ? ? 49 8B 0E 48 85 C9 74 ? E8 ? ? ? ? 48 8B C7 48 8B 8C 24 ? ? ? ? 48 33 CC E8 ? ? ? ? 48 81 C4 ? ? ? ? 41 5F 41 5E 41 5D 41 5C 5F 5E 5D 5B C3 CC CC CC CC CC 48 8B C4 44 89 48");
		if (ExecuteBasicBan != NULL) {
			MH_CreateHook((LPVOID)ExecuteBasicBan, &hExecuteBasicBan, (LPVOID*)&oExecuteBasicBan);
			MH_EnableHook((LPVOID)ExecuteBasicBan);
			AddGuiLog("ExecuteBasicBan Hooked");
		}

		uintptr_t ProcessPlayerBan = FindPattern("ProSoccerOnline-Win64-Shipping.exe", "4C 8B DC 41 56 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 84 24 ? ? ? ? 8B 84 24 ? ? ? ? 49 89 5B ? 49 89 6B ? 49 89 7B ? 4D 89 63 ? 4C 8B A4 24 ? ? ? ? 89 44 24");
		if (ProcessPlayerBan != NULL) {
			MH_CreateHook((LPVOID)ProcessPlayerBan, &hProcessPlayerBan, (LPVOID*)&oProcessPlayerBan);
			MH_EnableHook((LPVOID)ProcessPlayerBan);
			AddGuiLog("ProcessPlayerBan Hooked");
		}

		uintptr_t ExecuteForensicDataCollection = FindPattern("ProSoccerOnline-Win64-Shipping.exe", "40 53 55 56 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 84 24 ? ? ? ? 8B 84 24 ? ? ? ? 49 8B F0");
		if (ExecuteForensicDataCollection != NULL) {
			MH_CreateHook((LPVOID)ExecuteForensicDataCollection, &hExecuteForensicDataCollection, (LPVOID*)&oExecuteForensicDataCollection);
			MH_EnableHook((LPVOID)ExecuteForensicDataCollection);
			AddGuiLog("ExecuteForensicDataCollection Hooked");
		}
	}

	// 

}
DWORD WINAPI MainThread(LPVOID lpParameter) {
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

			char TempTitle[MAX_PATH];
			GetWindowText(Process::Hwnd, TempTitle, sizeof(TempTitle));
			Process::Title = TempTitle;

			char TempClassName[MAX_PATH];
			GetClassName(Process::Hwnd, TempClassName, sizeof(TempClassName));
			Process::ClassName = TempClassName;

			char TempPath[MAX_PATH];
			GetModuleFileNameEx(Process::Handle, NULL, TempPath, sizeof(TempPath));
			Process::Path = TempPath;

			WindowFocus = true;
		}
	}
	bool InitHook = false;
	while (InitHook == false) {
		if (DirectX12::Init() == true) {
			CreateHook(54, (void**)&oExecuteCommandLists, MJExecuteCommandLists);
			CreateHook(140, (void**)&oPresent, MJPresent);
			CreateHook(84, (void**)&oDrawInstanced, MJDrawInstanced);
			CreateHook(85, (void**)&oDrawIndexedInstanced, MJDrawIndexedInstanced);
			SetupHook();
			InitHook = true;
		}
	}
	return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD dwReason, LPVOID lpReserved) {
	switch (dwReason) {
	case DLL_PROCESS_ATTACH:
		DisableThreadLibraryCalls(hModule);
		if (ChecktDirectXVersion(DirectXVersion.D3D12) == true) {
			Process::Module = hModule;
			CreateThread(0, 0, MainThread, 0, 0, 0);
			
		}
		break;
	}
	return TRUE;
}
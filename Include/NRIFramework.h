// © 2021 NVIDIA Corporation

#pragma once

#define NRI_FRAMEWORK_VERSION_MAJOR 0
#define NRI_FRAMEWORK_VERSION_MINOR 30
#define NRI_FRAMEWORK_VERSION_DATE  "20 October 2026"
#define NRI_FRAMEWORK               1

// Sample process exit codes: must stay in sync with the test scripts
#define NRIF_OK   0
#define NRIF_FAIL 1
#define NRIF_SKIP 2

// Platform detection
#define NRIF_WINDOWS 0
#define NRIF_X11     1
#define NRIF_WAYLAND 2
#define NRIF_COCOA   3
#define NRIF_UIKIT   4

#if defined(_WIN32)
#    define NRIF_PLATFORM NRIF_WINDOWS
#    define GLFW_EXPOSE_NATIVE_WIN32
#    define VK_USE_PLATFORM_WIN32_KHR
#elif defined(__APPLE__)
#    include <TargetConditionals.h>
#    if (TARGET_OS_IPHONE && !TARGET_OS_MACCATALYST)
#        define NRIF_PLATFORM NRIF_UIKIT
#    else
#        define NRIF_PLATFORM NRIF_COCOA
#        define GLFW_EXPOSE_NATIVE_COCOA
#        define VK_USE_PLATFORM_METAL_EXT
#    endif
#elif (defined(__linux__) && NRIF_USE_WAYLAND)
#    define NRIF_PLATFORM NRIF_WAYLAND
#    define GLFW_EXPOSE_NATIVE_WAYLAND
#    define VK_USE_PLATFORM_WAYLAND_KHR
#elif (defined(__linux__))
#    define NRIF_PLATFORM NRIF_X11
#    define GLFW_EXPOSE_NATIVE_X11
#    define VK_USE_PLATFORM_XLIB_KHR
#else
#    error "Unknown platform"
#endif

#ifdef __cplusplus

#include <array>
#include <cinttypes>
#include <cstddef> // offsetof
#include <cstdlib>
#include <string>
#include <vector>

// 3rd party
#define GLFW_INCLUDE_NONE
#include "GLFW/glfw3.h"

#include "imgui.h"

// NRI: core & extensions
#include "NRI.h"

#include "Extensions/NRIDescriptorHeap.h"
#include "Extensions/NRIDeviceCreation.h"
#include "Extensions/NRIHelper.h"
#include "Extensions/NRIImgui.h"
#include "Extensions/NRILegacy.h"
#include "Extensions/NRILowLatency.h"
#include "Extensions/NRIMeshShader.h"
#include "Extensions/NRIRayTracing.h"
#include "Extensions/NRIStreamer.h"
#include "Extensions/NRISwapChain.h"
#include "Extensions/NRIUpscaler.h"

// 3rd party
#include "CmdLine.h" // https://github.com/tanakh/cmdline

#include "ml.h"
#include "ml.hlsli"

// NRI framework
#include "Camera.h"
#include "Controls.h"
#include "Helper.h"
#include "Timer.h"
#include "Utils.h"

// Settings
constexpr nri::VKBindingOffsets VK_BINDING_OFFSETS = {0, 128, 32, 64}; // see CMake
constexpr uint64_t IMGUI_HOST_DATA_CAPACITY = 1024 * 1024;
constexpr bool D3D11_ENABLE_COMMAND_BUFFER_EMULATION = false;
constexpr bool D3D12_DISABLE_ENHANCED_BARRIERS = false;
constexpr bool VK_ENABLE_SYNCHRONIZATION_VALIDATION = true;

// Include everything for demo purposes
struct NRIInterface
    : public nri::CoreInterface,
      public nri::DescriptorHeapInterface,
      public nri::HelperInterface,
      public nri::LegacyInterface,
      public nri::LowLatencyInterface,
      public nri::MeshShaderInterface,
      public nri::RayTracingInterface,
      public nri::StreamerInterface,
      public nri::SwapChainInterface,
      public nri::UpscalerInterface {
    inline bool HasCore() const {
        return GetDeviceDesc != nullptr;
    }

    inline bool HasHelper() const {
        return UploadData != nullptr;
    }

    inline bool HasDescriptorHeap() const {
        return CreateDescriptorHeap != nullptr;
    }

    inline bool HasLegacy() const {
        return CreateBuffer != nullptr;
    }

    inline bool HasLowLatency() const {
        return SetLatencySleepMode != nullptr;
    }

    inline bool HasMeshShader() const {
        return CmdDrawMeshTasks != nullptr;
    }

    inline bool HasRayTracing() const {
        return CreateRayTracingPipeline != nullptr;
    }

    inline bool HasStreamer() const {
        return CreateStreamer != nullptr;
    }

    inline bool HasSwapChain() const {
        return CreateSwapChain != nullptr;
    }

    inline bool HasUpscaler() const {
        return CreateUpscaler != nullptr;
    }
};

struct SwapChainTexture {
    nri::Fence* acquireSemaphore;
    nri::Fence* releaseSemaphore;
    nri::Texture* texture;
    nri::Descriptor* colorAttachment;
    nri::Format attachmentFormat;
};

class SampleBase {
public:
    // Pre initialize
    SampleBase();

    virtual void InitCmdLine([[maybe_unused]] cmdline::parser& cmdLine) {
    }

    virtual void ReadCmdLine([[maybe_unused]] cmdline::parser& cmdLine) {
    }

    // Initialize
    virtual bool Initialize(nri::GraphicsAPI graphicsAPI, bool) = 0;
    bool InitImgui(nri::Device& device);

    // Wait before input (wait for latency and/or queued frames)
    virtual void LatencySleep([[maybe_unused]] uint32_t frameIndex) {
    }

    // Prepare
    virtual void PrepareFrame([[maybe_unused]] uint32_t frameIndex) {
    }

    void GetCameraDescFromInputDevices(CameraDesc& cameraDesc);

    // Render
    virtual void RenderFrame(uint32_t frameIndex) = 0;

    // UI
    nri::ImguiRenderData CmdCopyImguiData(nri::CommandBuffer& commandBuffer, nri::Streamer& streamer);
    void CmdDrawImgui(nri::CommandBuffer& commandBuffer, const nri::ImguiRenderData& imguiRenderData, nri::Format attachmentFormat, float sdrScale, bool isSrgb);

    // Destroy
    virtual ~SampleBase();
    void DestroyImgui();

    // Misc
    virtual bool AppShouldClose() {
        return false;
    }

    inline bool IsKeyToggled(Key key) {
        bool state = m_KeyToggled[(uint32_t)key];
        m_KeyToggled[(uint32_t)key] = false;

        return state;
    }

    inline bool IsKeyPressed(Key key) const {
        return m_KeyState[(uint32_t)key];
    }

    inline bool IsButtonPressed(Button button) const {
        return m_ButtonState[(uint8_t)button];
    }

    inline const float2& GetMouseDelta() const {
        return m_MouseDelta;
    }

    inline float GetMouseWheel() const {
        return m_MouseWheel;
    }

    inline uint2 GetOutputResolution() const {
        return m_OutputResolution;
    }

    inline const nri::Window& GetWindow() const {
        return m_NRIWindow;
    }

    inline uint8_t GetQueuedFrameNum() const {
        return m_Vsync ? 2 : 3;
    }

    inline uint8_t GetOptimalSwapChainTextureNum() const {
        return GetQueuedFrameNum() + 1;
    }

    inline bool IsHalfTimeLimitReached() const {
        return m_HalfTimeLimitReached == 1;
    }

    static void EnableMemoryLeakDetection(uint32_t breakOnAllocationIndex);

protected:
    nri::AllocationCallbacks m_AllocationCallbacks = {};
    std::string m_SceneFile = "ShaderBalls/ShaderBalls.gltf";
    GLFWwindow* m_Window = nullptr;
    Camera m_Camera;
    Timer m_Timer;
    uint2 m_OutputResolution = {1920, 1080};
    uint32_t m_RngState = 0;
    uint32_t m_AdapterIndex = 0;
    float m_MouseSensitivity = 1.0f;
    uint8_t m_HalfTimeLimitReached = 2;
    bool m_Vsync = false;
    bool m_DebugAPI = false;
    bool m_DebugNRI = false;
    bool m_AlwaysActive = false;
    bool m_Resizable = false;

    // Private
private:
    void CursorMode(int32_t mode);

public:
    inline bool HasUserInterface() const {
        return m_ImguiRenderer != nullptr;
    }

    void InitCmdLineDefault(cmdline::parser& cmdLine);
    void ReadCmdLineDefault(cmdline::parser& cmdLine);
    bool Create(int32_t argc, char** argv, const char* windowTitle);
    void RenderLoop();

    // The frame loop split into steps, for platforms where the OS owns the loop (UIKit)
    bool RenderLoopStep(); // returns "false" when the loop must stop
    void EndRenderLoop();  // prints statistics

#if (NRIF_PLATFORM == NRIF_UIKIT)
    // The platform layer creates the window ("CAMetalLayer*") and passes it here before "Create", "outputResolution" is in pixels
    void SetNativeWindow(void* caMetalLayer, uint2 outputResolution, float contentScale);

    // Touch input: acts like the left mouse button, "x" and "y" are in pixels
    void SetTouch(float x, float y, bool pressed);
#endif

    // Input (not public)
public:
    std::array<bool, (size_t)Key::NUM> m_KeyState = {};
    std::array<bool, (size_t)Key::NUM> m_KeyToggled = {};
    std::array<bool, (size_t)Button::NUM> m_ButtonState = {};
    float2 m_MouseDelta = {};
    float2 m_MousePosPrev = {};
    float m_MouseWheel = 0.0f;

private:
    // UI
    nri::ImguiInterface m_iImgui = {};
    nri::Imgui* m_ImguiRenderer = nullptr;
    GLFWcursor* m_MouseCursors[ImGuiMouseCursor_COUNT] = {};

    // Rendering
    nri::Window m_NRIWindow = {};
    double m_TimeLimit = 1e38;
    double m_ActiveTime = 0.0;
    double m_ImguiTimeStampPrev = 0.0;
    uint32_t m_FrameNum = uint32_t(-1);
    uint32_t m_FrameIndex = 0;
#if (NRIF_PLATFORM == NRIF_UIKIT)
    float m_ContentScale = 1.0f;
#endif
};

#define _STRINGIFY(s) #s
#define STRINGIFY(s)  _STRINGIFY(s)

#define NRI_ABORT_ON_FAILURE(result) \
    if ((result) != nri::Result::SUCCESS) { \
        exit(NRIF_FAIL); \
    }

#define NRI_ABORT_ON_FALSE(result) \
    if (!(result)) { \
        exit(NRIF_FAIL); \
    }

#if (NRIF_PLATFORM == NRIF_UIKIT)
// UIKit owns the process entry point and the frame loop (see "Source/UIKit.mm")
int NRIF_UIKitMain(int argc, char** argv, SampleBase* (*createSample)(), const char* sampleName);

#    define SAMPLE_MAIN(className, memoryAllocationIndexForBreak) \
        static SampleBase* NRIF_CreateSample() { \
            return new className; \
        } \
        int main(int argc, char** argv) { \
            SampleBase::EnableMemoryLeakDetection(memoryAllocationIndexForBreak); \
            return NRIF_UIKitMain(argc, argv, NRIF_CreateSample, STRINGIFY(PROJECT_NAME)); \
        }
#else
#define SAMPLE_MAIN(className, memoryAllocationIndexForBreak) \
    SampleBase* g_sample = nullptr; \
    void Destroy() { \
        if (g_sample) \
            delete g_sample; \
    } \
    int main(int argc, char** argv) { \
        SampleBase::EnableMemoryLeakDetection(memoryAllocationIndexForBreak); \
        g_sample = new className; \
        atexit(Destroy); \
        bool result = g_sample->Create(argc, argv, STRINGIFY(PROJECT_NAME)); \
        if (result) \
            g_sample->RenderLoop(); \
        return result ? NRIF_OK : NRIF_FAIL; \
    }
#endif

#endif // __cplusplus

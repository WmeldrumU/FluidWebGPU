#include <stdio.h>
#include <stdlib.h>
#include <SDL3/SDL.h>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif // __EMSCRIPTEN__

#include "lib/sdl3webgpu.h"
#include "webgpu/webgpu.h"

typedef struct DeviceUserData
{
    WGPUDevice device;
    bool request_ended;
} DeviceUserData;

#define TIMEOUT_NS 5ull * 1000 * 1000 * 1000 // 5s

#define WGPU_STRVIEW(s) \
    (WGPUStringView) { .data = s, WGPU_STRLEN }

static void on_adapter_callback(WGPURequestAdapterStatus status,
                                WGPUAdapter adapter, WGPUStringView message,
                                WGPU_NULLABLE void *user_data1,
                                WGPU_NULLABLE void *user_data2)
{
    (void)user_data2;
    if (status == WGPURequestAdapterStatus_Success)
    {
        *(WGPUAdapter *)user_data1 = adapter;
    }
    else
    {
        printf("Adapter: %.*s\n", (int)message.length, message.data);
    }
}

static WGPUAdapter request_adapter_sync(WGPUInstance instance, const WGPURequestAdapterOptions *options)
{

    WGPUAdapter adapter = NULL;

    WGPURequestAdapterCallbackInfo callback_info = {
        .mode = WGPUCallbackMode_WaitAnyOnly,
        .callback = on_adapter_callback,
        .userdata1 = (void *)&adapter};

    WGPUFuture future = wgpuInstanceRequestAdapter(instance, options, callback_info);
    WGPUFutureWaitInfo wait_info = {.future = future};

    WGPUWaitStatus status = wgpuInstanceWaitAny(instance, 1, &wait_info, TIMEOUT_NS);

    if (status != WGPUWaitStatus_Success || !adapter)
    {
        printf("Adapter request failed (wait status %d)\n", (int)status);
        exit(EXIT_FAILURE);
    }
    printf("foo2\n");

    return adapter;
}

static void on_device_callback(WGPURequestDeviceStatus status, WGPUDevice device, WGPUStringView message,
                               void *user_data1, void *user_data2)
{
    if (status == WGPURequestDeviceStatus_Success)
    {
        *(WGPUDevice *)user_data1 = device;
    }
    else
    {
        printf("Could not get WebGPU devie: %s", message.data);
        exit(EXIT_FAILURE);
    }
}
static WGPUDevice request_device_sync(WGPUInstance instance, WGPUAdapter adapter,
                                      const WGPUDeviceDescriptor *descriptor)
{

    WGPUDevice device = NULL;

    WGPURequestDeviceCallbackInfo callback_info = {
        .mode = WGPUCallbackMode_WaitAnyOnly,
        .callback = on_device_callback,
        .userdata1 = (void *)&device};

    WGPUFuture future = wgpuAdapterRequestDevice(adapter, descriptor, callback_info);
    WGPUFutureWaitInfo wait_info = {.future = future};

    WGPUWaitStatus status = wgpuInstanceWaitAny(instance, 1, &wait_info, TIMEOUT_NS);

    if (status != WGPUWaitStatus_Success || !adapter)
    {
        printf("Device request failed (wait status %d)\n", (int)status);
        exit(EXIT_FAILURE);
    }
    printf("foo3\n");

    return device;
}

static void print_adapter_properties(WGPUAdapter adapter)
{
#define SV(s) (int)(s).length, (s).data

    WGPUAdapterInfo properties = {0};
    wgpuAdapterGetInfo(adapter, &properties);
    printf("Adapter properties:\n");
    printf(" - vendorID: %d\n", properties.vendorID);
    printf(" - vendorName: %.*s\n", SV(properties.vendor));
    printf(" - architecture: %.*s\n", SV(properties.architecture));
    printf(" - name: %.*s\n", SV(properties.device));
    printf(" - deviceID: %d\n", properties.deviceID);
    printf(" - driverDescription: %.*s\n", SV(properties.description));
    printf(" - adapterType: 0x%08x\n", properties.adapterType);
    printf(" - backendType: 0x%08x\n", properties.backendType);
    wgpuAdapterInfoFreeMembers(properties);
}

static void print_device_features(WGPUDevice device)
{
    WGPUSupportedFeatures features = {0};
    wgpuDeviceGetFeatures(device, &features); // allocates features.features

    printf("Device features:\n");
    for (size_t i = 0; i < features.featureCount; ++i)
    {
        printf(" - 0x%08x\n", (unsigned)features.features[i]);
    }

    wgpuSupportedFeaturesFreeMembers(features); // frees the array
}

int main(int argc, char **argv)
{
    // Set the hint BEFORE window creation or SDL_Init
    // SDL_SetHint(SDL_HINT_EMSCRIPTEN_KEYBOARD_ELEMENT, "#canvas");

    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        //     throw std::runtime_error(
        //         std::string("SDL_Init failed: ") + SDL_GetError());
        printf("SDL_Init failed: %s", SDL_GetError());
        exit(EXIT_FAILURE);
    }
    // SDL_Log("Success");

    const char *compiler = "Unknown Compiler";

#if defined(__EMSCRIPTEN__)
    compiler = "Emscripten (Clang)";
#elif defined(__clang__)
    compiler = "Clang";
#elif defined(__GNUC__)
    compiler = "GCC";
#elif defined(_MSC_VER)
    compiler = "MSVC";
#endif

    // SDL_LogDebug(SDL_LOG_CATEGORY_APPLICATION, "Build Compiler: %s\n", compiler);
    printf("Build Compiler: %s\n", compiler);

    SDL_Window *window = SDL_CreateWindow("FluidWebGPU", 1280, 720, SDL_WINDOW_RESIZABLE);
    WGPUInstanceFeatureName required_inst_features[] = {WGPUInstanceFeatureName_TimedWaitAny};
    // We create a descriptor
    WGPUInstanceDescriptor desc = {.requiredFeatureCount = 1, .requiredFeatures = required_inst_features};
    // WGPUInstanceDescriptor desc = {0};

    // We create the instance using this descriptor
    WGPUInstance instance = wgpuCreateInstance(&desc);
    SDL_assert(instance != NULL);
    WGPUSurface surface = SDL_GetWGPUSurface(instance, window);

    WGPURequestAdapterOptions options = {0};
    options.powerPreference = WGPUPowerPreference_HighPerformance;
    printf("Requesting adapter\n");
    WGPUAdapter adapter = request_adapter_sync(instance, &options);
    printf("Got adapter %p\n", (void *)adapter);

    WGPULimits limits = {0};

    bool success = wgpuAdapterGetLimits(adapter, &limits) == WGPUStatus_Success;

    if (success)
    {
        printf("Adapter limits:");
        printf("- maxTextureDimension1D: %u\n", limits.maxTextureDimension1D);
        printf("- maxTextureDimension2D: %u\n", limits.maxTextureDimension2D);
        printf("- maxTextureDimension3D: %u\n", limits.maxTextureDimension3D);
        printf("- maxTextureArrayLayers: %u\n", limits.maxTextureArrayLayers);
    }
    else
    {
        printf("ERROR\n");
    }
    // renderer = SDL_CreateRenderer(window, nullptr);

    WGPUSupportedFeatures features = {0};

    // Get adapter features. This may allocate memory that we must later free with wgpuSupportedFeaturesFreeMembers()
    wgpuAdapterGetFeatures(adapter, &features);

    printf("Adapter features:\n");
    for (size_t i = 0; i < features.featureCount; ++i)
    {
        printf(" - 0x%08x\n", features.features[i]);
    }
    wgpuSupportedFeaturesFreeMembers(features);

    print_adapter_properties(adapter);
    WGPULimits required_limits = WGPU_LIMITS_INIT;
    WGPUDeviceDescriptor device_desriptor = {
        .nextInChain = NULL,
        .label = WGPU_STRVIEW("FluidWebGPUDevice"),
        .requiredFeatureCount = 0,
        .requiredLimits = &required_limits,
        .defaultQueue.nextInChain = NULL,
        .defaultQueue.label = WGPU_STRVIEW("default queue"),
        .deviceLostCallbackInfo = NULL};

    WGPUDevice device = request_device_sync(instance, adapter, &device_desriptor);
    print_device_features(device);

    wgpuDeviceRelease(device);
    wgpuAdapterRelease(adapter);
    wgpuSurfaceRelease(surface);
    SDL_DestroyWindow(window);
    SDL_Quit();
    wgpuInstanceRelease(instance);
    return 0;
}
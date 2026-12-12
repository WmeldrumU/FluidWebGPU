#include <stdio.h>
#include <stdlib.h>
#include <SDL3/SDL.h>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif // __EMSCRIPTEN__

#include "lib/sdl3webgpu.h"
#include "webgpu/webgpu.h"
#include "sync_request.h"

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

    // Instance
    WGPUInstanceFeatureName required_inst_features[] = {WGPUInstanceFeatureName_TimedWaitAny};
    WGPUInstanceDescriptor desc = {
        .requiredFeatureCount = 1,
        .requiredFeatures = required_inst_features};
    WGPUInstance instance = wgpuCreateInstance(&desc);
    SDL_assert(instance != NULL);

    WGPUSurface surface = SDL_GetWGPUSurface(instance, window);

    // Adapter
    WGPURequestAdapterOptions adapter_options = {
        .powerPreference = WGPUPowerPreference_HighPerformance,
        .compatibleSurface = surface};
    WGPUAdapter adapter = request_adapter_sync(instance, &adapter_options);
    print_adapter_properties(adapter);

    // Device
    WGPULimits required_limits = WGPU_LIMITS_INIT;
    WGPUDeviceDescriptor device_desriptor = {
        .label = WGPU_STRVIEW("FluidWebGPUDevice"),
        .requiredLimits = &required_limits,
        .defaultQueue.label = WGPU_STRVIEW("default queue"),
        .deviceLostCallbackInfo = {
            .mode = WGPUCallbackMode_AllowSpontaneous,
            .callback = on_device_lost},
        .uncapturedErrorCallbackInfo = {.callback = on_uncaptured_error}};

    WGPUDevice device = request_device_sync(instance, adapter, &device_desriptor);
    print_device_features(device);
    // now that we have a device we don't need the adapter
    wgpuAdapterRelease(adapter);

    // Queue
    WGPUQueue queue = wgpuDeviceGetQueue(device);

    WGPUCommandEncoderDescriptor encoder_descriptor = {.label = WGPU_STRVIEW("My command encoder")};
    WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(device, &encoder_descriptor);
    // wgpuCommandEncoderInsertDebugMarker(encoder, WGPU_STRVIEW("Do one thing"));

    WGPUCommandBufferDescriptor cmd_descriptor = {.label = WGPU_STRVIEW("Command buffer")};
    WGPUCommandBuffer command = wgpuCommandEncoderFinish(encoder, &cmd_descriptor);
    wgpuCommandEncoderRelease(encoder);

    printf("Submitting command...\n");
    queue_submit_sync(instance, queue, 1, &command);
    printf("Command finished.\n");
    wgpuCommandBufferRelease(command);

    // Cleanup
    wgpuDeviceRelease(device);
    wgpuSurfaceRelease(surface);
    SDL_DestroyWindow(window);
    SDL_Quit();
    wgpuInstanceRelease(instance);
    return 0;
}
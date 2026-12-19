#include <stdio.h>
#include <stdlib.h>
#include <SDL3/SDL.h>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif // __EMSCRIPTEN__

#include "lib/sdl3webgpu.h"
#include "webgpu/webgpu.h"
#include "sync_request.h"

#define WINDOW_WIDTH 1280
#define WINDOW_HEIGHT 720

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

    SDL_Window *window = SDL_CreateWindow("FluidWebGPU", WINDOW_WIDTH, WINDOW_HEIGHT, SDL_WINDOW_RESIZABLE);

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

    // Queue
    WGPUQueue queue = wgpuDeviceGetQueue(device);

    WGPUCommandEncoderDescriptor encoder_descriptor = {.label = WGPU_STRVIEW("My command encoder")};
    WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(device, &encoder_descriptor);
    wgpuCommandEncoderInsertDebugMarker(encoder, WGPU_STRVIEW("Do one thing"));

    WGPUCommandBufferDescriptor cmd_descriptor = {.label = WGPU_STRVIEW("Command buffer")};
    WGPUCommandBuffer command = wgpuCommandEncoderFinish(encoder, &cmd_descriptor);
    wgpuCommandEncoderRelease(encoder);

    printf("Submitting command...\n");
    queue_submit_sync(instance, queue, 1, &command);
    printf("Command finished.\n");
    wgpuQueueRelease(queue);
    wgpuCommandBufferRelease(command);

    // configure surface
    WGPUSurfaceConfiguration surface_config = WGPU_SURFACE_CONFIGURATION_INIT;
    surface_config.width = WINDOW_WIDTH;
    surface_config.height = WINDOW_HEIGHT;

    WGPUSurfaceCapabilities capabilities = WGPU_SURFACE_CAPABILITIES_INIT;
    wgpuSurfaceGetCapabilities(surface, adapter, &capabilities);

    WGPUTextureFormat surface_format = WGPUTextureFormat_Undefined;
    if (capabilities.formatCount > 0)
    {
        surface_format = capabilities.formats[0];
    }
    wgpuSurfaceCapabilitiesFreeMembers(capabilities);
    surface_config.format = surface_format;
    surface_config.usage = WGPUTextureUsage_RenderAttachment;
    surface_config.device = device;
    surface_config.presentMode = WGPUPresentMode_Fifo;
    surface_config.alphaMode = WGPUCompositeAlphaMode_Auto;
    wgpuSurfaceConfigure(surface, &surface_config);
    wgpuAdapterRelease(adapter);

    // end of initialization

    bool should_close = false;
    SDL_Event event;
    while (!should_close)
    {
        while (SDL_PollEvent(&event))
        {
            switch (event.type)
            {
            case SDL_EVENT_QUIT:
            {
                should_close = true;
                break;
            }
            default:
                break;
            }
        }

        // Get the surface texture
        WGPUSurfaceTexture surface_tex = WGPU_SURFACE_TEXTURE_INIT;
        wgpuSurfaceGetCurrentTexture(surface, &surface_tex);

        if (surface_tex.status != WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal &&
            surface_tex.status != WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal)
        {
            printf("Error when getting surface texture %x", surface_tex.status);
            continue;
        }

        WGPUTextureViewDescriptor view_descriptor = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
        view_descriptor.label = WGPU_STRVIEW("Surface texture view");
        view_descriptor.format = wgpuTextureGetFormat(surface_tex.texture);
        view_descriptor.dimension = WGPUTextureViewDimension_2D;
        view_descriptor.mipLevelCount = 1;
        view_descriptor.arrayLayerCount = 1;
        view_descriptor.aspect = WGPUTextureAspect_All;
        WGPUTextureView target_view = wgpuTextureCreateView(surface_tex.texture, &view_descriptor);
        wgpuTextureRelease(surface_tex.texture);

        // Create a command encoder for the draw call
        WGPUCommandEncoderDescriptor encoder_desc = {.label = WGPU_STRVIEW("Draw command encoder")};
        WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(device, &encoder_desc);

        WGPURenderPassColorAttachment color_attachment = {
            .view = target_view,
            .loadOp = WGPULoadOp_Clear,
            .storeOp = WGPUStoreOp_Store,
            .clearValue = {0.4, 0.5, 0.6, 1.0},
            .depthSlice = WGPU_DEPTH_SLICE_UNDEFINED};

        // This will clear the screen with the color we provide
        WGPURenderPassDescriptor render_pass_desc = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
        render_pass_desc.colorAttachmentCount = 1;
        render_pass_desc.colorAttachments = &color_attachment;

        // Create render pass, end it immediately, we just use it for clear color
        WGPURenderPassEncoder render_pass = wgpuCommandEncoderBeginRenderPass(encoder, &render_pass_desc);
        wgpuRenderPassEncoderEnd(render_pass);
        wgpuRenderPassEncoderRelease(render_pass);

        // Finally encode and submit the render pass
        WGPUCommandBufferDescriptor cmd_buffer_desc = WGPU_COMMAND_BUFFER_DESCRIPTOR_INIT;
        cmd_buffer_desc.label = WGPU_STRVIEW("Command Buffer");
        WGPUCommandBuffer command_buffer = wgpuCommandEncoderFinish(encoder, &cmd_buffer_desc);
        wgpuCommandEncoderRelease(encoder);

        printf("submitting command\n");
        wgpuQueueSubmit(queue, 1, &command_buffer);
        wgpuCommandBufferRelease(command_buffer);
        printf("Command submitted\n");

        wgpuTextureViewRelease(target_view);
#ifdef __EMSCRIPTEN__
        emscripten_sleep(0);
#else
        wgpuSurfacePresent(surface);
#endif // __EMSCRIPTEN__

        wgpuInstanceProcessEvents(instance);
    }

    // Cleanup
    wgpuSurfaceUnconfigure(surface);
    wgpuDeviceRelease(device);
    wgpuSurfaceRelease(surface);
    SDL_DestroyWindow(window);
    SDL_Quit();
    wgpuInstanceRelease(instance);
    return 0;
}
#ifndef SYNC_REQUEST_H
#define SYNC_REQUEST_H

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <webgpu/webgpu.h>

#include "printing.h" // for SV() macro

#define WGPU_TIMEOUT_NS (5ull * 1000 * 1000 * 1000) // 5s

#ifndef WGPU_STRVIEW
#define WGPU_STRVIEW(s) ((WGPUStringView){.data = (s), .length = WGPU_STRLEN})
#endif

// Callbacks
static void on_adapter_request(WGPURequestAdapterStatus status, WGPUAdapter adapter,
                               WGPUStringView message, void *userdata1, void *userdata2)
{
    (void)userdata2;
    if (status == WGPURequestAdapterStatus_Success)
    {
        *(WGPUAdapter *)userdata1 = adapter;
    }
    else
    {
        printf("Adapter request error (%d): %.*s\n", (int)status, SV(message));
    }
}

static void on_device_request(WGPURequestDeviceStatus status, WGPUDevice device,
                              WGPUStringView message, void *userdata1, void *userdata2)
{
    (void)userdata2;
    if (status == WGPURequestDeviceStatus_Success)
    {
        *(WGPUDevice *)userdata1 = device;
    }
    else
    {
        printf("Device request error (%d): %.*s\n", (int)status, SV(message));
    }
}

static void on_device_lost(WGPUDevice const *device, WGPUDeviceLostReason reason,
                           WGPUStringView message, void *userdata1, void *userdata2)
{
    (void)device;
    (void)userdata1;
    (void)userdata2;
    if (reason == WGPUDeviceLostReason_Destroyed)
        return; // expected on shutdown
    printf("Device lost (reason %d): %.*s\n", (int)reason, SV(message));
}

static void on_uncaptured_error(WGPUDevice const *device, WGPUErrorType type,
                                WGPUStringView message, void *userdata1, void *userdata2)
{
    (void)device;
    (void)userdata1;
    (void)userdata2;
    printf("Uncaptured WebGPU error (%d): %.*s\n", (int)type, SV(message));
}

static void on_queue_work_done(WGPUQueueWorkDoneStatus status, WGPUStringView message,
                               void *userdata1, void *userdata2)
{
    (void)userdata2;
    *(WGPUQueueWorkDoneStatus *)(userdata1) = status;
    if (status != WGPUQueueWorkDoneStatus_Success)
    {
        printf("Queue work done error (%d): %.*s\n", (int)status, SV(message));
    }
}

static void wait_for_future(WGPUInstance instance, WGPUFuture future, const char *what)
{
    WGPUFutureWaitInfo wait_info = {.future = future};
    WGPUWaitStatus status = wgpuInstanceWaitAny(instance, 1, &wait_info, WGPU_TIMEOUT_NS);
    if (status != WGPUWaitStatus_Success || !wait_info.completed)
    {
        printf("%s: wait failed (wait status %d)\n", what, (int)status);
        exit(EXIT_FAILURE);
    }
}

// "Synchronous" requests

static WGPUAdapter request_adapter_sync(WGPUInstance instance,
                                        const WGPURequestAdapterOptions *options)
{
    WGPUAdapter adapter = NULL;
    WGPURequestAdapterCallbackInfo info = {
        .mode = WGPUCallbackMode_WaitAnyOnly,
        .callback = on_adapter_request,
        .userdata1 = &adapter};

    wait_for_future(instance, wgpuInstanceRequestAdapter(instance, options, info), "Adapter request");
    if (!adapter)
        exit(EXIT_FAILURE);
    return adapter;
}

static WGPUDevice request_device_sync(WGPUInstance instance, WGPUAdapter adapter,
                                      const WGPUDeviceDescriptor *descriptor)
{
    WGPUDevice device = NULL;
    WGPURequestDeviceCallbackInfo info = {
        .mode = WGPUCallbackMode_WaitAnyOnly,
        .callback = on_device_request,
        .userdata1 = &device};

    wait_for_future(instance, wgpuAdapterRequestDevice(adapter, descriptor, info), "Device request");
    if (!device)
        exit(EXIT_FAILURE);
    return device;
}

// Submit command buffers and block until the GPU has finished them.
// OnSubmittedWorkDone only covers work submitted BEFORE it is called, so the
// order here matters: submit first, then register the callback, then wait.
static void queue_submit_sync(WGPUInstance instance, WGPUQueue queue,
                              size_t count, const WGPUCommandBuffer *commands)
{
    wgpuQueueSubmit(queue, count, commands);

    WGPUQueueWorkDoneStatus status = WGPUQueueWorkDoneStatus_Error;
    WGPUQueueWorkDoneCallbackInfo info = {
        .mode = WGPUCallbackMode_WaitAnyOnly,
        .callback = on_queue_work_done,
        .userdata1 = &status};

    wait_for_future(instance, wgpuQueueOnSubmittedWorkDone(queue, info), "Queue submit");
    if (status != WGPUQueueWorkDoneStatus_Success)
    {
        exit(EXIT_FAILURE);
    }
}

#endif // SYNC_REQUEST_H

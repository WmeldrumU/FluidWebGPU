#ifndef PRINTING_H
#define PRINTING_H

#include <webgpu/webgpu.h>
#include <stdio.h>

#define SV(s) (int)(s).length, (s).data

static void print_adapter_properties(WGPUAdapter adapter)
{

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

#endif // PRINTING_H
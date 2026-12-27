#define VK_USE_PLATFORM_ANDROID_KHR
#include <android/native_activity.h>
#include <android/native_window.h>
#include <android/log.h>
#include <vulkan/vulkan.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "TLOU", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "TLOU", __VA_ARGS__)

static VkInstance instance = VK_NULL_HANDLE;
static VkSurfaceKHR surface = VK_NULL_HANDLE;

static void cleanup() {
    if (surface && instance) {
        vkDestroySurfaceKHR(instance, surface, nullptr);
        surface = VK_NULL_HANDLE;
    }
    if (instance) {
        vkDestroyInstance(instance, nullptr);
        instance = VK_NULL_HANDLE;
    }
}

static void onWindowCreated(ANativeActivity*, ANativeWindow* window) {
    LOGI("Janela Android criada: %dx%d",
         ANativeWindow_getWidth(window),
         ANativeWindow_getHeight(window));

    const char* extensions[] = {
        VK_KHR_SURFACE_EXTENSION_NAME,
        VK_KHR_ANDROID_SURFACE_EXTENSION_NAME
    };

    VkApplicationInfo app{};
    app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.pApplicationName = "TLOU Native";
    app.apiVersion = VK_API_VERSION_1_0;

    VkInstanceCreateInfo ci{};
    ci.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    ci.pApplicationInfo = &app;
    ci.enabledExtensionCount = 2;
    ci.ppEnabledExtensionNames = extensions;

    VkResult result = vkCreateInstance(&ci, nullptr, &instance);
    if (result != VK_SUCCESS) {
        LOGE("vkCreateInstance falhou: %d", result);
        return;
    }

    auto createSurface =
        reinterpret_cast<PFN_vkCreateAndroidSurfaceKHR>(
            vkGetInstanceProcAddr(instance, "vkCreateAndroidSurfaceKHR"));

    if (!createSurface) {
        LOGE("Extensao Android Surface indisponivel");
        cleanup();
        return;
    }

    VkAndroidSurfaceCreateInfoKHR sci{};
    sci.sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR;
    sci.window = window;

    result = createSurface(instance, &sci, nullptr, &surface);
    if (result != VK_SUCCESS) {
        LOGE("Criacao da superficie falhou: %d", result);
        cleanup();
        return;
    }

    uint32_t count = 0;
    result = vkEnumeratePhysicalDevices(instance, &count, nullptr);
    if (result != VK_SUCCESS || count == 0) {
        LOGE("Nenhuma GPU Vulkan encontrada");
        cleanup();
        return;
    }

    VkPhysicalDevice devices[8]{};
    if (count > 8) count = 8;
    vkEnumeratePhysicalDevices(instance, &count, devices);

    for (uint32_t i = 0; i < count; ++i) {
        VkPhysicalDeviceProperties props{};
        vkGetPhysicalDeviceProperties(devices[i], &props);
        LOGI("GPU: %s | Vulkan %u.%u.%u", props.deviceName,
             VK_VERSION_MAJOR(props.apiVersion),
             VK_VERSION_MINOR(props.apiVersion),
             VK_VERSION_PATCH(props.apiVersion));

        uint32_t qcount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &qcount, nullptr);
        VkQueueFamilyProperties queues[16]{};
        if (qcount > 16) qcount = 16;
        vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &qcount, queues);

        for (uint32_t q = 0; q < qcount; ++q) {
            VkBool32 supported = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(devices[i], q, surface, &supported);
            if ((queues[q].queueFlags & VK_QUEUE_GRAPHICS_BIT) && supported) {
                LOGI("Fila grafica %u suporta a janela Vulkan", q);
            }
        }
    }
    LOGI("SUPERFICIE VULKAN ANDROID CRIADA");
}

static void onWindowDestroyed(ANativeActivity*, ANativeWindow*) {
    cleanup();
    LOGI("Janela destruida");
}

extern "C" __attribute__((visibility("default")))
void ANativeActivity_onCreate(ANativeActivity* activity, void* savedState,
                              size_t savedStateSize) {
    (void)savedState;
    (void)savedStateSize;
    activity->callbacks->onNativeWindowCreated = onWindowCreated;
    activity->callbacks->onNativeWindowDestroyed = onWindowDestroyed;
    LOGI("TLOU Native iniciado");
}

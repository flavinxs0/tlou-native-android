#define VK_USE_PLATFORM_ANDROID_KHR
#include <android/native_activity.h>
#include <android/native_window.h>
#include <android/log.h>
#include <vulkan/vulkan.h>
#include <cstring>
#include <vector>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "TLOU", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "TLOU", __VA_ARGS__)

static VkInstance g_instance = VK_NULL_HANDLE;
static VkSurfaceKHR g_surface = VK_NULL_HANDLE;

static void destroy_vulkan() {
    if (g_surface != VK_NULL_HANDLE && g_instance != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(g_instance, g_surface, nullptr);
        g_surface = VK_NULL_HANDLE;
    }
    if (g_instance != VK_NULL_HANDLE) {
        vkDestroyInstance(g_instance, nullptr);
        g_instance = VK_NULL_HANDLE;
    }
}

static bool has_instance_extension(const char* wanted) {
    uint32_t count = 0;
    VkResult result = vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr);
    if (result != VK_SUCCESS) {
        LOGE("Enumeracao de extensoes falhou: %d", result);
        return false;
    }

    // Keep this diagnostic probe bounded and avoid allocating from a driver-
    // supplied count without a sanity limit.
    if (count > 4096) {
        LOGE("Quantidade inesperada de extensoes: %u", count);
        return false;
    }

    std::vector<VkExtensionProperties> extensions(count);
    result = vkEnumerateInstanceExtensionProperties(nullptr, &count, extensions.data());
    if (result != VK_SUCCESS) {
        LOGE("Leitura de extensoes falhou: %d", result);
        return false;
    }

    for (uint32_t i = 0; i < count; ++i) {
        if (std::strcmp(extensions[i].extensionName, wanted) == 0) {
            return true;
        }
    }
    LOGE("Extensao Vulkan ausente: %s", wanted);
    return false;
}

static void on_window_created(ANativeActivity*, ANativeWindow* window) {
    LOGI("WINDOW_CREATED: %dx%d",
         ANativeWindow_getWidth(window), ANativeWindow_getHeight(window));

    destroy_vulkan();

    if (!has_instance_extension(VK_KHR_SURFACE_EXTENSION_NAME) ||
        !has_instance_extension(VK_KHR_ANDROID_SURFACE_EXTENSION_NAME)) {
        LOGE("Extensoes obrigatorias indisponiveis");
        return;
    }

    const char* extensions[] = {
        VK_KHR_SURFACE_EXTENSION_NAME,
        VK_KHR_ANDROID_SURFACE_EXTENSION_NAME
    };

    VkApplicationInfo app{};
    app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.pApplicationName = "TLOU Native Diagnostic";
    app.applicationVersion = 1;
    app.engineVersion = 1;
    app.apiVersion = VK_API_VERSION_1_0;

    VkInstanceCreateInfo create_info{};
    create_info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    create_info.pApplicationInfo = &app;
    create_info.enabledExtensionCount = 2;
    create_info.ppEnabledExtensionNames = extensions;

    VkResult result = vkCreateInstance(&create_info, nullptr, &g_instance);
    LOGI("vkCreateInstance -> %d", result);
    if (result != VK_SUCCESS) {
        g_instance = VK_NULL_HANDLE;
        return;
    }

    auto create_android_surface =
        reinterpret_cast<PFN_vkCreateAndroidSurfaceKHR>(
            vkGetInstanceProcAddr(g_instance, "vkCreateAndroidSurfaceKHR"));
    if (!create_android_surface) {
        LOGE("vkCreateAndroidSurfaceKHR nao foi carregada");
        destroy_vulkan();
        return;
    }

    VkAndroidSurfaceCreateInfoKHR surface_info{};
    surface_info.sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR;
    surface_info.window = window;

    result = create_android_surface(g_instance, &surface_info, nullptr, &g_surface);
    LOGI("vkCreateAndroidSurfaceKHR -> %d", result);
    if (result != VK_SUCCESS) {
        g_surface = VK_NULL_HANDLE;
        destroy_vulkan();
        return;
    }

    uint32_t device_count = 0;
    result = vkEnumeratePhysicalDevices(g_instance, &device_count, nullptr);
    LOGI("vkEnumeratePhysicalDevices(count) -> %d, count=%u", result, device_count);
    if (result != VK_SUCCESS || device_count == 0 || device_count > 64) {
        LOGE("Lista de GPUs invalida ou vazia");
        destroy_vulkan();
        return;
    }

    VkPhysicalDevice devices[64]{};
    result = vkEnumeratePhysicalDevices(g_instance, &device_count, devices);
    LOGI("vkEnumeratePhysicalDevices(data) -> %d", result);
    if (result != VK_SUCCESS) {
        destroy_vulkan();
        return;
    }

    auto get_surface_support =
        reinterpret_cast<PFN_vkGetPhysicalDeviceSurfaceSupportKHR>(
            vkGetInstanceProcAddr(g_instance, "vkGetPhysicalDeviceSurfaceSupportKHR"));
    if (!get_surface_support) {
        LOGE("vkGetPhysicalDeviceSurfaceSupportKHR nao foi carregada");
        destroy_vulkan();
        return;
    }

    bool found_graphics_present = false;
    for (uint32_t i = 0; i < device_count; ++i) {
        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(devices[i], &properties);
        LOGI("GPU[%u]: %s | API %u.%u.%u", i, properties.deviceName,
             VK_VERSION_MAJOR(properties.apiVersion),
             VK_VERSION_MINOR(properties.apiVersion),
             VK_VERSION_PATCH(properties.apiVersion));

        uint32_t queue_count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &queue_count, nullptr);
        if (queue_count == 0 || queue_count > 128) {
            LOGE("Quantidade de filas invalida: %u", queue_count);
            continue;
        }

        VkQueueFamilyProperties queues[128]{};
        vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &queue_count, queues);
        for (uint32_t q = 0; q < queue_count; ++q) {
            VkBool32 present = VK_FALSE;
            result = get_surface_support(devices[i], q, g_surface, &present);
            LOGI("GPU[%u] fila[%u]: flags=0x%x present=%u result=%d",
                 i, q, queues[q].queueFlags, present, result);
            if (result == VK_SUCCESS &&
                (queues[q].queueFlags & VK_QUEUE_GRAPHICS_BIT) && present) {
                found_graphics_present = true;
            }
        }
    }

    LOGI("VULKAN_DIAGNOSTIC_DONE: graphics+present=%s",
         found_graphics_present ? "yes" : "no");
}

static void on_window_destroyed(ANativeActivity*, ANativeWindow*) {
    LOGI("WINDOW_DESTROYED");
    destroy_vulkan();
}

static void on_destroy(ANativeActivity*) {
    LOGI("ACTIVITY_DESTROY");
    destroy_vulkan();
}

static void on_start(ANativeActivity*) { LOGI("ACTIVITY_START"); }
static void on_resume(ANativeActivity*) { LOGI("ACTIVITY_RESUME"); }
static void on_pause(ANativeActivity*) { LOGI("ACTIVITY_PAUSE"); }
static void on_stop(ANativeActivity*) { LOGI("ACTIVITY_STOP"); }

extern "C" __attribute__((visibility("default")))
void ANativeActivity_onCreate(ANativeActivity* activity, void* saved_state,
                              size_t saved_state_size) {
    (void)saved_state;
    (void)saved_state_size;

    if (!activity || !activity->callbacks) {
        LOGE("ANativeActivity ou callbacks nulos");
        return;
    }

    activity->callbacks->onStart = on_start;
    activity->callbacks->onResume = on_resume;
    activity->callbacks->onPause = on_pause;
    activity->callbacks->onStop = on_stop;
    activity->callbacks->onDestroy = on_destroy;
    activity->callbacks->onNativeWindowCreated = on_window_created;
    activity->callbacks->onNativeWindowDestroyed = on_window_destroyed;

    LOGI("ACTIVITY_CREATE: callbacks registrados");
}

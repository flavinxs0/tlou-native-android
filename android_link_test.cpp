#include <android/native_activity.h>
#include <android/log.h>
#include <vulkan/vulkan.h>

extern "C" __attribute__((visibility("default")))
void android_link_test(ANativeActivity* activity) {
    __android_log_print(ANDROID_LOG_INFO, "TLOU", "Android ARM64 OK");
    if (activity) ANativeActivity_finish(activity);

    uint32_t version = 0;
    vkEnumerateInstanceVersion(&version);
}

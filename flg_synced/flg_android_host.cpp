#include <jni.h>
#include <android/native_window.h>
#include <android/native_window_jni.h>
#include <android/log.h>
#include <mutex>
#include <sstream>
#include <string>

namespace {
constexpr const char* TAG = "FLG-ANDROID-HOST";
std::mutex window_mutex;
ANativeWindow* active_window = nullptr;
unsigned long long generation = 0;

void release_window_locked() {
    if (active_window) {
        ANativeWindow_release(active_window);
        active_window = nullptr;
    }
}
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_factoryline_flgforge_NativeSurfaceBridge_nativeSetSurface(
    JNIEnv* env, jclass, jobject surface) {
    if (!surface) return JNI_FALSE;

    ANativeWindow* candidate = ANativeWindow_fromSurface(env, surface);
    if (!candidate) return JNI_FALSE;

    {
        std::lock_guard<std::mutex> lock(window_mutex);
        release_window_locked();
        active_window = candidate;
        ++generation;
    }

    __android_log_print(ANDROID_LOG_INFO, TAG, "Native window attached");
    return JNI_TRUE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_factoryline_flgforge_NativeSurfaceBridge_nativeClearSurface(
    JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(window_mutex);
    release_window_locked();
    ++generation;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_factoryline_flgforge_NativeSurfaceBridge_nativeGetState(
    JNIEnv* env, jclass) {
    std::ostringstream out;
    {
        std::lock_guard<std::mutex> lock(window_mutex);
        out << "{\"native_window_attached\":"
            << (active_window ? "true" : "false")
            << ",\"generation\":" << generation;

        if (active_window) {
            out << ",\"width\":" << ANativeWindow_getWidth(active_window)
                << ",\"height\":" << ANativeWindow_getHeight(active_window)
                << ",\"format\":" << ANativeWindow_getFormat(active_window);
        }

        out << ",\"surface_created\":false"
            << ",\"swapchain_created\":false"
            << ",\"frame_presented\":false"
            << ",\"gpu_dispatch_enabled\":false}";
    }
    return env->NewStringUTF(out.str().c_str());
}

extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM*, void*) {
    __android_log_print(ANDROID_LOG_INFO, TAG, "FLG JNI loaded");
    return JNI_VERSION_1_6;
}


#include <dlfcn.h>
#include "art.h"
#include "fake_dlfcn.h"

//
// Created by hiyasame on 2025/8/19.
//

void (*copyFrom)(ArtMethod, ArtMethod, size_t) = nullptr;
jclass methodClazz = nullptr;
jfieldID artMethodField = nullptr;
uintptr_t entryPointFromQuickCompiledCodeOffset = 0;
uintptr_t accessFlagsOffset = 0;
void* art_quick_to_interpreter_bridge = nullptr;
bool (*compileMethod)(ArtMethod, Thread, uint32_t /** kind **/, bool) = nullptr;
Thread (*currentThread)() = nullptr;

ArtMethod JMethodAsArtMethod(JNIEnv* env, jobject method) {
    if (methodClazz == nullptr || artMethodField == nullptr) {
        methodClazz = env->FindClass("java/lang/reflect/Method");
        artMethodField = env->GetFieldID(methodClazz, "artMethod", "J");
    }
    return reinterpret_cast<ArtMethod>(env->GetLongField(method, artMethodField));
}

uintptr_t LocateEntryPointFromQuickCompiledCodeOffset(JNIEnv* env) {
    if (entryPointFromQuickCompiledCodeOffset == 0) {
        jclass clazz = env->FindClass("com/gmail/coldrain608/hook/ARTHook");
        jmethodID methodId = env->GetStaticMethodID(clazz, "replaceMethodNative", "(Ljava/lang/Class;Ljava/lang/reflect/Method;Ljava/lang/reflect/Method;)Ljava/lang/reflect/Method;");
        jobject method = env->ToReflectedMethod(clazz, methodId, true);
        ArtMethod artMethod = JMethodAsArtMethod(env, method);
        auto funcAddress = reinterpret_cast<uintptr_t>(Java_com_gmail_coldrain608_hook_ARTHook_replaceMethodNative);
        // 从 artMethod 开始扫描 funcAddress，扫到的位置即 data_ 字段，再加上一个指针即可得到 entry_point_from_quick_compiled_code_ 字段的位置
        auto* cur = reinterpret_cast<char *>(artMethod);
        // 最多扫描 1024 个字节
        while (cur < reinterpret_cast<char *>(funcAddress) + 1024) {
            auto* ptr = reinterpret_cast<uintptr_t *>(cur);
            if (*ptr == funcAddress) {
                break;
            }
            cur += 1;
        }
        // 得到 data_ 的地址
        auto ptr = reinterpret_cast<uintptr_t>(cur);
        // 加上一个 sizeof(void*) 就是 entry_point_from_quick_compiled_code_ 的地址
        // 再减去起始位置，得到 offset
        entryPointFromQuickCompiledCodeOffset = ptr + sizeof(void*) - reinterpret_cast<uintptr_t>(artMethod);
    }
    return entryPointFromQuickCompiledCodeOffset;
}

void ArtMethod_CopyFrom(ArtMethod dest, ArtMethod src) {
    if (copyFrom == nullptr) {
        void* handle = dlopen_ex("libart.so", RTLD_NOW);
        void* sym = dlsym_ex(handle, "_ZN3art9ArtMethod8CopyFromEPS0_NS_11PointerSizeE");
        copyFrom = reinterpret_cast<void (*)(ArtMethod, ArtMethod, size_t)>(sym);
    }
    copyFrom(dest, src, sizeof(void *));
}

uintptr_t LocateAccessFlagsOffset(JNIEnv* env) {
    if (accessFlagsOffset == 0) {
        jclass clazz = env->FindClass("com/gmail/coldrain608/hook/ARTHook");
        jmethodID methodId = env->GetStaticMethodID(clazz, "replaceMethodNative", "(Ljava/lang/Class;Ljava/lang/reflect/Method;Ljava/lang/reflect/Method;)Ljava/lang/reflect/Method;");
        jobject method = env->ToReflectedMethod(clazz, methodId, true);
        auto methodClazz = env->FindClass("java/lang/reflect/Method");
        auto getModifiers = env->GetMethodID(methodClazz, "getModifiers", "()I");
        uint32_t flags = env->CallIntMethod(method, getModifiers);
        ArtMethod artMethod = JMethodAsArtMethod(env, method);
        auto cur = reinterpret_cast<uint8_t *>(artMethod);
        while (cur < reinterpret_cast<uint8_t *>(artMethod) + 1024) {
            auto* ptr = reinterpret_cast<uint32_t *>(cur);
            if (*ptr == flags) {
                break;
            }
            cur += 1;
        }
        auto ptr = reinterpret_cast<uintptr_t>(cur);
        accessFlagsOffset = ptr - reinterpret_cast<uintptr_t>(artMethod);
    }
    return accessFlagsOffset;
}


uint32_t GetAccessFlags(JNIEnv *env, ArtMethod method) {
    return *reinterpret_cast<uint32_t *>(reinterpret_cast<uintptr_t >(method) + LocateAccessFlagsOffset(env));
}

void SetAccessFlags(JNIEnv *env, ArtMethod method, uint32_t flags) {
    *reinterpret_cast<uint32_t *>(reinterpret_cast<uintptr_t >(method) + LocateAccessFlagsOffset(env)) = flags;
}

void* GetArtQuickToInterpreterBridge(JNIEnv *env) {
    // 抽象方法的 entry 一定是这个，因为抽象方法没有可以编译的 body
    if (art_quick_to_interpreter_bridge == nullptr) {
        jclass clazz = env->FindClass("com/gmail/coldrain608/hook/ARTHook$M");
        jmethodID methodId = env->GetMethodID(clazz, "m", "()V");
        jobject method = env->ToReflectedMethod(clazz, methodId, false);
        ArtMethod artMethod = JMethodAsArtMethod(env, method);
        art_quick_to_interpreter_bridge = GetQuickEntry(env, artMethod);
    }
    return art_quick_to_interpreter_bridge;
}

void* GetQuickEntry(JNIEnv *env, ArtMethod method) {
    return reinterpret_cast<void *>(*reinterpret_cast<uintptr_t *>(reinterpret_cast<uintptr_t>(method) + LocateEntryPointFromQuickCompiledCodeOffset(env)));
}

Thread CurrentArtThread() {
    if (currentThread == nullptr) {
        void* handle = dlopen_ex("libart.so", RTLD_NOW);
        currentThread = reinterpret_cast<typeof currentThread>(dlsym_ex(handle, "_ZN3art6Thread14CurrentFromGdbEv"));
    }
    return currentThread();
}

//bool CompileMethod(ArtMethod method, uint32_t kind, bool prejit) {
//    if (compileMethod == nullptr) {
//        void* handle = dlopen_ex("libart.so", RTLD_NOW);
//        compileMethod = reinterpret_cast<typeof compileMethod>(dlsym_ex(handle, "_ZN3art3jit3Jit13CompileMethodEPNS_9ArtMethodEPNS_6ThreadENS_15CompilationKindEb"));
//    }
//    return compileMethod(method, CurrentArtThread(), )
//}
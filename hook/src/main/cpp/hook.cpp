#include <jni.h>
#include <string>
#include <sys/mman.h>
#include <dlfcn.h>
#include "fake_dlfcn.h"
#include "art.h"
#include "marcos.h"
#include <android/log.h>

bool safeReadMemory(void* addr, void* buffer, size_t size) {
    // 尝试设置读权限
    void* page_addr = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(addr) & ~(PAGE_SIZE - 1));
    if (mprotect(page_addr, PAGE_SIZE, PROT_READ) != 0) {
        LOGW("Cannot set read permission for address %p: %s", addr, strerror(errno));
        return false;
    }

    // 读取内存
    memcpy(buffer, addr, size);
    return true;
}

void makeRWX(void* entry) {
    auto ptr = reinterpret_cast<uintptr_t>(entry);
    void* addr = reinterpret_cast<void*>(ptr & ~(PAGE_SIZE - 1));
    auto res = mprotect(addr, PAGE_SIZE, PROT_READ | PROT_WRITE | PROT_EXEC);
    if (res != 0) {
        LOGD("mprotect failed, errno: %d", errno);
    }
}

void test_method() {
    LOGE("test_method: %p", test_method);
    LOGE("test_method");
}

extern "C" JNIEXPORT jobject JNICALL
Java_com_gmail_coldrain608_hook_ARTHook_replaceMethodNative(
        JNIEnv* env,
        jclass clazz,
        jclass declaringClass,
        jobject method,
        jobject replacement) {
    auto artMethod = JMethodAsArtMethod(env, method);
    auto replacementArtMethod = JMethodAsArtMethod(env, replacement);

    auto entry = GetQuickEntry(env, artMethod);
    makeRWX(entry);
    auto replacementEntry = GetQuickEntry(env, replacementArtMethod);

    if (entry == GetArtQuickToInterpreterBridge(env)) {
        LOGD("entry == GetArtQuickToInterpreterBridge(env)");
        // todo 手动 JIT
        return nullptr;
    }

    if (replacementEntry == GetArtQuickToInterpreterBridge(env)) {
        LOGD("replacementEntry == GetArtQuickToInterpreterBridge(env)");
        // todo 手动 JIT
        return nullptr;
    }

    // 下面就是基本上是很普通的 inline hook 逻辑了
    // 通过 trampoline 跳回 java 层
    // 替换的方法只要参数返回值签名一致，就不需要额外解析参数适配
    // 难点主要在如何给 backup method 构造一个假的 ARTMethod 并将其转换成 java 层的 method 供调用

    // 替换前 16 bytes 为 jump trampoline, 跳到 replacement
    // backup 前 16 字节的指令，塞到 backup trampoline 里面

    // ldr x17, [pc, #8]
    // br x17
    uint32_t jump_trampoline[4] = {
            0x58000051,
            0xD61F0220,
            0x0,
            0x0
    };
    *(uint64_t *)(&jump_trampoline[2]) = reinterpret_cast<uint64_t>(replacementEntry);
    jump_trampoline[2] = reinterpret_cast<uint64_t>(replacementEntry);
//    *(uint64_t *)(&jump_trampoline[2]) = reinterpret_cast<uint64_t>(test_method);

    // backup
    uint32_t backup_instruction[4];
    memcpy(&backup_instruction, entry, 16);

    // 替换
    memcpy(entry, &jump_trampoline, 16);

    // backup trampoline -> art method -> java reflection method
    uint32_t backup_trampoline[8] = {
            0x0, 0x0, 0x0, 0x0,
            // ldr x17, [pc, #8]
            // br x17
            0x58000051,
            0xD61F0220,
            0x0,
            0x0
    };
    memcpy(&backup_trampoline, &backup_instruction, 16);
    *(uint64_t *)(&backup_trampoline[6]) = reinterpret_cast<uint64_t>(entry) + 16;

    mprotect(&backup_trampoline, 64, PROT_EXEC | PROT_READ | PROT_WRITE);

    // 保险起见 alloc 1024 个字节
    auto *backup_art_method = malloc(1024);
    ArtMethod_CopyFrom(backup_art_method, artMethod);

    // 注意这里是浅拷贝，不能直接修改 backup 的 entry 指向的代码，需要重新分配一个 buffer
    void* replace_code = mmap(nullptr, PAGE_SIZE, PROT_EXEC | PROT_WRITE | PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    memcpy(replace_code, &backup_trampoline, 32);
    *reinterpret_cast<void **>(reinterpret_cast<uintptr_t >(backup_art_method) + LocateAccessFlagsOffset(env)) = replace_code;

    auto flags = GetAccessFlags(env, backup_art_method);
    flags &= ~kAccPreCompiled;
    flags |= kAccCompileDontBother;
    if ((flags & kAccStatic) == 0) {
        // Non-static method, set kAccPrivate to ensure it will be invoked like a direct method.
        flags &= ~(kAccPublic | kAccProtected);
        flags |= kAccPrivate;
    }
    flags &= ~kAccConstructor;
    SetAccessFlags(env, backup_art_method, flags);
    auto isStatic = (GetAccessFlags(env, backup_art_method) & kAccStatic) != 0;

    // 打印原方法前32字节（用于调试）
    LOGD("Original method first 32 bytes:");
    auto* entry_bytes = reinterpret_cast<uint8_t*>(entry);
    for (int i = 0; i < 32; i += 4) {
        LOGD("  [%02d-%02d]: %02x %02x %02x %02x",
             i, i+3,
             entry_bytes[i], entry_bytes[i+1],
             entry_bytes[i+2], entry_bytes[i+3]);
    }

    LOGD("Replacement method first 32 bytes:");
    entry_bytes = reinterpret_cast<uint8_t*>(replacementEntry);
    for (int i = 0; i < 32; i += 4) {
        LOGD("  [%02d-%02d]: %02x %02x %02x %02x",
             i, i+3,
             entry_bytes[i], entry_bytes[i+1],
             entry_bytes[i+2], entry_bytes[i+3]);
    }

    LOGD("Original entry address: %p", entry);
    LOGD("Replacement entry address: %p", replacementEntry);
    LOGD("Jump target in trampoline: %p", *(void**)(&jump_trampoline[2]));
    LOGD("Addresses match: %s", (replacementEntry == *(void**)(&jump_trampoline[2])) ? "YES" : "NO");

    return env->ToReflectedMethod(declaringClass, reinterpret_cast<jmethodID>(backup_art_method), static_cast<jboolean>(isStatic));
}
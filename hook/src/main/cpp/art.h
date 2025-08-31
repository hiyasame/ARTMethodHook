//
// Created by hiyasame on 2025/8/19.
//

#ifndef ARTMETHODHOOK_ART_H
#define ARTMETHODHOOK_ART_H

#include <jni.h>

typedef void* ArtMethod;
typedef void* Thread;

ArtMethod JMethodAsArtMethod(JNIEnv* env, jobject method);
uintptr_t LocateEntryPointFromQuickCompiledCodeOffset(JNIEnv* env);
void ArtMethod_CopyFrom(ArtMethod dest, ArtMethod src);
uintptr_t LocateAccessFlagsOffset(JNIEnv* env);
uint32_t GetAccessFlags(JNIEnv *env, ArtMethod method);
void SetAccessFlags(JNIEnv *env, ArtMethod method, uint32_t flags);
void* GetQuickEntry(JNIEnv *env, ArtMethod method);
void* GetArtQuickToInterpreterBridge(JNIEnv *env);
Thread CurrentArtThread();

extern "C" JNIEXPORT jobject JNICALL
Java_com_gmail_coldrain608_hook_ARTHook_replaceMethodNative(
        JNIEnv* env,
        jclass clazz,
        jclass declaringClass,
        jobject method,
        jobject replacement);

static const int kAccPreCompiled = 0x00800000;
static const int kAccCompileDontBother = 0x02000000;
static const int kAccStatic = 0x0008;
static const int kAccPrivate = 0x0002;
static const int kAccPublic = 0x0001;
static const int kAccProtected = 0x0004;
static const int kAccConstructor = 0x00010000;


#endif //ARTMETHODHOOK_ART_H

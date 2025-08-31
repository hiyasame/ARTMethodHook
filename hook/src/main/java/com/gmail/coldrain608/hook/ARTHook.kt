package com.gmail.coldrain608.hook

import java.lang.reflect.Method
import java.lang.reflect.Modifier
import java.lang.reflect.Type

object ARTHook {

    init {
        System.loadLibrary("hook")
    }

    // <hooked-method : backup-method>
    private val hooks: MutableMap<Method, Method> = mutableMapOf()

    // returns: backup method
    @JvmStatic
    private external fun replaceMethodNative(declaringClass: Class<*>, method: Method, replacement: Method): Method

    fun replaceMethod(method: Method, replacement: Method) {
        // 已经被 hook，不管
        if (hooks.containsKey(method)) {
            return
        }
        hooks[method] = replaceMethodNative(method.declaringClass, method, replacement)
    }

    fun acquireBackup(method: Method): Method? {
        return hooks[method]
    }

    private interface M {
        fun m()
    }
}
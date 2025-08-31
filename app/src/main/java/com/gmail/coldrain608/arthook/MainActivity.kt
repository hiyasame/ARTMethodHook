package com.gmail.coldrain608.arthook

import android.os.Bundle
import android.util.Log
import android.view.View
import android.widget.TextView
import androidx.activity.enableEdgeToEdge
import androidx.annotation.Keep
import androidx.appcompat.app.AppCompatActivity
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import com.gmail.coldrain608.hook.ARTHook
import kotlin.concurrent.thread

class MainActivity : AppCompatActivity() {

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        setContentView(R.layout.activity_main)
        ViewCompat.setOnApplyWindowInsetsListener(findViewById(R.id.main)) { v, insets ->
            val systemBars = insets.getInsets(WindowInsetsCompat.Type.systemBars())
            v.setPadding(systemBars.left, systemBars.top, systemBars.right, systemBars.bottom)
            insets
        }
        // 使其JIT
        repeat(10000) {
            hookLogD("xxx", "Warmup")
        }

//        thread {
//            // JIT 编译应该是异步的
//            // 等他编译好
//            Thread.sleep(2000)
//        }
        findViewById<View>(R.id.btn).setOnClickListener {
            ARTHook.replaceMethod(logDMethod, hookLogDMethod)
        }

        findViewById<View>(R.id.main).setOnClickListener {
            Log.d("Common", "114514")
        }
    }

    companion object {

        val logDMethod by lazy {
            Class.forName("android.util.Log")
                .getDeclaredMethod("d", String::class.java, String::class.java)
        }
        val hookLogDMethod by lazy {
            Companion::class.java.getDeclaredMethod("hookLogD", String::class.java, String::class.java)
        }

        val testM by lazy {
            MainActivity::class.java.getDeclaredMethod("testMethod")
        }
        val testMHooked by lazy {
            MainActivity::class.java.getDeclaredMethod("testMethodHooked")
        }

        @Keep
        @JvmStatic
        fun testMethodHooked() {
            for (i in 1..1000) {
                val j = System.currentTimeMillis() % 2
                if (j == 0L) {
                    Log.d("Common", "hooked mod is 0")
                } else {
                    Log.d("Common", "hooked mod is 1")
                }
            }
        }

        @Keep
        @JvmStatic
        fun testMethod() {
            for (i in 1..1000) {
                val j = System.currentTimeMillis() % 2
                if (j == 0L) {
                    Log.d("Common", "mod is 0")
                } else {
                    Log.d("Common", "mod is 1")
                }
            }
        }

        @Keep
        fun hookLogD(tag: String?, msg: String?) {
//            val backup = ARTHook.acquireBackup(logDMethod)
//            backup?.invoke(null, "Hooked[${tag}]", "Hooked: msg")
            try {
                println("log intercepted!")
                error("log intercepted")
            } catch (ignored: Throwable) {

            }
        }
    }

}
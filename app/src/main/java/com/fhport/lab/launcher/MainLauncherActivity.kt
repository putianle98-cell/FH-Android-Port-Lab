package com.fhport.lab.launcher

import android.app.ActivityManager
import android.content.Intent
import android.content.pm.ActivityInfo
import android.database.Cursor
import android.graphics.Color
import android.graphics.drawable.ColorDrawable
import android.graphics.drawable.TransitionDrawable
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.Process
import android.provider.OpenableColumns
import android.view.View
import android.view.ViewGroup
import android.widget.TextView
import android.widget.Toast
import androidx.activity.ComponentActivity
import androidx.activity.result.contract.ActivityResultContracts
import com.google.android.material.button.MaterialButton
import com.fhport.lab.R
import kotlin.random.Random

class MainLauncherActivity : ComponentActivity() {

    private lateinit var fileStatus: TextView
    private lateinit var deviceStatus: TextView
    private lateinit var launchButton: MaterialButton
    private lateinit var checkButton: MaterialButton

    private var detectionRunning = false

    private val preferences by lazy {
        getSharedPreferences("fh4_launcher", MODE_PRIVATE)
    }

    private val backgroundImages = intArrayOf(
        R.drawable.spring_01,
        R.drawable.spring_02,
        R.drawable.summer_01,
        R.drawable.summer_02,
        R.drawable.autumn_01,
        R.drawable.autumn_02,
        R.drawable.winter_01,
        R.drawable.winter_02
    )

    companion object {
        private var nativeLibraryLoaded = false

        init {
            try {
                System.loadLibrary("fh_vulkan_probe")
                nativeLibraryLoaded = true
            } catch (_: UnsatisfiedLinkError) {
                nativeLibraryLoaded = false
            }
        }
    }

    private external fun nativeCollectVulkanInfo(): String

    private val openZipLauncher =
        registerForActivityResult(
            ActivityResultContracts.OpenDocument()
        ) { uri: Uri? ->

            if (uri == null) return@registerForActivityResult

            val fileName = getDisplayName(uri)

            if (!fileName.endsWith(".zip", ignoreCase = true)) {
                Toast.makeText(
                    this,
                    "请选择 ZIP 格式的游戏文件",
                    Toast.LENGTH_LONG
                ).show()
                return@registerForActivityResult
            }

            try {
                contentResolver.takePersistableUriPermission(
                    uri,
                    Intent.FLAG_GRANT_READ_URI_PERMISSION
                )

                preferences.edit()
                    .putString("game_zip_uri", uri.toString())
                    .apply()

                fileStatus.text =
                    "已选择：$fileName\n文件授权已保存"

            } catch (_: SecurityException) {

                fileStatus.text =
                    "已选择：$fileName\n注意：文件授权无法长期保存"

                Toast.makeText(
                    this,
                    "文件已选择，但长期授权失败",
                    Toast.LENGTH_LONG
                ).show()
            }
        }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        requestedOrientation =
            ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE

        setContentView(R.layout.activity_main_launcher)

        hideSystemBars()
        setRandomBackground()

        fileStatus = findViewById(R.id.tv_file_status)
        deviceStatus = findViewById(R.id.tv_device_status)
        launchButton = findViewById(R.id.btn_launch)
        checkButton = findViewById(R.id.btn_check_device)

        val importButton: MaterialButton =
            findViewById(R.id.btn_import)

        launchButton.isEnabled = false

        importButton.setOnClickListener {
            openZipLauncher.launch(arrayOf("*/*"))
        }

        checkButton.setOnClickListener {
            startDeviceDetection()
        }

        launchButton.setOnClickListener {
            Toast.makeText(
                this,
                "兼容运行环境尚未集成，暂时无法启动 FH4。",
                Toast.LENGTH_LONG
            ).show()
        }

        restoreSelectedFile()
    }

    private fun startDeviceDetection() {

        if (detectionRunning) return

        detectionRunning = true
        checkButton.isEnabled = false

        deviceStatus.text =
            "正在检测设备和 Vulkan GPU...\n请稍候。"

        Thread {

            val result = try {
                collectDeviceInfo()
            } catch (e: Exception) {
                "设备检测发生错误：${e.message ?: "未知错误"}"
            }

            runOnUiThread {

                if (isFinishing || isDestroyed) return@runOnUiThread

                deviceStatus.text = result

                detectionRunning = false
                checkButton.isEnabled = true
            }

        }.start()
    }

    private fun collectDeviceInfo(): String {

        val manufacturer = Build.MANUFACTURER
        val model = Build.MODEL

        val androidVersion = Build.VERSION.RELEASE
        val apiLevel = Build.VERSION.SDK_INT

        val cpuAbis = Build.SUPPORTED_ABIS.joinToString("\n") {
            "  • $it"
        }

        val cpuCores =
            Runtime.getRuntime().availableProcessors()

        val process64Bit = Process.is64Bit()

        val activityManager =
            getSystemService(ACTIVITY_SERVICE) as ActivityManager

        val memoryInfo = ActivityManager.MemoryInfo()
        activityManager.getMemoryInfo(memoryInfo)

        val totalRam = formatMemory(memoryInfo.totalMem)
        val availableRam = formatMemory(memoryInfo.availMem)

        val packageFeatures = packageManager.systemAvailableFeatures

        val vulkanVersionFeature =
            packageFeatures.firstOrNull {
                it.name == "android.hardware.vulkan.version"
            }

        val vulkanLevelFeature =
            packageFeatures.firstOrNull {
                it.name == "android.hardware.vulkan.level"
            }

        val androidVulkanInfo =
            if (vulkanVersionFeature != null) {

                val version = vulkanVersionFeature.version

                val major = version shr 22
                val minor = (version shr 12) and 0x3FF
                val patch = version and 0xFFF

                "Android Vulkan 声明版本：$major.$minor.$patch\n" +
                    "Android Vulkan 硬件级别：" +
                    "${vulkanLevelFeature?.version ?: "未提供"}"

            } else {
                "Android 系统未提供 Vulkan 版本声明"
            }

        val nativeInfo =
            if (nativeLibraryLoaded) {
                try {
                    nativeCollectVulkanInfo()
                } catch (e: Exception) {
                    "JNI Vulkan 检测失败：${e.message}"
                }
            } else {
                "Vulkan 检测库加载失败，请检查 APK 构建结果。"
            }

        return """
            ════════════════════════
            FH DEVICE DIAGNOSTICS
            ════════════════════════

            【设备信息】

            厂商：$manufacturer
            型号：$model

            【Android 系统】

            系统版本：Android $androidVersion
            API 级别：$apiLevel
            运行进程：${if (process64Bit) "64-bit" else "32-bit"}

            【CPU 信息】

            处理器核心数：$cpuCores
            支持的 CPU 架构：
            $cpuAbis

            【内存信息】

            总内存：$totalRam
            当前可用内存：$availableRam

            【Android Vulkan 声明】

            $androidVulkanInfo

            【原生 Vulkan GPU 检测】

            $nativeInfo

            ════════════════════════
            【FH4 兼容性说明】

            以上结果只反映设备和驱动
            报告的硬件能力。

            尚未验证：
            1. Vulkan Surface / Swapchain
            2. Wine / Box64 运行环境
            3. VKD3D-Proton 兼容情况
            4. FH4 实际启动与运行性能

            设备检测通过不代表 FH4
            已经能够运行。
        """.trimIndent()
    }

    private fun formatMemory(bytes: Long): String {
        val gb = bytes / (1024.0 * 1024.0 * 1024.0)
        return "%.2f GB".format(gb)
    }

    @Suppress("DEPRECATION")
    private fun hideSystemBars() {
        window.decorView.systemUiVisibility = (
            View.SYSTEM_UI_FLAG_FULLSCREEN
                or View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                or View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                or View.SYSTEM_UI_FLAG_LAYOUT_STABLE
            )
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)

        if (hasFocus) {
            hideSystemBars()
        }
    }

    private fun setRandomBackground() {

        val lastIndex = preferences.getInt(
            "last_background_index",
            -1
        )

        val availableIndices = backgroundImages.indices
            .filter { it != lastIndex }

        val selectedIndex = availableIndices[
            Random.nextInt(availableIndices.size)
        ]

        val backgroundDrawable =
            getDrawable(backgroundImages[selectedIndex]) ?: return

        val content =
            findViewById<ViewGroup>(android.R.id.content)

        val rootView = content.getChildAt(0) ?: return

        val transition = TransitionDrawable(
            arrayOf(
                ColorDrawable(Color.rgb(16, 26, 32)),
                backgroundDrawable
            )
        )

        transition.isCrossFadeEnabled = true

        rootView.background = transition
        transition.startTransition(900)

        preferences.edit()
            .putInt("last_background_index", selectedIndex)
            .apply()
    }

    private fun restoreSelectedFile() {

        val savedUri = preferences.getString(
            "game_zip_uri",
            null
        ) ?: return

        try {
            val uri = Uri.parse(savedUri)
            val fileName = getDisplayName(uri)

            fileStatus.text =
                "已选择：$fileName\n已恢复文件授权"

        } catch (_: Exception) {

            fileStatus.text =
                "原来的文件授权已失效，请重新导入。"

            preferences.edit()
                .remove("game_zip_uri")
                .apply()
        }
    }

    private fun getDisplayName(uri: Uri): String {

        var name = "未知文件"
        var cursor: Cursor? = null

        try {
            cursor = contentResolver.query(
                uri,
                arrayOf(OpenableColumns.DISPLAY_NAME),
                null,
                null,
                null
            )

            if (cursor != null && cursor.moveToFirst()) {

                val index = cursor.getColumnIndex(
                    OpenableColumns.DISPLAY_NAME
                )

                if (index >= 0) {
                    name = cursor.getString(index) ?: name
                }
            }

        } catch (_: Exception) {
            // 使用默认文件名
        } finally {
            cursor?.close()
        }

        return name
    }
}

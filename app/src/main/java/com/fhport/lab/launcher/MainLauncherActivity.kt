package com.fhport.lab.launcher

import android.app.ActivityManager
import android.content.Intent
import android.content.pm.ActivityInfo
import android.content.res.ColorStateList
import android.database.Cursor
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.ColorDrawable
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.TransitionDrawable
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.Process
import android.provider.OpenableColumns
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import android.widget.Toast
import androidx.activity.ComponentActivity
import androidx.activity.result.contract.ActivityResultContracts
import com.google.android.material.button.MaterialButton
import com.fhport.lab.R
import kotlin.random.Random

class MainLauncherActivity : ComponentActivity() {

    private var fileStatusView: TextView? = null
    private var deviceStatusView: TextView? = null
    private var logStatusView: TextView? = null
    private var checkButton: MaterialButton? = null

    private lateinit var pageContainer: ViewGroup
    private lateinit var navContainer: LinearLayout

    private val navButtons = mutableListOf<MaterialButton>()
    private val logs = mutableListOf<String>()

    private var detectionRunning = false
    private var selectedPage = 0

    private var selectedFileStatus = "尚未导入游戏文件"
    private var deviceReport = "尚未检测设备"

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

        private val GOLD = Color.rgb(229, 201, 130)
        private val GREEN = Color.rgb(75, 112, 91)
        private val DARK = Color.rgb(16, 26, 32)
        private val WHITE = Color.WHITE
        private val MUTED = Color.rgb(194, 204, 197)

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

                selectedFileStatus =
                    "已选择：$fileName\n文件访问授权已保存"

                updateFileStatus()
                addLog("已导入文件：$fileName")

                Toast.makeText(
                    this,
                    "游戏文件已记录",
                    Toast.LENGTH_SHORT
                ).show()

            } catch (_: SecurityException) {

                selectedFileStatus =
                    "已选择：$fileName\n注意：文件授权无法长期保存"

                updateFileStatus()
                addLog("文件已选择，但长期授权失败")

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

        navContainer = findViewById(R.id.nav_container)
        pageContainer = findViewById(R.id.page_container)

        addLog("FH-Android-Port-Lab 启动器已启动")
        addLog("当前运行模式：启动器 UI")
        addLog("FH4 兼容运行环境尚未集成")

        createNavigation()
        showPage(0)
        restoreSelectedFile()
    }

    // =========================================================
    // Navigation
    // =========================================================

    private fun createNavigation() {

        navContainer.removeAllViews()
        navButtons.clear()

        val items = listOf(
            "主页\nHOME",
            "游戏\nFILES",
            "设备\nDEVICE",
            "日志\nLOGS"
        )

        items.forEachIndexed { index, title ->

            val button = MaterialButton(this).apply {
                text = title
                textSize = 10f
                isAllCaps = false
                setTextColor(WHITE)
                cornerRadius = dp(13)
                insetTop = 0
                insetBottom = 0
                minHeight = dp(58)
                minimumHeight = dp(58)
                setPadding(dp(3), dp(5), dp(3), dp(5))

                backgroundTintList =
                    ColorStateList.valueOf(Color.rgb(48, 68, 57))

                elevation = dp(2).toFloat()
            }

            button.layoutParams =
                LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT,
                    dp(62)
                ).apply {
                    bottomMargin = dp(9)
                }

            button.setOnClickListener {
                showPage(index)
            }

            navButtons.add(button)
            navContainer.addView(button)
        }
    }

    private fun showPage(index: Int) {

        selectedPage = index
        pageContainer.removeAllViews()

        navButtons.forEachIndexed { buttonIndex, button ->

            val selected = buttonIndex == index

            button.backgroundTintList =
                ColorStateList.valueOf(
                    if (selected) GOLD else Color.rgb(48, 68, 57)
                )

            button.setTextColor(
                if (selected) {
                    Color.rgb(24, 34, 29)
                } else {
                    WHITE
                }
            )

            button.elevation =
                if (selected) dp(5).toFloat() else dp(1).toFloat()
        }

        val page = when (index) {
            0 -> createHomePage()
            1 -> createFilesPage()
            2 -> createDevicePage()
            else -> createLogsPage()
        }

        pageContainer.addView(
            page,
            ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT
            )
        )
    }

    // =========================================================
    // Home Page
    // =========================================================

    private fun createHomePage(): View {

        val root = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            setPadding(dp(10), dp(9), dp(10), dp(9))
        }

        // 左侧主页展示区
        val left = createPageColumn().apply {
            setPadding(dp(8), dp(5), dp(8), dp(8))
        }

        left.addView(
            heading(
                "FORZA HORIZON 4",
                "HORIZON PORTABLE LAUNCHER"
            )
        )

        val hero = createCard().apply {

            background = GradientDrawable(
                GradientDrawable.Orientation.TL_BR,
                intArrayOf(
                    Color.rgb(48, 78, 61),
                    Color.rgb(35, 55, 49),
                    Color.rgb(24, 40, 37)
                )
            ).apply {
                cornerRadius = dp(20).toFloat()
                setStroke(
                    dp(1),
                    Color.argb(120, 229, 201, 130)
                )
            }

            elevation = dp(5).toFloat()
        }

        hero.addView(
            text(
                "HORIZON FESTIVAL",
                12f,
                GOLD,
                true
            )
        )

        hero.addView(
            text(
                "FOUR SEASONS",
                30f,
                WHITE,
                true
            )
        )

        hero.addView(
            text(
                "SPRING  ·  SUMMER",
                12f,
                MUTED,
                true
            )
        )

        hero.addView(
            text(
                "AUTUMN  ·  WINTER",
                12f,
                MUTED,
                true
            )
        )

        hero.addView(space(12))

        hero.addView(
            text(
                "BRITISH COUNTRYSIDE",
                13f,
                WHITE,
                true
            )
        )

        hero.addView(
            text(
                "英国开放世界 · 四季竞速",
                12f,
                MUTED
            )
        )

        left.addView(
            hero,
            matchWrap().apply {
                topMargin = dp(12)
            }
        )

        val description = createCard()

        description.addView(
            text(
                "WELCOME TO HORIZON",
                13f,
                GOLD,
                true
            )
        )

        description.addView(
            text(
                "FH-Android-Port-Lab 正在开发中。\n" +
                    "我们的目标是在 Android 设备上探索 FH4 的兼容运行方案。",
                13f,
                WHITE
            )
        )

        left.addView(
            description,
            matchWrap().apply {
                topMargin = dp(10)
            }
        )

        // 右侧状态和操作区
        val right = createPageColumn().apply {
            setPadding(dp(8), dp(5), dp(8), dp(8))
        }

        val projectCard = createCard()

        projectCard.addView(
            text(
                "PROJECT STATUS",
                13f,
                GOLD,
                true
            )
        )

        projectCard.addView(space(5))

        projectCard.addView(
            text(
                "启动器界面",
                15f,
                WHITE,
                true
            )
        )

        projectCard.addView(
            text(
                "已完成基础页面框架",
                12f,
                MUTED
            )
        )

        projectCard.addView(space(8))

        projectCard.addView(
            statusLine("四页面导航", "已完成", GREEN)
        )

        projectCard.addView(
            statusLine("ZIP 文件选择", "已完成", GREEN)
        )

        projectCard.addView(
            statusLine("Vulkan 设备探针", "已接入", GREEN)
        )

        projectCard.addView(
            statusLine("FH4 兼容运行环境", "待开发", GOLD)
        )

        right.addView(
            projectCard,
            matchWrap()
        )

        val fileCard = createCard()

        fileCard.addView(
            text(
                "GAME FILE",
                13f,
                GOLD,
                true
            )
        )

        fileCard.addView(
            text(
                selectedFileStatus,
                12f,
                WHITE
            )
        )

        fileCard.addView(space(8))

        fileCard.addView(
            actionButton("管理游戏文件", GREEN) {
                showPage(1)
            }
        )

        right.addView(
            fileCard,
            matchWrap().apply {
                topMargin = dp(9)
            }
        )

        val deviceCard = createCard()

        deviceCard.addView(
            text(
                "DEVICE ENVIRONMENT",
                13f,
                GOLD,
                true
            )
        )

        deviceCard.addView(
            text(
                "查看 Android、CPU、内存和 Vulkan GPU 检测报告。",
                12f,
                WHITE
            )
        )

        deviceCard.addView(space(7))

        deviceCard.addView(
            actionButton("查看设备环境", GREEN) {
                showPage(2)
            }
        )

        right.addView(
            deviceCard,
            matchWrap().apply {
                topMargin = dp(9)
            }
        )

        val launchCard = createCard()

        launchCard.addView(
            text(
                "GAME LAUNCHER",
                13f,
                GOLD,
                true
            )
        )

        launchCard.addView(
            text(
                "当前尚未集成 Windows 游戏兼容运行环境。",
                12f,
                WHITE
            )
        )

        launchCard.addView(space(7))

        launchCard.addView(
            actionButton(
                "FH4 运行环境尚未就绪",
                Color.rgb(105, 91, 62)
            ) {
                Toast.makeText(
                    this,
                    "Wine、Box64 和 VKD3D-Proton 尚未集成。",
                    Toast.LENGTH_LONG
                ).show()
            }
        )

        right.addView(
            launchCard,
            matchWrap().apply {
                topMargin = dp(9)
            }
        )

        root.addView(
            scroll(left),
            LinearLayout.LayoutParams(
                0,
                ViewGroup.LayoutParams.MATCH_PARENT,
                1.12f
            )
        )

        root.addView(
            scroll(right),
            LinearLayout.LayoutParams(
                0,
                ViewGroup.LayoutParams.MATCH_PARENT,
                1f
            ).apply {
                marginStart = dp(8)
            }
        )

        return root
    }

    // =========================================================
    // Files Page
    // =========================================================

    private fun createFilesPage(): View {

        val column = createPageColumn()

        column.addView(
            heading(
                "游戏文件管理",
                "GAME FILE MANAGEMENT"
            )
        )

        val card = createCard()

        card.addView(
            text("游戏文件", 19f, WHITE, true)
        )

        card.addView(space(8))

        fileStatusView = text(
            selectedFileStatus,
            14f,
            WHITE
        )

        card.addView(fileStatusView)

        card.addView(space(12))

        card.addView(
            actionButton(
                "选择 FH4 ZIP 文件",
                GOLD
            ) {
                openZipLauncher.launch(
                    arrayOf(
                        "application/zip",
                        "application/x-zip-compressed",
                        "*/*"
                    )
                )
            }.apply {
                setTextColor(Color.rgb(24, 34, 29))
            }
        )

        card.addView(space(9))

        card.addView(
            text(
                "选择游戏 ZIP 文件后，启动器会保存文件名称和访问授权。",
                12f,
                MUTED
            )
        )

        column.addView(
            card,
            matchWrap().apply {
                topMargin = dp(12)
            }
        )

        val info = createCard()

        info.addView(
            text("文件管理说明", 15f, GOLD, true)
        )

        info.addView(
            text(
                "当前版本支持 ZIP 文件选择和访问授权保存。\n\n" +
                    "ZIP 内容分析、游戏完整性校验、解压和安装管理尚未实现。",
                13f,
                WHITE
            )
        )

        column.addView(
            info,
            matchWrap().apply {
                topMargin = dp(10)
            }
        )

        val security = createCard()

        security.addView(
            text("文件访问状态", 15f, GOLD, true)
        )

        security.addView(
            text(
                "启动器不会自动执行导入文件中的程序，也不会自动安装游戏。",
                13f,
                WHITE
            )
        )

        column.addView(
            security,
            matchWrap().apply {
                topMargin = dp(10)
            }
        )

        return scroll(column)
    }

    // =========================================================
    // Device Page
    // =========================================================

    private fun createDevicePage(): View {

        val column = createPageColumn()

        column.addView(
            heading(
                "设备环境",
                "DEVICE & VULKAN DIAGNOSTICS"
            )
        )

        val card = createCard()

        card.addView(
            text(
                "设备检测报告",
                19f,
                WHITE,
                true
            )
        )

        card.addView(space(8))

        deviceStatusView = text(
            deviceReport,
            12f,
            WHITE
        )

        deviceStatusView?.setTextIsSelectable(true)

        card.addView(deviceStatusView)

        checkButton = actionButton(
            if (detectionRunning) "正在检测..." else "重新检测设备",
            GREEN
        ) {
            startDeviceDetection()
        }

        checkButton?.isEnabled = !detectionRunning

        card.addView(space(12))
        card.addView(checkButton!!)

        column.addView(
            card,
            matchWrap().apply {
                topMargin = dp(12)
            }
        )

        val note = createCard()

        note.addView(
            text(
                "FH4 兼容性状态",
                15f,
                GOLD,
                true
            )
        )

        note.addView(
            text(
                "设备检测结果只能说明硬件和驱动报告的能力。\n\n" +
                    "Wine、Box64、VKD3D-Proton 以及 FH4 实际运行情况仍需后续验证。",
                13f,
                WHITE
            )
        )

        column.addView(
            note,
            matchWrap().apply {
                topMargin = dp(10)
            }
        )

        return scroll(column)
    }

    // =========================================================
    // Logs Page
    // =========================================================

    private fun createLogsPage(): View {

        val column = createPageColumn()

        column.addView(
            heading(
                "运行日志",
                "SYSTEM EVENTS & DIAGNOSTICS"
            )
        )

        val card = createCard()

        card.addView(
            text(
                "项目运行记录",
                19f,
                WHITE,
                true
            )
        )

        card.addView(space(8))

        logStatusView = text(
            if (logs.isEmpty()) "暂无运行记录" else logs.joinToString("\n\n"),
            12f,
            WHITE
        )

        logStatusView?.setTextIsSelectable(true)

        card.addView(logStatusView)

        card.addView(space(12))

        card.addView(
            actionButton("复制日志", GREEN) {

                val clipboard =
                    getSystemService(CLIPBOARD_SERVICE)
                        as android.content.ClipboardManager

                val clip = android.content.ClipData.newPlainText(
                    "FH Launcher Logs",
                    logs.joinToString("\n")
                )

                clipboard.setPrimaryClip(clip)

                Toast.makeText(
                    this,
                    "日志已复制",
                    Toast.LENGTH_SHORT
                ).show()
            }
        )

        card.addView(space(8))

        card.addView(
            actionButton(
                "清空日志",
                Color.rgb(105, 75, 65)
            ) {
                logs.clear()
                addLog("日志已清空")
                refreshLogs()
            }
        )

        column.addView(
            card,
            matchWrap().apply {
                topMargin = dp(12)
            }
        )

        return scroll(column)
    }

    // =========================================================
    // Device Detection
    // =========================================================

    private fun startDeviceDetection() {

        if (detectionRunning) return

        detectionRunning = true

        checkButton?.isEnabled = false
        checkButton?.text = "正在检测..."

        deviceReport =
            "正在检测设备和 Vulkan GPU...\n请稍候。"

        deviceStatusView?.text = deviceReport

        addLog("开始执行 Android / Vulkan 设备检测")

        Thread {

            val result = try {
                collectDeviceInfo()
            } catch (e: Exception) {
                "设备检测发生错误：${e.message ?: "未知错误"}"
            } catch (e: UnsatisfiedLinkError) {
                "Vulkan JNI 调用失败：${e.message ?: "未知错误"}"
            }

            runOnUiThread {

                if (isFinishing || isDestroyed) {
                    detectionRunning = false
                    return@runOnUiThread
                }

                deviceReport = result
                deviceStatusView?.text = result

                detectionRunning = false

                checkButton?.isEnabled = true
                checkButton?.text = "重新检测设备"

                addLog("设备检测完成")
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

        val packageFeatures =
            packageManager.systemAvailableFeatures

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
                } catch (e: UnsatisfiedLinkError) {
                    "JNI Vulkan 调用失败：${e.message}"
                }
            } else {
                "Vulkan 检测库加载失败，请检查 APK 构建结果。"
            }

        return """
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

            【FH4 兼容性说明】
            设备检测结果不代表 FH4 已经能够运行。
            Wine / Box64 / VKD3D-Proton 及 FH4 实际运行情况仍待验证。
        """.trimIndent()
    }

    // =========================================================
    // File Management
    // =========================================================

    private fun restoreSelectedFile() {

        val savedUri = preferences.getString(
            "game_zip_uri",
            null
        ) ?: return

        try {
            val uri = Uri.parse(savedUri)
            val fileName = getDisplayName(uri)

            selectedFileStatus =
                "已选择：$fileName\n已恢复文件授权"

            updateFileStatus()

        } catch (_: Exception) {

            selectedFileStatus =
                "原来的文件授权已失效，请重新导入。"

            updateFileStatus()

            preferences.edit()
                .remove("game_zip_uri")
                .apply()
        }
    }

    private fun updateFileStatus() {
        fileStatusView?.text = selectedFileStatus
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

    // =========================================================
    // Logs
    // =========================================================

    private fun addLog(message: String) {

        val timestamp = java.text.SimpleDateFormat(
            "HH:mm:ss",
            java.util.Locale.getDefault()
        ).format(java.util.Date())

        logs.add("[$timestamp] $message")

        if (logs.size > 200) {
            logs.removeAt(0)
        }

        refreshLogs()
    }

    private fun refreshLogs() {
        logStatusView?.text =
            if (logs.isEmpty()) "暂无运行记录"
            else logs.joinToString("\n\n")
    }

    // =========================================================
    // UI Components
    // =========================================================

    private fun createPageColumn(): LinearLayout {

        return LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(14), dp(12), dp(14), dp(14))
        }
    }

    private fun scroll(content: View): ScrollView {

        return ScrollView(this).apply {
            isFillViewport = true
            clipToPadding = false
            isVerticalScrollBarEnabled = false

            addView(
                content,
                ViewGroup.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.WRAP_CONTENT
                )
            )
        }
    }

    private fun heading(
        title: String,
        subtitle: String
    ): LinearLayout {

        return LinearLayout(this).apply {

            orientation = LinearLayout.VERTICAL

            addView(
                text(
                    title,
                    23f,
                    WHITE,
                    true
                )
            )

            addView(
                text(
                    subtitle,
                    10f,
                    GOLD,
                    true
                )
            )
        }
    }

    private fun createCard(): LinearLayout {

        val shape = GradientDrawable().apply {

            setColor(Color.argb(224, 35, 55, 49))

            cornerRadius = dp(19).toFloat()

            setStroke(
                dp(1),
                Color.argb(110, 255, 255, 255)
            )
        }

        return LinearLayout(this).apply {

            orientation = LinearLayout.VERTICAL

            setPadding(
                dp(15),
                dp(13),
                dp(15),
                dp(13)
            )

            background = shape

            elevation = dp(2).toFloat()
        }
    }

    private fun text(
        value: String,
        size: Float,
        color: Int,
        bold: Boolean = false
    ): TextView {

        return TextView(this).apply {

            text = value
            textSize = size
            setTextColor(color)

            gravity = Gravity.CENTER_VERTICAL

            if (bold) {
                setTypeface(typeface, Typeface.BOLD)
            }

            setPadding(
                0,
                dp(3),
                0,
                dp(3)
            )
        }
    }

    private fun actionButton(
        label: String,
        color: Int,
        action: (() -> Unit)? = null
    ): MaterialButton {

        return MaterialButton(this).apply {

            text = label
            textSize = 13f

            isAllCaps = false

            cornerRadius = dp(13)

            insetTop = 0
            insetBottom = 0

            minHeight = dp(45)
            minimumHeight = dp(45)

            setTextColor(WHITE)

            backgroundTintList =
                ColorStateList.valueOf(color)

            if (action != null) {
                setOnClickListener {
                    action()
                }
            }
        }
    }

    private fun statusLine(
        label: String,
        status: String,
        statusColor: Int
    ): LinearLayout {

        return LinearLayout(this).apply {

            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL

            val labelView = text(
                label,
                12f,
                WHITE
            )

            addView(
                labelView,
                LinearLayout.LayoutParams(
                    0,
                    ViewGroup.LayoutParams.WRAP_CONTENT,
                    1f
                )
            )

            val statusView = text(
                status,
                11f,
                statusColor,
                true
            )

            addView(statusView)
        }
    }

    private fun space(height: Int): View {

        return View(this).apply {

            layoutParams = LinearLayout.LayoutParams(
                1,
                dp(height)
            )
        }
    }

    private fun matchWrap(): LinearLayout.LayoutParams {

        return LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT,
            ViewGroup.LayoutParams.WRAP_CONTENT
        )
    }

    private fun formatMemory(bytes: Long): String {

        val gb = bytes / (1024.0 * 1024.0 * 1024.0)

        return "%.2f GB".format(gb)
    }

    private fun dp(value: Int): Int {

        return (
            value * resources.displayMetrics.density
        ).toInt()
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
                ColorDrawable(DARK),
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
}

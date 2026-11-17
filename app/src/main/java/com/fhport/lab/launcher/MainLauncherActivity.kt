package com.fhport.lab.launcher

import android.content.Intent
import android.content.pm.ActivityInfo
import android.database.Cursor
import android.graphics.Color
import android.graphics.drawable.ColorDrawable
import android.graphics.drawable.TransitionDrawable
import android.net.Uri
import android.os.Bundle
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

    private val openZipLauncher =
        registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri: Uri? ->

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

                fileStatus.text = "已选择：$fileName\n文件授权已保存"

            } catch (e: SecurityException) {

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

        requestedOrientation = ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE

        setContentView(R.layout.activity_main_launcher)

        hideSystemBars()
        setRandomBackground()

        fileStatus = findViewById(R.id.tv_file_status)
        deviceStatus = findViewById(R.id.tv_device_status)
        launchButton = findViewById(R.id.btn_launch)

        val importButton: MaterialButton =
            findViewById(R.id.btn_import)

        val checkButton: MaterialButton =
            findViewById(R.id.btn_check_device)

        launchButton.isEnabled = false

        importButton.setOnClickListener {
            openZipLauncher.launch(arrayOf("*/*"))
        }

        checkButton.setOnClickListener {
            deviceStatus.text =
                "基础设备检测尚未实现，暂不能判断 FH4 兼容性。"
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

        val content = findViewById<ViewGroup>(android.R.id.content)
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

        } catch (e: Exception) {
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

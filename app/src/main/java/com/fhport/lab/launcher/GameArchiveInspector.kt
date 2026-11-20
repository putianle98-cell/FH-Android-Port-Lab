package com.fhport.lab.launcher

import android.content.Context
import android.net.Uri
import java.util.Locale
import java.util.zip.ZipInputStream

data class GameArchiveInfo(
    val valid: Boolean,
    val gameDetected: Boolean,
    val entryCount: Int,
    val gameFiles: List<String>,
    val message: String,
    val archiveType: String,
    val nestedZipCount: Int
)

object GameArchiveInspector {

    private const val MAX_ENTRIES = 200000

    private val gameMarkers = listOf(
        "forzahorizon4.exe",
        "microsoft.sunrisebasegame"
    )

    private val projectMarkers = listOf(
        "settings.gradle",
        "settings.gradle.kts",
        "gradlew",
        "build.gradle",
        "build.gradle.kts",
        "androidmanifest.xml",
        "mainlauncheractivity.kt",
        "cmakelists.txt"
    )

    fun inspect(
        context: Context,
        uri: Uri
    ): GameArchiveInfo {

        val foundFiles = mutableListOf<String>()
        val projectFiles = mutableSetOf<String>()

        var count = 0
        var nestedZipCount = 0
        var detected = false

        try {

            val input = context.contentResolver
                .openInputStream(uri)
                ?: return failure("无法读取 ZIP 文件")

            input.use { stream ->

                ZipInputStream(stream).use { zip ->

                    while (true) {

                        val entry = zip.nextEntry ?: break

                        count++

                        if (count > MAX_ENTRIES) {
                            return failure(
                                "ZIP 文件条目数量超过安全限制"
                            )
                        }

                        val name = entry.name
                            .replace('\\', '/')

                        val lower = name.lowercase(Locale.ROOT)

                        val unsafe =
                            name.startsWith("/") ||
                            name.split("/").any { it == ".." } ||
                            Regex("^[a-zA-Z]:").containsMatchIn(name)

                        if (unsafe) {
                            return failure(
                                "发现不安全的文件路径"
                            )
                        }

                        if (!entry.isDirectory) {

                            if (lower.endsWith(".zip")) {
                                nestedZipCount++
                            }

                            if (
                                gameMarkers.any {
                                    lower.contains(it)
                                }
                            ) {
                                detected = true

                                if (foundFiles.size < 50) {
                                    foundFiles.add(name)
                                }
                            }

                            val fileName =
                                lower.substringAfterLast("/")

                            if (
                                projectMarkers.contains(fileName)
                            ) {
                                projectFiles.add(fileName)
                            }
                        }

                        zip.closeEntry()
                    }
                }
            }

            val archiveType: String
            val message: String

            when {

                detected -> {
                    archiveType = "FH4_GAME"
                    message = "发现 FH4 游戏特征文件"
                }

                projectFiles.size >= 2 -> {
                    archiveType = "ANDROID_PROJECT"
                    message = "识别为 Android 工程压缩包"
                }

                nestedZipCount > 0 -> {
                    archiveType = "NESTED_ARCHIVE"
                    message =
                        "发现内部 ZIP 文件，需要进一步检查"
                }

                else -> {
                    archiveType = "UNKNOWN"
                    message =
                        "ZIP 可读取，但无法识别文件类型"
                }
            }

            return GameArchiveInfo(
                valid = count > 0,
                gameDetected = detected,
                entryCount = count,
                gameFiles = foundFiles,
                message = message,
                archiveType = archiveType,
                nestedZipCount = nestedZipCount
            )

        } catch (e: Exception) {

            return failure(
                "ZIP 检查失败：${e.message ?: "未知错误"}"
            )
        }
    }

    private fun failure(
        message: String
    ): GameArchiveInfo {

        return GameArchiveInfo(
            valid = false,
            gameDetected = false,
            entryCount = 0,
            gameFiles = emptyList(),
            message = message,
            archiveType = "INVALID",
            nestedZipCount = 0
        )
    }
}

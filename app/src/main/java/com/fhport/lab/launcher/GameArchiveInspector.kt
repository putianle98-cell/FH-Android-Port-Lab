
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
    val message: String
)

object GameArchiveInspector {

    private const val MAX_ENTRIES = 200000

    private val gameMarkers = listOf(
        "forzahorizon4.exe",
        "forza horizon 4",
        "microsoft.sunrisebasegame"
    )

    fun inspect(
        context: Context,
        uri: Uri
    ): GameArchiveInfo {

        val foundFiles = mutableListOf<String>()
        var count = 0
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
                            return failure("ZIP 文件条目数量超过安全限制")
                        }

                        val name = entry.name
                            .replace('\\', '/')

                        if (name.startsWith("/") ||
                            name.split("/").any { it == ".." }
                        ) {
                            return failure("发现不安全的文件路径")
                        }

                        val lower = name.lowercase(Locale.ROOT)

                        if (gameMarkers.any { lower.contains(it) }) {
                            detected = true

                            if (foundFiles.size < 30) {
                                foundFiles.add(name)
                            }
                        }

                        zip.closeEntry()
                    }
                }
            }

            return GameArchiveInfo(
                valid = count > 0,
                gameDetected = detected,
                entryCount = count,
                gameFiles = foundFiles,
                message = if (detected) {
                    "发现疑似 FH4 游戏文件"
                } else {
                    "ZIP 可读取，但尚未识别出 FH4 标志文件"
                }
            )

        } catch (e: Exception) {

            return failure(
                "ZIP 检查失败：${e.message ?: "未知错误"}"
            )
        }
    }

    private fun failure(message: String): GameArchiveInfo {
        return GameArchiveInfo(
            valid = false,
            gameDetected = false,
            entryCount = 0,
            gameFiles = emptyList(),
            message = message
        )
    }
}

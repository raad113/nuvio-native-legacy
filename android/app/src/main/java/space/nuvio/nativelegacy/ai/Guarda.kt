package space.nuvio.nativelegacy.ai

import android.app.ActivityManager
import android.app.ApplicationExitInfo
import android.content.Context
import android.os.Build

/**
 * NUVIO CLEAN LEGACY: a bandeira de seguranca em volta de carregar/rodar os modelos (como o
 * Nuvio Clean). Ate o modelo funcionar 3 vezes nesta versao do app, uma marca e gravada antes e
 * apagada depois. Achada ainda de pe no proximo uso, com um fechamento por erro gravado pelo
 * Android desde entao (Android 11+; antes disso qualquer fechamento conta), o app fechou durante
 * a IA: ela fica desligada (o C desliga o ajuste) em vez de derrubar o app de novo.
 */
internal class Guarda(private val nome: String) {
    private fun prefs(c: Context) = c.applicationContext.getSharedPreferences("nv_ia_guarda_$nome", Context.MODE_PRIVATE)

    private fun versao(c: Context): Long = runCatching {
        val pi = c.packageManager.getPackageInfo(c.packageName, 0)
        if (Build.VERSION.SDK_INT >= 28) pi.longVersionCode else @Suppress("DEPRECATION") pi.versionCode.toLong()
    }.getOrDefault(0L)

    private fun vigiando(c: Context) = prefs(c).getInt("ok_${versao(c)}", 0) < 3

    fun <T> rodar(c: Context, bloco: () -> T): T {
        if (!vigiando(c)) return bloco()
        prefs(c).edit().putLong("em", System.currentTimeMillis()).putLong("versao", versao(c))
            .putBoolean("rodando", true).commit()
        try {
            return bloco()
        } finally {
            prefs(c).edit().putBoolean("rodando", false).commit()
        }
    }

    fun deuCerto(c: Context) {
        if (!vigiando(c)) return
        val k = "ok_${versao(c)}"
        prefs(c).edit().putInt(k, prefs(c).getInt(k, 0) + 1).apply()
    }

    /** true (uma vez) quando o app fechou por erro durante o ultimo uso. */
    fun fechouDurante(c: Context): Boolean {
        val p = prefs(c)
        if (!p.getBoolean("rodando", false)) return false
        p.edit().putBoolean("rodando", false).commit()
        if (p.getLong("versao", -1L) != versao(c)) return false
        val desde = p.getLong("em", 0L)
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R) return true
        return runCatching {
            val am = c.getSystemService(Context.ACTIVITY_SERVICE) as ActivityManager
            am.getHistoricalProcessExitReasons(c.packageName, 0, 5).any { e ->
                e.timestamp >= desde && e.reason in setOf(
                    ApplicationExitInfo.REASON_CRASH_NATIVE, ApplicationExitInfo.REASON_CRASH, ApplicationExitInfo.REASON_ANR,
                )
            }
        }.getOrDefault(true)
    }
}

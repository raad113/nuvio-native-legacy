package space.nuvio.nativelegacy

import android.os.SystemClock
import android.util.Log
import java.io.File

// NUVIO CLEAN LEGACY: VIGIA DE CONGELAMENTO (dono, 18/12/2026: "o app congela e tenho de forcar a
// parada"). O laco do C apresenta um quadro a cada volta (android_quadro); com o app na frente,
// 12 s sem quadro novo e o laco parado. O vigia roda num fio proprio (o fio principal do Android
// pode ser o que travou), guarda a etapa do C (android_etapa) e as pilhas do fio do SDL e do fio
// principal em files/congelou.txt. O proximo inicio le o arquivo (NUVIO_CONGELOU, NuvioActivity)
// e o C manda o registro da sessao congelada como relato de queda (avisos.c). Nenhum link.
class CongeladoVigia(private val act: NuvioActivity) {
    companion object {
        const val ARQ = "congelou.txt"
        private const val PARADO_MS = 12_000L
        fun lerEApagar(dir: File): String = try {
            val f = File(dir, ARQ)
            if (!f.exists()) "" else f.readText().take(1500).also { f.delete() }
        } catch (_: Throwable) { "" }
    }

    @Volatile var naFrente = false
    @Volatile private var vivo = true
    private var ultQuadros = -1L
    private var ultMudou = SystemClock.elapsedRealtime()
    private var anotado = false

    fun iniciar() {
        Thread({
            while (vivo) {
                try { Thread.sleep(2000) } catch (_: InterruptedException) { return@Thread }
                passo()
            }
        }, "nuvio-vigia-quadros").apply { isDaemon = true; priority = Thread.MIN_PRIORITY; start() }
    }
    fun parar() { vivo = false }

    private fun passo() {
        val agora = SystemClock.elapsedRealtime()
        val q = try { act.nativeQuadros() } catch (_: Throwable) { return }
        if (!naFrente || q <= 0) { ultQuadros = q; ultMudou = agora; return }
        if (q != ultQuadros) {
            if (anotado) {   // voltou sozinho: fica anotado quanto tempo durou
                anotar("voltou depois de ${(agora - ultMudou) / 1000} s")
                anotado = false
            }
            ultQuadros = q; ultMudou = agora; return
        }
        if (anotado || agora - ultMudou < PARADO_MS) return
        anotado = true
        anotar("parado ha ${(agora - ultMudou) / 1000} s")
    }

    private fun pilha(nome: String): String = try {
        val (t, s) = Thread.getAllStackTraces().entries.firstOrNull { it.key.name == nome }?.toPair() ?: return "$nome: (nao achado)"
        "$nome (${t.state}): " + s.take(18).joinToString(" < ") { "${it.className.substringAfterLast('.')}.${it.methodName}:${it.lineNumber}" }
    } catch (_: Throwable) { "$nome: ?" }

    private fun anotar(estado: String) {
        val etapa = try { act.nativeEtapa() } catch (_: Throwable) { "?" }
        val texto = "quadros $estado; etapa do C: $etapa\n${pilha("SDLThread")}\n${pilha("main")}"
        Log.w("nuvio", "[congelou] $texto")
        try { File(act.filesDir, ARQ).writeText(texto) } catch (_: Throwable) {}
    }
}

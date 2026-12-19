package space.nuvio.nativelegacy.ai

import android.content.Context
import android.util.Log
import java.io.File
import java.net.HttpURLConnection
import java.net.URL
import java.security.MessageDigest

/**
 * NUVIO CLEAN LEGACY: os arquivos da IA na TV, baixados uma vez (52 MB) do ramo `ai-models` do
 * projeto Legacy no GitHub (nunca do servidor de pulos). Cada um e conferido pelo tamanho
 * exato e pelo SHA-256 gravados aqui: pagina de login/erro (portal cativo), tamanho errado ou
 * hash errado sao recusados e a baixa volta a ser tentada no proximo filme.
 *
 * TinyCLIP ViT-40M/32 (MIT, Microsoft) e NudeNet 320n (AGPL-3.0); as licencas vem junto.
 */
object ModelosIa {
    private const val TAG = "NvIa"
    private const val BASE = "https://raw.githubusercontent.com/raad113/nuvio-native-legacy/ai-models/"

    const val ENCODER = "scene_encoder.onnx"
    const val HEAD = "scene_head_4.json"
    const val NUDENET = "nudenet_320n.onnx"

    private class Arquivo(val nome: String, val tamanho: Long, val sha: String)

    private val ARQUIVOS = listOf(
        Arquivo(ENCODER, 40_202_217L, "a491b82849217173ef6e730448f72a79b8d5d84592e06653d739df69393b3cf9"),
        Arquivo(NUDENET, 12_150_158L, "c15d8273adad2d0a92f014cc69ab2d6c311a06777a55545f2c4eb46f51911f0f"),
        Arquivo(HEAD, 277_850L, "58aadef0834b61191cd4066ffe3fc313b6ad3e6ff192068fa3fc53c002b2c996"),
        Arquivo("TINYCLIP_LICENSE.txt", 1_769L, "583acc0d9c74def18ec24e56964421bf1fac1fa2d60451e75e6681d5ae58a3f6"),
        Arquivo("NUDENET_LICENSE.txt", 34_523L, "8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef"),
    )
    private val TOTAL = ARQUIVOS.sumOf { it.tamanho }

    /** 0-100 durante a baixa; -1 parado. */
    @Volatile var progresso = -1
        private set

    /** Por que a ultima baixa falhou (para o registro; sem endereco). */
    @Volatile var erro: String? = null
        private set

    /** Arquivos ja conferidos nesta execucao (o SHA-256 de 40 MB leva alguns segundos). */
    @Volatile private var conferidos = false

    fun pasta(context: Context) = File(context.applicationContext.filesDir, "ia")

    fun arquivo(context: Context, nome: String) = File(pasta(context), nome)

    /** Barato: todos com o tamanho certo (para a linha de estado). */
    fun parecemBaixados(context: Context): Boolean =
        ARQUIVOS.all { arquivo(context, it.nome).let { f -> f.isFile && f.length() == it.tamanho } }

    /**
     * Baixa o que falta e confere tudo (num fio de fundo). true = tudo na TV e conferido.
     */
    @Synchronized
    fun garantir(context: Context): Boolean {
        if (conferidos) return true
        val d = pasta(context).apply { mkdirs() }
        var feito = ARQUIVOS.filter { a -> File(d, a.nome).let { it.isFile && it.length() == a.tamanho } }.sumOf { it.tamanho }
        for (a in ARQUIVOS) {
            val alvo = File(d, a.nome)
            if (alvo.isFile && alvo.length() == a.tamanho && sha256(alvo) == a.sha) continue
            alvo.delete()
            progresso = (feito * 100 / TOTAL).toInt()
            if (!baixar(a, alvo, feito)) { progresso = -1; return false }
            feito += a.tamanho
        }
        progresso = -1
        erro = null
        conferidos = true
        return true
    }

    private fun baixar(a: Arquivo, alvo: File, antes: Long): Boolean {
        val parte = File(alvo.parentFile, a.nome + ".part")
        return runCatching {
            val conn = URL(BASE + a.nome).openConnection() as HttpURLConnection
            conn.connectTimeout = 20_000
            conn.readTimeout = 60_000
            conn.instanceFollowRedirects = true
            try {
                val code = conn.responseCode
                if (code !in 200..299) error("HTTP $code")
                var n = 0L
                conn.inputStream.use { entrada ->
                    parte.outputStream().use { saida ->
                        val buf = ByteArray(64 * 1024)
                        while (true) {
                            val k = entrada.read(buf)
                            if (k < 0) break
                            n += k
                            // Mais que o esperado: nao e o arquivo (para antes de encher o disco)
                            if (n > a.tamanho) error("more than ${a.tamanho} bytes: not the file")
                            saida.write(buf, 0, k)
                            progresso = ((antes + n) * 100 / TOTAL).toInt().coerceAtMost(99)
                        }
                    }
                }
            } finally {
                conn.disconnect()
            }
            if (parte.length() != a.tamanho) {
                val pagina = runCatching {
                    parte.inputStream().use { i -> val b = ByteArray(64); val k = i.read(b).coerceAtLeast(0); String(b, 0, k).trimStart().startsWith("<") }
                }.getOrDefault(false)
                error(if (pagina) "got a web page instead of the file" else "got ${parte.length()} bytes instead of ${a.tamanho}")
            }
            if (sha256(parte) != a.sha) error("the file does not match its SHA-256")
            if (!parte.renameTo(alvo)) error("could not save the file")
        }.onFailure {
            parte.delete()
            erro = "${a.nome}: ${it.message?.take(120)}"
            Log.w(TAG, "[ia] download failed: ${erro}")
        }.isSuccess
    }

    private fun sha256(f: File): String {
        val md = MessageDigest.getInstance("SHA-256")
        f.inputStream().use { i ->
            val buf = ByteArray(64 * 1024)
            while (true) { val n = i.read(buf); if (n < 0) break; md.update(buf, 0, n) }
        }
        return md.digest().joinToString("") { "%02x".format(it) }
    }
}

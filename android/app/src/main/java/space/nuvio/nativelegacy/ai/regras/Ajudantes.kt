package space.nuvio.nativelegacy.ai.regras

/*
 * NUVIO CLEAN LEGACY: contas puras da IA na TV (sem Android), testadas por tools/ai-test.
 */

object Ajudantes {
    /** Abaixo disto (partes mais claras, 0-255) a imagem e quase preta: nao e avaliada. */
    const val PRETO = 30

    /** Quao claras sao as partes mais claras (percentil 98 do canal mais forte); -1 vazia. */
    fun alto(px: IntArray): Int {
        if (px.isEmpty()) return -1
        val v = IntArray(px.size) { i -> val p = px[i]; maxOf((p shr 16) and 0xFF, (p shr 8) and 0xFF, p and 0xFF) }
        v.sort()
        return v[(v.size * 98 / 100).coerceAtMost(v.size - 1)]
    }

    /**
     * Quanto clarear uma imagem escura (como o Nuvio Clean): ja clara (>= 180) ou quase preta
     * (< [PRETO]) fica como esta (ruido clareado parecia pele); as outras ate 4 vezes.
     */
    fun ganho(alto: Int, preto: Int = PRETO, maximo: Float = 4f): Float =
        if (alto >= 180 || alto < preto) 1f else (180f / alto).coerceAtMost(maximo)

    /** Cor media de uma copia que saiu verde ou roxa (Dolby Vision lido pela PixelCopy). */
    fun corEstranha(r: Int, g: Int, b: Int): Boolean {
        if (maxOf(r, g, b) < 40) return false
        return (g > r + 60 && g > b + 60) || (r > g + 60 && b > g + 60)
    }
}

/**
 * Quao clara e a copia DESTE filme. Um filme em HDR pode sair todo escuro na copia da tela: com o limite
 * fixo, quase metade das imagens de um filme em 4K contou como preta e nao foi avaliada (1298 de ~2900, log
 * do dono, 26/12/2026). O nivel e o percentil 90 do "alto" das ultimas 200 imagens; so abaixo de
 * [ESCURO] (nenhum filme normal fica ali) o limite de preta desce e o clareamento sobe, na mesma razao.
 */
class Luz {
    private val altos = ArrayDeque<Int>()

    fun notar(alto: Int) {
        if (alto < 0) return
        altos.addLast(alto)
        if (altos.size > 200) altos.removeFirst()
    }

    /** -1 com menos de 20 imagens. */
    val nivel: Int get() = if (altos.size < 20) -1 else altos.sorted()[altos.size * 90 / 100]
    private val escura: Boolean get() = nivel in 0 until ESCURO
    val preto: Int get() = if (escura) (Ajudantes.PRETO * nivel / 200).coerceAtLeast(PRETO_MIN) else Ajudantes.PRETO
    val ganhoMax: Float get() = if (escura) (4f * 200 / nivel.coerceAtLeast(1)).coerceAtMost(GANHO_MAX) else 4f
    fun limpar() = altos.clear()

    companion object {
        const val ESCURO = 100
        const val PRETO_MIN = 8
        const val GANHO_MAX = 10f
    }
}

/**
 * O filme tropecando: 20 quadros perdidos em 30 s (o contador do player, que so cresce; um
 * contador que voltou atras e um player novo e recomeca a conta).
 */
class Tropeco(private val limite: Int = 20, private val janelaMs: Long = 30_000L) {
    private val amostras = ArrayDeque<Pair<Long, Long>>()

    fun notar(agoraMs: Long, total: Long): Boolean {
        val ult = amostras.lastOrNull()
        if (ult != null && total < ult.second) amostras.clear()
        amostras.addLast(agoraMs to total)
        while (amostras.size > 1 && amostras.first().first < agoraMs - janelaMs) amostras.removeFirst()
        return total - amostras.first().second >= limite
    }
}

/**
 * As imagens avaliadas guardadas na TV por copia (como o Nuvio Clean): a proxima vez esta copia
 * ja comeca coberta na hora. Texto: "v<versao da cabeca>" e uma linha "pos beijo nudez sexo"
 * por imagem; outra versao da cabeca nao vale.
 */
object Lembradas {
    fun escrever(versao: Int, frames: List<AiSceneFrame>): String = buildString {
        append("v").append(versao).append('\n')
        for (f in frames) {
            append(f.positionMs)
            for (k in AiSceneKind.entries) append(' ').append(String.format(java.util.Locale.US, "%.3f", f.scores[k] ?: 0f))
            append('\n')
        }
    }

    fun ler(versao: Int, texto: String): List<AiSceneFrame> {
        val linhas = texto.split('\n')
        if (linhas.firstOrNull()?.trim() != "v$versao") return emptyList()
        return linhas.drop(1).mapNotNull { l ->
            val p = l.trim().split(' ')
            if (p.size != 1 + AiSceneKind.entries.size) return@mapNotNull null
            val pos = p[0].toLongOrNull() ?: return@mapNotNull null
            val notas = AiSceneKind.entries.mapIndexed { i, k -> k to (p[i + 1].toFloatOrNull() ?: return@mapNotNull null) }.toMap()
            AiSceneFrame(pos, notas)
        }
    }

    /** So as imagens a ate 30 s de uma nota de 0,3 ou mais (o resto nao muda nada). */
    fun perto(frames: List<AiSceneFrame>): List<AiSceneFrame> {
        val marcas = frames.filter { f -> f.scores.values.any { it >= 0.3f } }.map { it.positionMs }
        if (marcas.isEmpty()) return emptyList()
        return frames.filter { f -> marcas.any { kotlin.math.abs(it - f.positionMs) <= 30_000L } }.sortedBy { it.positionMs }
    }
}

package space.nuvio.nativelegacy.ai.regras

/*
 * NUVIO CLEAN LEGACY: teaching the AI from an editor's answers, as Nuvio Clean does
 * (CleanStreamSceneTeaching). Only on TVs with an editor key: the numbers (512 per part) the
 * model made of each picture are kept for a while; when the editor answers about a moment, a few of them go to
 * the skip server with the answer, and it trains a better head at night. Never a picture, never
 * the video's link. No Android code: tested by tools/ai-test.
 */

/** One part of a picture as sent: value = q[i] / 127 * escala. */
class ParteAula(val escala: Float, val q: ByteArray)

/** A picture the AI scored: when, its parts and its scores. */
class QuadroAula(val posMs: Long, val partes: List<ParteAula>, val notas: Map<AiSceneKind, Float>)

/** An answer: what the moment was ("safe" or a kind), why, when, and its pictures. */
data class Aula(val rotulo: String, val fonte: String, val iniMs: Long, val fimMs: Long, val quadros: List<QuadroAula> = emptyList())

/** A scene of the skip data on this copy; [rotulo] = the kind when it is confirmed and the AI learns it, else "". */
data class CenaSabida(val rotulo: String, val iniMs: Long, val fimMs: Long)

/** The pictures and the answers of one film. Every call is synchronized. */
class Aulas {
    private val quadros = ArrayDeque<QuadroAula>()
    private val espera = ArrayList<Aula>()
    private val feitas = HashSet<String>()
    private var ultimaLimpaMs = -1L

    @Synchronized fun limpar() { quadros.clear(); espera.clear(); feitas.clear(); ultimaLimpaMs = -1L }

    @Synchronized fun quantos(): Int = quadros.size

    @Synchronized fun notar(posMs: Long, partes: List<FloatArray>, notas: Map<AiSceneKind, Float>) {
        if (partes.isEmpty()) return
        quadros.removeAll { it.posMs == posMs }
        quadros.addLast(QuadroAula(posMs, partes.map { encolher(it) }, notas))
        while (quadros.size > QUADROS_MAX) quadros.removeFirst()
    }

    /** The editor's answer about [iniMs]..[fimMs]; it goes once the pictures of that moment have been read. */
    @Synchronized fun ensinar(rotulo: String, fonte: String, iniMs: Long, fimMs: Long) {
        if (rotulo !in ROTULOS || fimMs < iniMs) return
        if (!feitas.add("$rotulo|$fonte|${iniMs / 3_000}")) return
        // Changed their mind about the same moment: only the newest answer goes
        if (fonte == "mark" || fonte == "right" || fonte == "not_a_scene")
            espera.removeAll { it.fonte != "background" && it.iniMs < fimMs && iniMs < it.fimMs }
        espera += Aula(rotulo, fonte, iniMs, fimMs)
    }

    /**
     * The answers whose pictures are ready ([tudo] = the film is stopping: all that have any). Also turns the
     * confirmed scenes already read into examples and, now and then, a clean moment far from any scene.
     */
    @Synchronized fun prontas(telaMs: Long, sabidas: List<CenaSabida>, daIa: List<Pair<Long, Long>>, tudo: Boolean = false): List<Aula> {
        if (quadros.isEmpty()) return emptyList()
        val lidoAte = quadros.maxOf { it.posMs }
        for (s in sabidas) if (s.rotulo.isNotEmpty() && s.fimMs <= lidoAte) ensinar(s.rotulo, "confirmed", s.iniMs, s.fimMs)
        if (sabidas.any { it.rotulo.isNotEmpty() } && (ultimaLimpaMs < 0 || kotlin.math.abs(telaMs - ultimaLimpaMs) >= LIMPA_A_CADA_MS)) {
            limpa(sabidas.map { it.iniMs to it.fimMs } + daIa + espera.map { it.iniMs to it.fimMs }, telaMs)?.let {
                ultimaLimpaMs = telaMs
                ensinar(SEGURO, "background", it.posMs, it.posMs)
            }
        }
        val vao = espera.filter { a -> tudo || quadros.any { it.posMs >= a.fimMs } || telaMs > a.fimMs + ESPERA_MS }.take(MANDAR_MAX)
        espera.removeAll(vao.toSet())
        return vao.map { it.copy(quadros = escolher(quadros, it.iniMs, it.fimMs)) }.filter { it.quadros.isNotEmpty() }
    }

    private fun limpa(cenas: List<Pair<Long, Long>>, telaMs: Long): QuadroAula? = quadros.filter { q ->
        q.posMs < telaMs && RegrasCena.THRESHOLDS.all { (k, t) -> (q.notas[k] ?: 0f) < t } &&
            cenas.none { (a, b) -> q.posMs > a - LONGE_MS && q.posMs < b + LONGE_MS }
    }.maxByOrNull { it.posMs }

    companion object {
        const val SEGURO = "safe"
        val ROTULOS = setOf(SEGURO, "kissing", "nudity", "sex")
        const val QUADROS_MAX = 900
        const val POR_AULA = 12
        /** At most this many answers in one request (about 25 KB each). */
        const val MANDAR_MAX = 8
        const val LIMPA_A_CADA_MS = 3 * 60_000L
        const val LONGE_MS = 90_000L
        const val ESPERA_MS = 3 * 60_000L

        fun encolher(v: FloatArray): ParteAula {
            var max = 0f
            for (x in v) max = maxOf(max, kotlin.math.abs(x))
            val s = if (max > 0f) max else 1f
            return ParteAula(s, ByteArray(v.size) { i -> Math.round(v[i] / s * 127f).coerceIn(-127, 127).toByte() })
        }

        /** Up to [POR_AULA] pictures of the moment, spread over it; a second less at each end when it is long. */
        fun escolher(quadros: Collection<QuadroAula>, iniMs: Long, fimMs: Long): List<QuadroAula> {
            val corte = if (fimMs - iniMs > 4_000L) 1_000L else 0L
            val dentro = quadros.filter { it.posMs >= iniMs + corte && it.posMs <= fimMs - corte }.sortedBy { it.posMs }
            if (dentro.size <= POR_AULA) return dentro
            val passo = dentro.size.toDouble() / POR_AULA
            return List(POR_AULA) { dentro[(it * passo).toInt()] }
        }

        /** "kind,start,end;..." from the C ("-" = a scene the AI doesn't learn from). */
        fun lerSabidas(s: String): List<CenaSabida> = s.split(';').mapNotNull { p ->
            val x = p.split(',')
            val a = x.getOrNull(1)?.toLongOrNull(); val b = x.getOrNull(2)?.toLongOrNull()
            if (a == null || b == null || b < a) null else CenaSabida(if (x[0] in ROTULOS && x[0] != SEGURO) x[0] else "", a, b)
        }
    }
}

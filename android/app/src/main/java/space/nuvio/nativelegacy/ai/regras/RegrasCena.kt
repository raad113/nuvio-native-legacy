package space.nuvio.nativelegacy.ai.regras

/*
 * NUVIO CLEAN LEGACY: as regras da IA na TV, portadas do CleanStreamSceneRules do Nuvio Clean
 * (mesmos limites e mesmas regras, so o caminho "pela tela"). Sem codigo Android: testadas por
 * tools/ai-test (gradle test --offline).
 */

/** Uma caixa do NudeNet: rotulo, certeza e posicao (fracoes do quadro). */
data class AiBox(val label: String, val score: Float, val x: Float, val y: Float, val w: Float, val h: Float)

/** Partes do corpo expostas (as do NudeNet que contam na conferencia do corpo). */
val EXPOSED_LABELS: Set<String> = setOf(
    "FEMALE_BREAST_EXPOSED", "FEMALE_GENITALIA_EXPOSED", "MALE_GENITALIA_EXPOSED",
    "BUTTOCKS_EXPOSED", "ANUS_EXPOSED",
)

/** Um trecho a cobrir, no tempo desta copia. */
data class Trecho(val ini: Long, val fim: Long, val kind: AiSceneKind)

/** What the model can tell apart. Order = the head's "classes" order. */
enum class AiSceneKind(val id: String) {
    KISSING("kissing"), NUDITY("nudity"), SEX("sex");

    companion object {
        fun of(id: String): AiSceneKind? = entries.firstOrNull { it.id == id }
    }
}

/** One picture the model looked at: where it is in the film and its score per kind (0..1). */
data class AiSceneFrame(val positionMs: Long, val scores: Map<AiSceneKind, Float>)

/** A scene found by the model, in this copy's own time. */
data class AiScene(
    val kind: AiSceneKind,
    val startMs: Long,
    val endMs: Long,
    val peak: Float,
    /** Pictures over the threshold (sent with the hint: the server shares only scenes of 2 or more). */
    val pictures: Int = 1,
) {
    val key: String get() = "ai-${kind.id}-$startMs-$endMs"
}

/** The small "head" that turns an embedding into scores: one row per prompt or class. */
data class AiSceneHead(
    val classes: List<String>,
    val scale: Float,
    /** Row weights, each [dim] long. */
    val rows: List<FloatArray>,
    /** Which class each row belongs to (index into [classes]). */
    val rowClass: IntArray,
    /** Optional bias per row (a trained head has one; the prompt head doesn't). */
    val rowBias: FloatArray,
)

object RegrasCena {
    /** A picture is looked at every this many ms of film. */
    const val STEP_MS = 2_000L

    /** How far ahead of the screen the reading goes. */
    const val LOOK_AHEAD_MS = 60_000L

    /** Two pictures further apart than this (sparse key frames) get pictures in between. */
    const val MAX_GAP_MS = 5_000L

    /**
     * Score from which a picture counts for a kind. Kissing 0.5 -> 0.6 (December 2026): two
     * heads close together (talking, hugging) were blurred as kissing, and the owner's rule
     * is that a wrong blur on an innocent moment is worse than a missed kiss.
     */
    val THRESHOLDS: Map<AiSceneKind, Float> = mapOf(
        AiSceneKind.KISSING to 0.60f,
        AiSceneKind.NUDITY to 0.50f,
        AiSceneKind.SEX to 0.45f,
    )

    /** A scene seen on one picture only must be this sure (otherwise one odd picture would skip). */
    const val SINGLE_FRAME_SCORE = 0.75f

    /**
     * Nudity seen on one picture only must be surer still: a bare-chested fighter scored 0.91
     * on one picture and the fight was blurred (Troy 10:13, build 243). Real nudity shows on
     * several pictures, or comes with a sex score.
     */
    const val SINGLE_FRAME_NUDITY_SCORE = 0.95f

    /**
     * The score one picture alone needs for [kind] to count as a scene: never for kissing or
     * sex. Clayface (December 2026): clay and skin textures gave 35 one-picture "sex" scenes,
     * some at 0.9; a real sex scene lasts long enough for two pictures.
     */
    fun singleFrameScore(kind: AiSceneKind): Float = when (kind) {
        AiSceneKind.NUDITY -> SINGLE_FRAME_NUDITY_SCORE
        AiSceneKind.KISSING, AiSceneKind.SEX -> Float.MAX_VALUE
        else -> SINGLE_FRAME_SCORE
    }

    /** Pictures over the threshold a scene of [kind] needs (a kiss: four in one run). */
    fun minPictures(kind: AiSceneKind): Int = if (kind == AiSceneKind.KISSING) KISSING_MIN_PICTURES else 2

    /**
     * 3 -> 4 (25 December 2026, the owner: "it is too sensitive"). The Handmaid's Tale S2E4: the
     * scene the owner rejected had 3 pictures at 0.93; the other three had 4, 7 and 6.
     */
    const val KISSING_MIN_PICTURES = 4

    /** Body check: nudity stays only with a bare body part this sure (NudeNet). */
    const val BODY_NUDITY_PART = 0.40f

    /**
     * Body check: sex stays only with a bare body part this sure. A very sure sex score alone
     * (0.85) used to be enough, for scenes under the sheets; Clayface's clay scored 0.9, and a
     * wrong blur is worse than a missed scene (the owner's rule, December 2026).
     */
    const val BODY_SEX_PART = 0.25f

    /** True when [scores] flag nudity or sex, so NudeNet should look at the picture. */
    fun needsBodyCheck(scores: Map<AiSceneKind, Float>): Boolean =
        (scores[AiSceneKind.NUDITY] ?: 0f) >= THRESHOLDS.getValue(AiSceneKind.NUDITY) ||
            (scores[AiSceneKind.SEX] ?: 0f) >= THRESHOLDS.getValue(AiSceneKind.SEX)

    /**
     * Second opinion for nudity and sex (December 2026: bare chests, swimwear and dark
     * bedroom shots were blurred). [boxes] are NudeNet's findings on the same picture. A
     * nudity score over its threshold stays only with an exposed body part of at least
     * [BODY_NUDITY_PART]; a sex score with one of at least [BODY_SEX_PART]. Otherwise the score is lowered to just under its threshold,
     * so the picture counts as clean for that kind. Kissing is left as it is.
     */
    fun bodyCheck(scores: Map<AiSceneKind, Float>, boxes: List<AiBox>): Map<AiSceneKind, Float> {
        val bare = boxes.filter { it.label in EXPOSED_LABELS }.maxOfOrNull { it.score } ?: 0f
        val out = scores.toMutableMap()
        val nudityLine = THRESHOLDS.getValue(AiSceneKind.NUDITY)
        val nudity = scores[AiSceneKind.NUDITY] ?: 0f
        if (nudity >= nudityLine && bare < BODY_NUDITY_PART) out[AiSceneKind.NUDITY] = nudityLine - 0.01f
        val sexLine = THRESHOLDS.getValue(AiSceneKind.SEX)
        val sex = scores[AiSceneKind.SEX] ?: 0f
        if (sex >= sexLine && bare < BODY_SEX_PART) out[AiSceneKind.SEX] = sexLine - 0.01f
        return out
    }

    /** Pictures of the same kind this close together make one scene. */
    const val JOIN_MS = 6_000L

    /**
     * Scores per class for one embedding: softmax over all rows of
     * scale * (row . embedding) + bias, then each class's rows added up.
     */
    fun score(head: AiSceneHead, embedding: FloatArray): Map<String, Float> {
        val n = head.rows.size
        if (n == 0) return emptyMap()
        val logits = FloatArray(n)
        for (r in 0 until n) {
            val w = head.rows[r]
            var dot = 0f
            val len = minOf(w.size, embedding.size)
            for (i in 0 until len) dot += w[i] * embedding[i]
            logits[r] = head.scale * dot + head.rowBias.getOrElse(r) { 0f }
        }
        val max = logits.max()
        var sum = 0.0
        val p = DoubleArray(n)
        for (r in 0 until n) {
            p[r] = Math.exp((logits[r] - max).toDouble())
            sum += p[r]
        }
        val out = LinkedHashMap<String, Float>()
        head.classes.forEach { out[it] = 0f }
        for (r in 0 until n) {
            val c = head.classes.getOrNull(head.rowClass[r]) ?: continue
            out[c] = (out[c] ?: 0f) + (p[r] / sum).toFloat()
        }
        return out
    }

    /** Class scores as kinds (the "safe" class is left out). */
    fun kindScores(scores: Map<String, Float>): Map<AiSceneKind, Float> =
        scores.mapNotNull { (k, v) -> AiSceneKind.of(k)?.let { it to v } }.toMap()

    /**
     * Scenes from the pictures looked at so far. For each kind, pictures over its threshold
     * that are at most [JOIN_MS] apart are one scene. A scene needs [minPictures] pictures
     * over the threshold, or one picture at [singleFrameScore] (never for kissing or sex). The true start lies between the last clean picture and the
     * first flagged one, so the scene starts just after that clean picture (or [STEP_MS]
     * before the first flagged one), and it ends at the next clean picture (or [STEP_MS]
     * after the last flagged one). The player adds the profile's safety margin on top.
     */
    fun scenes(frames: List<AiSceneFrame>): List<AiScene> {
        val sorted = frames.sortedBy { it.positionMs }
        val out = mutableListOf<AiScene>()
        for (kind in AiSceneKind.entries) {
            val threshold = THRESHOLDS.getValue(kind)
            var i = 0
            while (i < sorted.size) {
                if ((sorted[i].scores[kind] ?: 0f) < threshold) { i++; continue }
                // A run of flagged pictures, allowing clean ones in between up to JOIN_MS
                val first = i
                var last = i
                var peak = sorted[i].scores[kind] ?: 0f
                var count = 1
                var j = i + 1
                while (j < sorted.size && sorted[j].positionMs - sorted[last].positionMs <= JOIN_MS) {
                    val s = sorted[j].scores[kind] ?: 0f
                    if (s >= threshold) {
                        last = j
                        count++
                        if (s > peak) peak = s
                    }
                    j++
                }
                // Few key frames: a flagged picture of the same kind right next to this run, across
                // a gap of up to BRIDGE_MS with no picture in it, counts too (Troy's 4K copy gave
                // two sure pictures 10 s apart inside one scene); the scenes stay as they are
                fun bridged(k: Int, from: Int) = k in sorted.indices &&
                    kotlin.math.abs(sorted[k].positionMs - sorted[from].positionMs) <= BRIDGE_MS &&
                    (sorted[k].scores[kind] ?: 0f) >= threshold
                if (bridged(first - 1, first)) count++
                if (bridged(last + 1, last)) count++
                if (count >= minPictures(kind) || peak >= singleFrameScore(kind)) {
                    val firstMs = sorted[first].positionMs
                    val lastMs = sorted[last].positionMs
                    val before = sorted.getOrNull(first - 1)?.positionMs
                    val after = sorted.getOrNull(last + 1)?.positionMs
                    val start = if (before != null && firstMs - before <= MAX_GAP_MS) before + 1 else firstMs - STEP_MS
                    val end = if (after != null && after - lastMs <= MAX_GAP_MS) after else lastMs + STEP_MS
                    out += AiScene(kind, start.coerceAtLeast(0L), end, peak, count)
                }
                i = last + 1
            }
        }
        return out.sortedBy { it.startMs }
    }

    /**
     * The parts of [scenes] (of [kinds]) to blur, following the shots: a scene is blurred
     * from its first flagged picture and the blur lifts once two pictures IN A ROW are clean
     * (a cutaway to someone talking), until the next flagged picture. One clean-looking
     * picture between flagged ones keeps the blur (it had flickered, Troy 13:17), and a whole
     * scene was blurred through its cutaways (Troy 5:40, December 2026).
     * A part starts just after the clean picture before it (or [STEP_MS] before its first
     * flagged picture) and ends at the first of the two clean pictures. With [openEnded]
     * (from the screen: the newest picture is now), a part with no two clean pictures after
     * it yet lasts until [tailMs] after the newest picture; otherwise [tailMs] after its last
     * flagged picture, or at a single clean picture that ends the scene.
     * [minCleanMs]: the two clean pictures must be at least this far apart, so faster
     * pictures (from the screen near a scene) don't make the blur lift sooner.
     */
    fun blurSpans(
        frames: List<AiSceneFrame>,
        scenes: List<AiScene>,
        kinds: Set<AiSceneKind>,
        openEnded: Boolean = false,
        tailMs: Long = STEP_MS,
        minCleanMs: Long = 0L,
        /**
         * Reading ahead (disk cache): blurred parts at most this far apart become one even with
         * clean pictures between them, and the newest part stays until the pictures reach this
         * far past its end (a following part may still join it). Close-ups of faces inside a sex
         * scene scored clean and the blur lifted at Troy 7:12 for 12 s (build 245). 0 = off.
         */
        joinMs: Long = 0L,
    ): List<Pair<Long, Long>> {
        val sorted = frames.sortedBy { it.positionMs }
        fun flagged(f: AiSceneFrame) = kinds.any { k -> (f.scores[k] ?: 0f) >= THRESHOLDS.getValue(k) }
        val out = mutableListOf<Pair<Long, Long>>()
        for (scene in scenes) {
            if (scene.kind !in kinds) continue
            val first = sorted.indexOfFirst { it.positionMs >= scene.startMs }.takeIf { it >= 0 } ?: continue
            var spanStart: Long? = null
            var lastFlagMs = 0L
            var firstCleanMs = 0L
            var cleanRun = 0
            var i = first
            while (i < sorted.size && sorted[i].positionMs <= scene.endMs) {
                val f = sorted[i]
                if (flagged(f)) {
                    if (spanStart == null) {
                        val prev = sorted.getOrNull(i - 1)?.positionMs
                        spanStart = if (prev != null && f.positionMs - prev <= MAX_GAP_MS) prev + 1 else f.positionMs - STEP_MS
                    }
                    lastFlagMs = f.positionMs
                    cleanRun = 0
                } else if (spanStart != null) {
                    cleanRun++
                    if (cleanRun == 1) firstCleanMs = f.positionMs
                    // Two clean pictures in a row, at least [minCleanMs] apart (pictures can come quickly)
                    if (cleanRun >= 2 && f.positionMs - firstCleanMs >= minCleanMs) {
                        out += spanStart.coerceAtLeast(0L) to firstCleanMs
                        spanStart = null
                        cleanRun = 0
                    }
                }
                i++
            }
            val open = spanStart ?: continue
            val end = when {
                // Only while this part reaches the newest picture (an older scene has ended)
                openEnded && i >= sorted.size -> sorted.last().positionMs + tailMs
                cleanRun >= 1 -> firstCleanMs
                else -> lastFlagMs + tailMs
            }
            out += open.coerceAtLeast(0L) to end
        }
        // Bridge a gap with no picture at all between two blurred parts (sparse key frames: the
        // blur lifted for 4 s in the middle of a scene, Troy 6:59, build 238); a clean picture
        // in between keeps the gap (a real cutaway)
        val merged = mutableListOf<Pair<Long, Long>>()
        for (span in out.sortedBy { it.first }) {
            val last = merged.lastOrNull()
            val gapClean = last != null && sorted.any { f ->
                !flagged(f) && f.positionMs >= last.second - tailMs && f.positionMs < span.first
            }
            val joins = last != null && (
                (span.first <= last.second + BRIDGE_MS && !gapClean) || span.first - last.second <= joinMs
            )
            if (last != null && joins) {
                merged[merged.size - 1] = last.first to maxOf(last.second, span.second)
            } else {
                merged += span
            }
        }
        // The newest part: until the pictures reach [joinMs] past its end, a part after it may
        // still join, so it stays (no further than the newest picture, or [joinMs] past its end)
        val newest = sorted.lastOrNull()?.positionMs
        if (joinMs > 0 && newest != null && merged.isNotEmpty()) {
            val last = merged.last()
            if (newest < last.second + joinMs) {
                merged[merged.size - 1] = last.first to maxOf(last.second, minOf(newest + STEP_MS, last.second + joinMs))
            }
        }
        return merged
    }

    /** Reading ahead: blurred parts at most this far apart become one, clean pictures or not. */
    const val JOIN_AHEAD_MS = 15_000L

    /** Blurred parts at most this far apart, with no picture between them, become one. */
    const val BRIDGE_MS = 12_000L

    /** Pela tela: o trecho mais novo marcado fica ate 15 s depois da ultima foto, ate fotos limpas. */
    const val SCREEN_TAIL_MS = 15_000L

    /** Pela tela: a cobertura so sai com fotos limpas por pelo menos 3 s. */
    const val SCREEN_MIN_CLEAN_MS = 3_000L

    /**
     * O que cobrir agora, por tipo: [blurSpans] pela tela (aberto no fim) para cada tipo, sem as
     * cenas que o espectador disse que nao eram cena ([fora], tempos que tocam a cena).
     */
    fun cobertura(frames: List<AiSceneFrame>, scenes: List<AiScene>, fora: List<Pair<Long, Long>>): List<Trecho> {
        val ok = scenes.filterNot { s -> fora.any { (a, b) -> s.startMs <= b && a < s.endMs } }
        val out = mutableListOf<Trecho>()
        for (kind in AiSceneKind.entries) {
            val doTipo = ok.filter { it.kind == kind }
            if (doTipo.isEmpty()) continue
            blurSpans(frames, doTipo, setOf(kind), openEnded = true, tailMs = SCREEN_TAIL_MS, minCleanMs = SCREEN_MIN_CLEAN_MS)
                .forEach { (a, b) -> out += Trecho(a, b, kind) }
        }
        return out.sortedBy { it.ini }
    }

    /** Um momento de beijo acima do limite com imagens de menos para ser cena: so para o registro. */
    data class Quase(val posMs: Long, val pico: Float, val fotos: Int)

    /** Os beijos que nao chegaram a [KISSING_MIN_PICTURES] imagens, na ordem do filme. */
    fun quaseBeijos(frames: List<AiSceneFrame>, scenes: List<AiScene>): List<Quase> {
        val limite = THRESHOLDS.getValue(AiSceneKind.KISSING)
        val out = mutableListOf<Quase>()
        var ultima = 0L
        for (f in frames.sortedBy { it.positionMs }) {
            val n = f.scores[AiSceneKind.KISSING] ?: 0f
            if (n < limite || scenes.any { it.kind == AiSceneKind.KISSING && f.positionMs in it.startMs..it.endMs }) continue
            val q = out.lastOrNull()
            if (q != null && f.positionMs - ultima <= JOIN_MS) out[out.size - 1] = q.copy(pico = maxOf(q.pico, n), fotos = q.fotos + 1)
            else out += Quase(f.positionMs, n, 1)
            ultima = f.positionMs
        }
        return out
    }

    /** As cenas que vao como dicas: sem as que o espectador disse que nao eram cena ([fora]). */
    fun partilhaveis(scenes: List<AiScene>, fora: List<Pair<Long, Long>>): List<AiScene> =
        scenes.filterNot { s -> fora.any { (a, b) -> s.startMs <= b && a < s.endMs } }

    /**
     * O que cobrir com imagens lidas a frente (cache do player): como [cobertura], mas partes a ate
     * 15 s uma da outra viram uma so e a mais nova fica ate as imagens passarem 15 s dela (regra do
     * Nuvio Clean para o cache: closes de rosto limpos no meio de uma cena nao tiram a cobertura).
     */
    fun coberturaAdiante(frames: List<AiSceneFrame>, scenes: List<AiScene>, fora: List<Pair<Long, Long>>): List<Trecho> {
        val ok = partilhaveis(scenes, fora)
        val out = mutableListOf<Trecho>()
        for (kind in AiSceneKind.entries) {
            val doTipo = ok.filter { it.kind == kind }
            if (doTipo.isEmpty()) continue
            blurSpans(frames, doTipo, setOf(kind), openEnded = true, tailMs = SCREEN_TAIL_MS, joinMs = JOIN_AHEAD_MS)
                .forEach { (a, b) -> out += Trecho(a, b, kind) }
        }
        return out.sortedBy { it.ini }
    }
}

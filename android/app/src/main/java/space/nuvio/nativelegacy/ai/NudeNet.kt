package space.nuvio.nativelegacy.ai

import ai.onnxruntime.OnnxTensor
import ai.onnxruntime.OrtEnvironment
import ai.onnxruntime.OrtSession
import android.content.Context
import android.graphics.Bitmap
import android.util.Log
import space.nuvio.nativelegacy.ai.regras.AiBox
import java.nio.FloatBuffer

/**
 * NUVIO CLEAN LEGACY: NudeNet 320n (AGPL-3.0), portado do CleanStreamNudeNet do Nuvio Clean, so
 * para a conferencia do corpo: uma imagem com nota de nudez ou sexo so fica marcada com uma parte
 * exposta. Pre-processamento e decodificacao como o nudenet.py 3.4.2: quadro completado a direita
 * e embaixo ate um quadrado, 320 x 320, RGB /255, NCHW; saida [1, 22, 2100].
 */
object NudeNet {
    private const val TAG = "NvIa"
    private const val LADO = 320
    private const val MIN = 0.25f
    private const val NMS = 0.45f

    private val ROTULOS = listOf(
        "FEMALE_GENITALIA_COVERED", "FACE_FEMALE", "BUTTOCKS_EXPOSED", "FEMALE_BREAST_EXPOSED",
        "FEMALE_GENITALIA_EXPOSED", "MALE_BREAST_EXPOSED", "ANUS_EXPOSED", "FEET_EXPOSED",
        "BELLY_COVERED", "FEET_COVERED", "ARMPITS_COVERED", "ARMPITS_EXPOSED", "FACE_MALE",
        "BELLY_EXPOSED", "MALE_GENITALIA_EXPOSED", "ANUS_COVERED", "FEMALE_BREAST_COVERED",
        "BUTTOCKS_COVERED",
    )

    @Volatile private var sessao: OrtSession? = null
    @Volatile var falhou = false
        private set
    @Volatile var erro: String? = null
        private set

    internal val guarda = Guarda("nudenet")

    private fun sessao(c: Context): OrtSession? {
        if (falhou) return null
        sessao?.let { return it }
        return synchronized(this) {
            if (sessao == null && guarda.fechouDurante(c)) {
                falhou = true; erro = "the app closed during the last body check"
                return@synchronized null
            }
            sessao ?: runCatching {
                val op = OrtSession.SessionOptions().apply { setIntraOpNumThreads(2); setInterOpNumThreads(1) }
                guarda.rodar(c) { OrtEnvironment.getEnvironment().createSession(ModelosIa.arquivo(c, ModelosIa.NUDENET).absolutePath, op) }
            }.onFailure {
                falhou = true
                erro = "model load: ${it.javaClass.simpleName}: ${it.message?.take(160)}"
                Log.w(TAG, "[ia] $erro")
            }.getOrNull().also { sessao = it }
        }
    }

    private fun detectar(c: Context, bmp: Bitmap): List<AiBox>? {
        val s = sessao(c) ?: return null
        return runCatching { rodar(c, s, bmp) }
            .onFailure { erro = "frame: ${it.javaClass.simpleName}: ${it.message?.take(160)}" }
            .onSuccess { guarda.deuCerto(c) }.getOrNull()
    }

    /** Quadro largo: quadrados (esquerda, meio quando muito largo, direita), caixas juntadas. */
    fun detectarEmPartes(c: Context, bmp: Bitmap): List<AiBox>? {
        val w = bmp.width; val h = bmp.height
        if (w <= h * 1.2f) return detectar(c, bmp)
        val esquerdas = buildList { add(0); if (w > h * 2) add((w - h) / 2); add(w - h) }.distinct()
        val todas = ArrayList<AiBox>()
        for (e in esquerdas) {
            val parte = Bitmap.createBitmap(bmp, e, 0, h, h)
            val caixas = try { detectar(c, parte) } finally { if (parte !== bmp) parte.recycle() }
            caixas ?: return null
            caixas.mapTo(todas) { b -> b.copy(x = (e + b.x * h) / w, w = b.w * h / w) }
        }
        val ficam = ArrayList<AiBox>()
        for (b in todas.sortedByDescending { it.score }) if (ficam.none { it.label == b.label && iou(it.x, it.y, it.w, it.h, b.x, b.y, b.w, b.h) > NMS }) ficam += b
        return ficam
    }

    private fun rodar(c: Context, s: OrtSession, bmp: Bitmap): List<AiBox> {
        val w = bmp.width; val h = bmp.height
        val lado = maxOf(w, h)
        val quadrado = Bitmap.createBitmap(lado, lado, Bitmap.Config.ARGB_8888)
        android.graphics.Canvas(quadrado).apply { drawColor(android.graphics.Color.BLACK); drawBitmap(bmp, 0f, 0f, null) }
        val esc = Bitmap.createScaledBitmap(quadrado, LADO, LADO, true)
        if (esc !== quadrado) quadrado.recycle()
        val px = IntArray(LADO * LADO)
        esc.getPixels(px, 0, LADO, 0, 0, LADO, LADO)
        esc.recycle()
        val plano = LADO * LADO
        val ent = FloatBuffer.allocate(3 * plano)
        for (i in 0 until plano) {
            val p = px[i]
            ent.put(i, ((p shr 16) and 0xFF) / 255f)
            ent.put(plano + i, ((p shr 8) and 0xFF) / 255f)
            ent.put(2 * plano + i, (p and 0xFF) / 255f)
        }
        val env = OrtEnvironment.getEnvironment()
        return OnnxTensor.createTensor(env, ent, longArrayOf(1, 3, LADO.toLong(), LADO.toLong())).use { t ->
            guarda.rodar(c) { s.run(mapOf(s.inputNames.first() to t)) }.use { r ->
                @Suppress("UNCHECKED_CAST")
                decodificar((r[0].value as Array<Array<FloatArray>>)[0], lado, w, h)
            }
        }
    }

    private class Bruta(val rot: Int, val nota: Float, val x: Float, val y: Float, val w: Float, val h: Float)

    private fun decodificar(out: Array<FloatArray>, lado: Int, qw: Int, qh: Int): List<AiBox> {
        val brutas = ArrayList<Bruta>()
        val esc = lado.toFloat() / LADO
        for (a in 0 until out[0].size) {
            var melhor = -1; var nota = 0f
            for (k in ROTULOS.indices) { val v = out[4 + k][a]; if (v > nota) { nota = v; melhor = k } }
            if (melhor < 0 || nota < MIN) continue
            val bw = out[2][a] * esc; val bh = out[3][a] * esc
            val bx = (out[0][a] * esc - bw / 2).coerceIn(0f, qw.toFloat())
            val by = (out[1][a] * esc - bh / 2).coerceIn(0f, qh.toFloat())
            brutas += Bruta(melhor, nota, bx, by, minOf(bw, qw - bx), minOf(bh, qh - by))
        }
        val ficam = ArrayList<Bruta>()
        for (b in brutas.sortedByDescending { it.nota }) if (ficam.none { it.rot == b.rot && iou(it.x, it.y, it.w, it.h, b.x, b.y, b.w, b.h) > NMS }) ficam += b
        return ficam.map { AiBox(ROTULOS[it.rot], it.nota, it.x / qw, it.y / qh, it.w / qw, it.h / qh) }
    }

    private fun iou(ax: Float, ay: Float, aw: Float, ah: Float, bx: Float, by: Float, bw: Float, bh: Float): Float {
        val x1 = maxOf(ax, bx); val y1 = maxOf(ay, by)
        val x2 = minOf(ax + aw, bx + bw); val y2 = minOf(ay + ah, by + bh)
        val inter = maxOf(0f, x2 - x1) * maxOf(0f, y2 - y1)
        val uniao = aw * ah + bw * bh - inter
        return if (uniao <= 0f) 0f else inter / uniao
    }
}

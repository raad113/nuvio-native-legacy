package space.nuvio.nativelegacy.ai

import ai.onnxruntime.OnnxTensor
import ai.onnxruntime.OrtEnvironment
import ai.onnxruntime.OrtSession
import android.content.Context
import android.graphics.Bitmap
import android.util.Log
import org.json.JSONObject
import space.nuvio.nativelegacy.ai.regras.AiSceneHead
import space.nuvio.nativelegacy.ai.regras.AiSceneKind
import space.nuvio.nativelegacy.ai.regras.RegrasCena
import java.nio.FloatBuffer

/**
 * NUVIO CLEAN LEGACY: o modelo de cenas, portado do CleanStreamSceneModel do Nuvio Clean.
 * TinyCLIP ViT-40M/32 transforma a imagem em 512 numeros; a "cabeca" v4 (scene_head_4.json, a
 * mesma do Nuvio Clean) da as notas de seguro, beijo, nudez e sexo. Entrada RGB 224 x 224,
 * normalizada como o CLIP, NCHW. Imagem mais larga que 1,9:1: tres quadrados (o do meio
 * primeiro), cada tipo fica com a maior nota.
 */
object ModeloCena {
    private const val TAG = "NvIa"
    private const val LADO = 224
    private val MEDIA = floatArrayOf(0.48145466f, 0.4578275f, 0.40821073f)
    private val DESVIO = floatArrayOf(0.26862954f, 0.26130258f, 0.27577711f)

    @Volatile private var sessao: OrtSession? = null
    @Volatile private var cabeca: AiSceneHead? = null
    @Volatile var falhou = false
        private set
    @Volatile var erro: String? = null
        private set

    internal val guarda = Guarda("cena")

    /** Carrega o modelo e a cabeca (depois de ModelosIa.garantir); null quando nao roda aqui. */
    private fun pronto(c: Context): Pair<OrtSession, AiSceneHead>? {
        if (falhou) return null
        val s = sessao; val h = cabeca
        if (s != null && h != null) return s to h
        return synchronized(this) {
            if (sessao == null && guarda.fechouDurante(c)) {
                falhou = true; erro = "the app closed during the last scene check"
                return@synchronized null
            }
            runCatching {
                val h2 = cabeca ?: lerCabeca(ModelosIa.arquivo(c, ModelosIa.HEAD).readText()).also { cabeca = it }
                val s2 = sessao ?: guarda.rodar(c) {
                    val op = OrtSession.SessionOptions().apply { setIntraOpNumThreads(2); setInterOpNumThreads(1) }
                    OrtEnvironment.getEnvironment().createSession(ModelosIa.arquivo(c, ModelosIa.ENCODER).absolutePath, op)
                }.also { sessao = it }
                s2 to h2
            }.onFailure {
                falhou = true
                erro = "model load: ${it.javaClass.simpleName}: ${it.message?.take(160)}"
                Log.w(TAG, "[ia] $erro")
            }.getOrNull()
        }
    }

    private fun lerCabeca(texto: String): AiSceneHead {
        val j = JSONObject(texto)
        val classes = j.getJSONArray("classes").let { a -> List(a.length()) { a.getString(it) } }
        val rs = j.getJSONArray("rows")
        val rows = ArrayList<FloatArray>(rs.length())
        val cls = IntArray(rs.length())
        val bias = FloatArray(rs.length())
        for (r in 0 until rs.length()) {
            val o = rs.getJSONObject(r)
            val w = o.getJSONArray("w")
            rows += FloatArray(w.length()) { w.getDouble(it).toFloat() }
            cls[r] = o.getInt("c")
            bias[r] = o.optDouble("b", 0.0).toFloat()
        }
        val h = AiSceneHead(classes, j.optDouble("scale", 100.0).toFloat(), rows, cls, bias)
        require(h.classes == listOf("safe", "kissing", "nudity", "sex") && h.rows.isNotEmpty() &&
            h.rows.all { it.size == 512 }) { "head not valid" }
        return h
    }

    /**
     * Notas por tipo de [bmp]; null quando o modelo nao roda. [noMeio] recebe as notas do
     * quadrado do meio antes dos lados (cobre cerca de um segundo antes num filme largo).
     */
    fun notas(c: Context, bmp: Bitmap, noMeio: ((Map<AiSceneKind, Float>) -> Unit)? = null): Map<AiSceneKind, Float>? {
        val (s, h) = pronto(c) ?: return null
        return runCatching {
            val w = bmp.width; val ht = bmp.height
            val lado = minOf(w, ht)
            val esquerdas = if (w > ht * 1.9f) listOf(0, (w - lado) / 2, w - lado) else listOf((w - lado) / 2)
            val topo = (ht - lado) / 2
            val melhor = HashMap<AiSceneKind, Float>()
            val ordem = if (esquerdas.size == 3) listOf(1, 0, 2) else esquerdas.indices.toList()
            for (i in ordem) {
                val parte = Bitmap.createBitmap(bmp, esquerdas[i], topo, lado, lado)
                val esc = Bitmap.createScaledBitmap(parte, LADO, LADO, true)
                if (parte !== bmp && parte !== esc) parte.recycle()
                val emb = try { embutir(c, s, esc) } finally { if (esc !== bmp) esc.recycle() }
                RegrasCena.kindScores(RegrasCena.score(h, emb)).forEach { (k, v) -> if (v > (melhor[k] ?: 0f)) melhor[k] = v }
                if (i == 1 && esquerdas.size == 3) noMeio?.let { cb -> runCatching { cb(melhor.toMap()) } }
            }
            melhor.toMap()
        }.onFailure {
            erro = "picture: ${it.javaClass.simpleName}: ${it.message?.take(160)}"
            Log.w(TAG, "[ia] $erro")
        }.onSuccess { guarda.deuCerto(c) }.getOrNull()
    }

    private fun embutir(c: Context, s: OrtSession, esc: Bitmap): FloatArray {
        val px = IntArray(LADO * LADO)
        esc.getPixels(px, 0, LADO, 0, 0, LADO, LADO)
        val plano = LADO * LADO
        val ent = FloatBuffer.allocate(3 * plano)
        for (i in 0 until plano) {
            val p = px[i]
            ent.put(i, (((p shr 16) and 0xFF) / 255f - MEDIA[0]) / DESVIO[0])
            ent.put(plano + i, (((p shr 8) and 0xFF) / 255f - MEDIA[1]) / DESVIO[1])
            ent.put(2 * plano + i, ((p and 0xFF) / 255f - MEDIA[2]) / DESVIO[2])
        }
        val env = OrtEnvironment.getEnvironment()
        return OnnxTensor.createTensor(env, ent, longArrayOf(1, 3, LADO.toLong(), LADO.toLong())).use { t ->
            guarda.rodar(c) { s.run(mapOf(s.inputNames.first() to t)) }.use { r ->
                @Suppress("UNCHECKED_CAST")
                (r[0].value as Array<FloatArray>)[0]
            }
        }
    }
}

package space.nuvio.nativelegacy.ai

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.ColorMatrix
import android.graphics.ColorMatrixColorFilter
import android.graphics.Paint
import android.os.Handler
import android.os.Looper
import android.os.Process
import android.os.SystemClock
import android.util.Log
import android.view.PixelCopy
import android.view.SurfaceView
import org.json.JSONArray
import org.json.JSONObject
import space.nuvio.nativelegacy.ai.regras.AiScene
import space.nuvio.nativelegacy.ai.regras.AiSceneFrame
import space.nuvio.nativelegacy.ai.regras.AiSceneKind
import space.nuvio.nativelegacy.ai.regras.Ajudantes
import space.nuvio.nativelegacy.ai.regras.Aulas
import space.nuvio.nativelegacy.ai.regras.Lembradas
import space.nuvio.nativelegacy.ai.regras.Luz
import space.nuvio.nativelegacy.ai.regras.RegrasCena
import space.nuvio.nativelegacy.ai.regras.RegrasLeitura
import space.nuvio.nativelegacy.ai.regras.Tropeco
import java.io.File
import java.lang.ref.WeakReference
import java.security.MessageDigest
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit

/**
 * NUVIO CLEAN LEGACY: a IA na TV, pela tela (o dono, 18/12/2026). Uma vez por segundo (duas por
 * segundo a ate 30 s de uma imagem marcada, quando a conta leva menos de 350 ms) a imagem do
 * filme e copiada da SurfaceView do player (PixelCopy, 224 px de altura), clareada quando escura,
 * avaliada pelo TinyCLIP e, com nota de nudez ou sexo, conferida pelo NudeNet. As regras
 * (RegrasCena) dao as cenas e o que cobrir; o C le tudo uma vez por segundo (NvPlayer.iaEstado)
 * e cobre com a cobertura C. Nenhuma imagem sai da TV.
 *
 * Um fio so, de prioridade baixa; o ONNX Runtime usa 2 fios. O filme tropecando (20 quadros
 * perdidos em 30 s) para a IA neste filme, guardando o que ela achou. As imagens avaliadas perto
 * de alguma coisa ficam guardadas por copia (as 200 mais novas) e a proxima vez comeca coberta.
 */
object IaTela {
    private const val TAG = "NvIa"
    private const val ALTURA = 224
    private const val PASSO_MS = 1_000L
    private const val PASSO_RAPIDO_MS = 500L
    private const val RAPIDO_POR_MS = 30_000L
    private const val RAPIDO_ATE_MS = 350L
    private const val GUARDADAS_MAX = 200
    /** Versao da primeira cabeca (a v5, ModeloCena); as notas guardadas de outra cabeca nao valem. */
    private const val VERSAO_CABECA = 5
    private fun versaoNotas() = VERSAO_CABECA + 1000 * ModeloCena.versaoTreinada

    // Ensinar a IA (AulasCena.kt): so com a chave de editor (o C liga a cada passo)
    private val aulas = Aulas()
    @Volatile private var ensinando = false

    // Estados para a linha do player (o C escreve o texto)
    const val E_DESLIGADA = 0
    const val E_BAIXANDO = 1
    const val E_COMECANDO = 2
    const val E_VENDO = 3
    const val E_TROPECOU = 4
    const val E_SEM_IMAGEM = 5
    const val E_FECHOU = 6
    const val E_BAIXA_FALHOU = 7
    const val E_NAO_RODA = 8
    const val E_ADIANTE = 9

    private val principal = Handler(Looper.getMainLooper())

    // O que o player diz a cada tique (250 ms)
    @Volatile private var posMs = 0L
    @Volatile private var tocando = false
    @Volatile private var perdidos = 0L
    @Volatile private var tiqueEm = 0L
    /** Ate onde o player ja baixou (a leitura a frente nunca passa daqui menos 5 s). */
    @Volatile private var bufMs = 0L
    @Volatile private var sv: WeakReference<SurfaceView>? = null

    @Volatile private var estado = E_DESLIGADA
    @Volatile private var geracao = 0
    @Volatile private var chave = ""
    private var ctx: Context? = null

    private val trava = Any()
    private val frames = ArrayList<AiSceneFrame>()
    @Volatile private var cenas: List<AiScene> = emptyList()
    private val fora = ArrayList<Pair<Long, Long>>()

    // Numeros para o registro
    @Volatile private var nFotos = 0
    @Volatile private var nPretas = 0
    @Volatile private var nClareadas = 0
    @Volatile private var nCorpo = 0
    @Volatile private var nCorpoLimpou = 0
    @Volatile private var nLembradas = 0
    @Volatile private var msTotal = 0L
    @Volatile private var relato = ""
    /** Por que a leitura a frente nao esta ligada ("" = ligada ou ainda nao tentada). */
    @Volatile private var semFrente = ""
    private val luz = Luz()   // so o fio da IA deste filme a usa
    // Lendo a frente no cache do player (LeitorCache): a cobertura usa as regras do cache
    @Volatile private var adiante = false
    @Volatile private var leitorAtual: LeitorCache? = null
    @Volatile private var frenteS = 0

    /** Do tique do NvPlayer (fio principal). */
    @JvmStatic fun tique(pos: Long, tocandoAgora: Boolean, quadrosPerdidos: Long, superficie: SurfaceView?, buffer: Long) {
        posMs = pos; tocando = tocandoAgora; perdidos = quadrosPerdidos; tiqueEm = SystemClock.elapsedRealtime(); bufMs = buffer
        if (superficie != null && sv?.get() !== superficie) sv = WeakReference(superficie)
    }

    /**
     * Liga para um filme (`chave` = titulo + arquivo + tamanho, so para guardar as notas desta
     * copia) ou desliga (ligar = false). Cada chamada comeca do zero.
     */
    @JvmStatic fun ligar(context: Context, ligar: Boolean, chaveCopia: String) {
        val minha: Int
        synchronized(trava) {
            salvar()
            minha = ++geracao
            frames.clear(); fora.clear(); cenas = emptyList(); aulas.limpar(); ensinando = false
            nFotos = 0; nPretas = 0; nClareadas = 0; nCorpo = 0; nCorpoLimpou = 0; nLembradas = 0; msTotal = 0L; relato = ""; semFrente = ""
            chave = if (ligar) chaveCopia else ""
            ctx = context.applicationContext
            estado = if (ligar) E_COMECANDO else E_DESLIGADA
            adiante = false; frenteS = 0
            posMs = 0L; bufMs = 0L   // a posicao do filme anterior nao vale para abrir o leitor deste
        }
        // O leitor do filme anterior para ja (revisao: seguia decodificando ate ~20 s)
        leitorAtual?.soltar(); leitorAtual = null
        if (!ligar) return
        val t = Thread({
            Process.setThreadPriority(Process.THREAD_PRIORITY_BACKGROUND)
            try { rodar(context.applicationContext, minha) } catch (t: Throwable) {
                Log.w(TAG, "[ia] stopped: ${t.javaClass.simpleName}: ${t.message?.take(120)}")
                if (minha == geracao) relato = "stopped by an error: ${t.javaClass.simpleName}"
            }
        }, "nv-ia")
        t.isDaemon = true
        t.start()
    }

    /** "Nao e cena" no cartao: a cena da IA que contem [iniMs] nao e mais coberta neste filme. */
    @JvmStatic fun naoCena(iniMs: Long) {
        synchronized(trava) { fora += iniMs to iniMs }
    }

    /** A resposta do editor sobre um momento (rotulo "safe", "kissing", "nudity" ou "sex"). */
    @JvmStatic fun ensinar(rotulo: String, fonte: String, iniMs: Long, fimMs: Long) {
        if (ensinando) aulas.ensinar(rotulo, fonte, iniMs, fimMs)
    }

    /**
     * Para o C, a cada 10 s (e com [fim] = 1 antes de desligar): as respostas prontas para
     * POST /api/teach como {"bags":[...]}, ou "". [sabidas] = as cenas da lista ("tipo,ini,fim;...").
     */
    @JvmStatic fun aulasJson(editor: Boolean, sabidas: String, fim: Boolean): String {
        if (!editor) { if (ensinando) { ensinando = false; aulas.limpar() }; return "" }
        ensinando = estado != E_DESLIGADA
        val daIa = synchronized(trava) { cenas.map { it.startMs to it.endMs } }
        val prontas = aulas.prontas(posMs, Aulas.lerSabidas(sabidas), daIa, fim)
        if (prontas.isEmpty()) return ""
        val bags = JSONArray()
        for (a in prontas) {
            val quadros = JSONArray()
            for (q in a.quadros) {
                val partes = JSONArray()
                for (p in q.partes) partes.put(JSONObject().put("s", p.escala.toDouble())
                    .put("q", android.util.Base64.encodeToString(p.q, android.util.Base64.NO_WRAP)))
                quadros.put(JSONObject().put("t", q.posMs).put("tiles", partes))
            }
            bags.put(JSONObject().put("label", a.rotulo).put("source", a.fonte).put("startMs", a.iniMs).put("endMs", a.fimMs).put("frames", quadros))
        }
        return JSONObject().put("bags", bags).toString()
    }

    /**
     * Para o C, uma vez por segundo: {"e":estado,"p":progresso,"c":[{"a":ini,"b":fim,"k":tipo,"o":1 com o fim ainda desconhecido}...],
     * "s":[{"a","b","k","m":pico,"f":fotos}...],"r":"linha de registro"} ("r" por ultimo).
     */
    @JvmStatic fun estadoJson(): String {
        val o = JSONObject()
        o.put("e", estado)
        o.put("p", ModelosIa.progresso)
        synchronized(trava) {
            val c = JSONArray()
            val nova = frames.maxOfOrNull { it.positionMs } ?: 0L
            val trechos = if (adiante) RegrasCena.coberturaAdiante(frames, cenas, fora) else RegrasCena.cobertura(frames, cenas, fora)
            if (estado != E_DESLIGADA) for (t in trechos) c.put(JSONObject().put("a", t.ini).put("b", t.fim).put("k", t.kind.id).apply {
                if (t.fim > nova) put("o", 1)   // as fotos ainda nao passaram do fim: ele pode mudar
            })
            o.put("c", c)
            val s = JSONArray()
            for (x in RegrasCena.partilhaveis(cenas, fora).take(64)) s.put(JSONObject().put("a", x.startMs).put("b", x.endMs).put("k", x.kind.id).put("m", x.peak.toDouble().takeIf { it.isFinite() } ?: 0.0).put("f", x.pictures))
            o.put("s", s)
        }
        o.put("f", frenteS)
        o.put("r", relato)
        return o.toString()
    }

    private fun rodar(c: Context, minha: Int) {
        fun vale() = minha == geracao
        // Uma falha que fechou o app da ultima vez: a IA fica desligada (o C desliga o ajuste)
        if (ModeloCena.guarda.fechouDurante(c) || NudeNet.guarda.fechouDurante(c) || LeitorCache.guarda.fechouDurante(c)) {
            if (vale()) { estado = E_FECHOU; relato = "the app closed during the AI last time; turned off" }
            return
        }
        if (!ModelosIa.parecemBaixados(c) && vale()) estado = E_BAIXANDO
        if (!ModelosIa.garantir(c)) {
            if (vale()) { estado = E_BAIXA_FALHOU; relato = "download failed: ${ModelosIa.erro}" }
            return
        }
        if (!vale()) return
        luz.limpar()
        ModeloCena.escolherCabeca(c)
        Log.i(TAG, "[ia] head: " + if (ModeloCena.versaoTreinada > 0) "trained version ${ModeloCena.versaoTreinada}" else "first (v$VERSAO_CABECA)")
        carregar(c)
        // Primeiro a frente, no cache do player; sem ele (ou desistindo), pela tela como antes. Quando o
        // motivo passa (o filme ainda nao estava no cache), tenta de novo a cada minuto, ate 8 vezes.
        var rodadas = 0
        while (vale()) {
            val porque = lerAdiante(c, minha)
            rodadas++
            if (porque == PARAR || porque == null || !vale()) return
            val deNovo = porque.startsWith(DE_NOVO) && rodadas < 8
            semFrente = porque.removePrefix(DE_NOVO)
            relato = "reading ahead off: ${porque.removePrefix(DE_NOVO)}" + if (deNovo) " (trying again in a minute)" else ""
            Log.i(TAG, "[ia] $relato")
            synchronized(trava) { if (vale()) estado = E_VENDO else return }
            val prazo = if (deNovo) SystemClock.elapsedRealtime() + 60_000L else Long.MAX_VALUE
            if (loopTela(c, minha, prazo) != 0) return
        }
    }

    /** O jeito antigo, pela tela: ate [prazo] (0 = acabou o prazo, tentar ler a frente de novo) ou o fim (1). */
    private fun loopTela(c: Context, minha: Int, prazo: Long): Int {
        fun vale() = minha == geracao
        val tropeco = Tropeco()
        var copiaFalhas = 0
        var corFalhas = 0
        var ultMs = Long.MAX_VALUE
        var inicio = 0L
        var marcadaEm = Long.MIN_VALUE / 2
        var relatoEm = SystemClock.elapsedRealtime()
        var salvoEm = SystemClock.elapsedRealtime()
        while (vale()) {
            if (SystemClock.elapsedRealtime() > prazo) return 0
            val rapido = ultMs < RAPIDO_ATE_MS && posMs - marcadaEm < RAPIDO_POR_MS
            val passo = if (rapido) PASSO_RAPIDO_MS else PASSO_MS
            Thread.sleep((passo - (SystemClock.elapsedRealtime() - inicio)).coerceIn(100L, passo))
            if (!vale()) return 1
            val agora = SystemClock.elapsedRealtime()
            if (agora - salvoEm > 60_000L) { salvoEm = agora; synchronized(trava) { salvar() } }
            if (agora - relatoEm > 60_000L) { relatoEm = agora; relato = linha() }
            if (tropeco.notar(agora, perdidos)) {
                if (!vale()) return 1
                estado = E_TROPECOU
                relato = "stopped for this film: it was stuttering (${linha()})"
                Log.i(TAG, "[ia] $relato")
                synchronized(trava) { salvar() }
                return 1
            }
            if (!tocando || agora - tiqueEm > 2_000L) continue
            inicio = agora
            val pos = posMs
            val bmp = copiar()
            if (bmp == null) {
                if (++copiaFalhas >= 5) {
                    if (!vale()) return 1
                    estado = E_SEM_IMAGEM; relato = "the picture can't be copied on this copy"
                    Log.i(TAG, "[ia] $relato"); return 1
                }
                continue
            }
            copiaFalhas = 0
            try {
                val px = IntArray(bmp.width * bmp.height)
                bmp.getPixels(px, 0, bmp.width, 0, 0, bmp.width, bmp.height)
                val alto = Ajudantes.alto(px); luz.notar(alto)
                if (alto in 0 until luz.preto) {
                    // Quase preta: nao e avaliada, conta como limpa
                    nPretas++
                    adicionar(minha, pos, AiSceneKind.entries.associateWith { 0f })
                    continue
                }
                var r = 0L; var g = 0L; var b = 0L
                for (p in px) { r += (p shr 16) and 0xFF; g += (p shr 8) and 0xFF; b += p and 0xFF }
                val n = px.size.coerceAtLeast(1)
                if (Ajudantes.corEstranha((r / n).toInt(), (g / n).toInt(), (b / n).toInt())) {
                    if (++corFalhas >= 10) {
                        if (!vale()) return 1
                        estado = E_SEM_IMAGEM; relato = "the copied picture comes out green or purple (Dolby Vision?)"
                        Log.i(TAG, "[ia] $relato"); return 1
                    }
                    continue
                }
                corFalhas = 0
                val claro = clarear(bmp, Ajudantes.ganho(alto, luz.preto, luz.ganhoMax))
                if (claro !== bmp) nClareadas++
                try {
                    val notas = avaliar(c, claro, pos) { meio ->
                        // O quadrado do meio ja marcado: cobre agora, os lados so somam
                        if (RegrasCena.THRESHOLDS.any { (k, t) -> (meio[k] ?: 0f) >= t }) { adicionar(minha, pos, meio); marcadaEm = pos }
                    }
                    if (notas == null) {
                        if (ModeloCena.falhou || NudeNet.falhou) {
                            if (!vale()) return 1
                            val fechou = (ModeloCena.erro ?: NudeNet.erro).orEmpty().contains("closed")
                            estado = if (fechou) E_FECHOU else E_NAO_RODA
                            relato = "the AI can't run here: ${ModeloCena.erro ?: NudeNet.erro}"
                            Log.i(TAG, "[ia] $relato"); return 1
                        }
                        continue
                    }
                    ultMs = SystemClock.elapsedRealtime() - inicio
                    nFotos++; msTotal += ultMs
                    adicionar(minha, pos, notas)
                    if (RegrasCena.THRESHOLDS.any { (k, t) -> (notas[k] ?: 0f) >= t }) marcadaEm = pos
                } finally {
                    if (claro !== bmp) claro.recycle()
                }
            } finally {
                bmp.recycle()
            }
        }
        return 1
    }

    private enum class Fim { OK, PRETA, COR, MODELO, NULO }
    private const val PARAR = "\u0000stop"
    private const val DE_NOVO = "\u0001"

    /**
     * O trabalho de uma imagem, pela tela ou lida a frente: quase preta conta como limpa sem avaliar;
     * cor estranha (verde/roxo) nao conta; senao clareia, avalia e confere o corpo. [aoMarcar] quando
     * a imagem (ou o quadrado do meio) passa do limite de algum tipo.
     */
    private fun processar(c: Context, minha: Int, pos: Long, bmp: Bitmap, aoMarcar: () -> Unit): Fim {
        val px = IntArray(bmp.width * bmp.height)
        bmp.getPixels(px, 0, bmp.width, 0, 0, bmp.width, bmp.height)
        val alto = Ajudantes.alto(px); luz.notar(alto)
        if (alto in 0 until luz.preto) {
            nPretas++
            adicionar(minha, pos, AiSceneKind.entries.associateWith { 0f })
            return Fim.PRETA
        }
        var r = 0L; var g = 0L; var b = 0L
        for (p in px) { r += (p shr 16) and 0xFF; g += (p shr 8) and 0xFF; b += p and 0xFF }
        val n = px.size.coerceAtLeast(1)
        if (Ajudantes.corEstranha((r / n).toInt(), (g / n).toInt(), (b / n).toInt())) return Fim.COR
        val claro = clarear(bmp, Ajudantes.ganho(alto, luz.preto, luz.ganhoMax))
        if (claro !== bmp) nClareadas++
        try {
            val notas = avaliar(c, claro, pos) { meio ->
                if (RegrasCena.THRESHOLDS.any { (k, t) -> (meio[k] ?: 0f) >= t }) { adicionar(minha, pos, meio); aoMarcar() }
            } ?: return if (ModeloCena.falhou || NudeNet.falhou) Fim.MODELO else Fim.NULO
            nFotos++
            adicionar(minha, pos, notas)
            if (RegrasCena.THRESHOLDS.any { (k, t) -> (notas[k] ?: 0f) >= t }) aoMarcar()
            return Fim.OK
        } finally {
            if (claro !== bmp) claro.recycle()
        }
    }

    /**
     * Le o filme a frente da tela no cache do player (plano 2026-12-19-ai-look-ahead). Devolve por que
     * parou para voltar a tela ([DE_NOVO] na frente quando vale tentar de novo daqui a um minuto),
     * [PARAR] quando a IA deve parar de vez, ou null quando a IA foi desligada ou trocou de filme.
     */
    private fun lerAdiante(c: Context, minha: Int): String? {
        fun vale() = minha == geracao
        val np = space.nuvio.nativelegacy.NvPlayer
        // TV de pouca memoria: um segundo decodificador ao lado do filme pesa demais (revisao)
        if (np.poucaRamAparelho) return "a low-memory TV (the screen is used instead)"
        // A fonte DESTE filme: o C pode ligar a IA antes de o player abrir a copia nova (revisao)
        var fonte: space.nuvio.nativelegacy.NvPlayer.FonteIa? = null
        for (t in 0 until 20) {
            if (!vale()) return null
            val f = np.fonteIa
            if (f != null && f.url == np.urlParaIa) { fonte = f; break }
            Thread.sleep(500L)
        }
        if (fonte == null) {
            val porque = np.porqueSemFonteIa
            // Sem cache, HLS/DASH e pouco espaco nao mudam neste filme; "ainda abrindo" pode mudar
            return if (porque.contains("HLS") || porque.contains("off") || porque.contains("space")) porque
                   else DE_NOVO + (porque.ifEmpty { "the film's disk cache isn't ready" })
        }
        val leitor = LeitorCache(c, fonte)
        leitorAtual = leitor
        if (!vale()) { leitor.soltar(); return null }
        try {
            if (!leitor.abrir(posMs)) return if (vale()) DE_NOVO + "the film didn't open from the cache: ${leitor.motivo}" else null
            synchronized(trava) {
                if (!vale()) return null
                adiante = true
                estado = E_ADIANTE
                semFrente = ""
                relato = "reading ahead on (decoder ${leitor.decoder})"
            }
            Log.i(TAG, "[ia] $relato")
            val tropeco = Tropeco()
            var cursor = posMs - RegrasLeitura.PASSO_MS
            var conta = RegrasLeitura.Contagem()
            var relatoEm = SystemClock.elapsedRealtime(); var salvoEm = relatoEm
            while (vale()) {
                val agora = SystemClock.elapsedRealtime()
                if (agora - salvoEm > 60_000L) { salvoEm = agora; synchronized(trava) { salvar() } }
                if (agora - relatoEm > 60_000L) { relatoEm = agora; relato = "reading ahead: ${linha()}" }
                if (tropeco.notar(agora, perdidos)) return "the film was dropping pictures"
                val tela = posMs
                val volta = RegrasLeitura.recomecar(cursor, tela)
                if (volta != cursor) cursor = volta - RegrasLeitura.PASSO_MS   // uma busca: le de novo a partir da tela
                synchronized(trava) { if (vale()) frenteS = ((cursor - tela) / 1000L).toInt().coerceAtLeast(0) }
                val prox = RegrasLeitura.proximo(cursor, tela, bufMs)
                if (prox == null) { Thread.sleep(500L); continue }
                val t0 = SystemClock.elapsedRealtime()
                when (val r = leitor.quadro(prox)) {
                    is LeitorCache.Resultado.Quadro -> {
                        val fim = try { processar(c, minha, r.posMs, r.bmp) {} } finally { r.bmp.recycle() }
                        if (fim == Fim.MODELO) {
                            synchronized(trava) {
                                if (!vale()) return null
                                val fechou = (ModeloCena.erro ?: NudeNet.erro).orEmpty().contains("closed")
                                estado = if (fechou) E_FECHOU else E_NAO_RODA
                                relato = "the AI can't run here: ${ModeloCena.erro ?: NudeNet.erro}"
                            }
                            return PARAR
                        }
                        val ms = SystemClock.elapsedRealtime() - t0
                        // A imagem ja passou na tela quando ficou pronta: a leitura nao esta a frente
                        val atras = if (r.posMs < posMs) conta.atras + 1 else 0
                        conta = when (fim) {
                            Fim.OK, Fim.PRETA -> conta.copy(faltas = 0, erros = 0, inuteis = 0, atras = atras,
                                lidas = conta.lidas + 1, msTotal = conta.msTotal + ms)
                            else -> conta.copy(faltas = 0, erros = 0, inuteis = conta.inuteis + 1, atras = atras)
                        }
                        if (fim == Fim.OK) msTotal += ms
                        cursor = maxOf(prox, r.posMs)
                    }
                    is LeitorCache.Resultado.NaoGuardado -> { conta = conta.copy(faltas = conta.faltas + 1); Thread.sleep(1_000L) }
                    is LeitorCache.Resultado.Repetido -> cursor = prox
                    is LeitorCache.Resultado.Falhou -> { conta = conta.copy(erros = conta.erros + 1); cursor = prox }
                }
                leitor.inutil?.let { return it }
                RegrasLeitura.desistir(conta)?.let { why ->
                    // Faltas no cache podem passar (o player baixa mais): tentar de novo depois
                    return if (conta.faltas >= RegrasLeitura.FALHAS_MAX) DE_NOVO + why else why
                }
            }
            return null
        } finally {
            synchronized(trava) { if (minha == geracao) { adiante = false; frenteS = 0 } }
            leitor.soltar()
            if (leitorAtual === leitor) leitorAtual = null
        }
    }

    /** TinyCLIP e, com nota de nudez ou sexo, a conferencia do corpo pelo NudeNet. */
    private fun avaliar(c: Context, bmp: Bitmap, pos: Long, noMeio: (Map<AiSceneKind, Float>) -> Unit): Map<AiSceneKind, Float>? {
        var caixas: List<space.nuvio.nativelegacy.ai.regras.AiBox>? = null
        var olhou = false
        fun conferir(n: Map<AiSceneKind, Float>): Map<AiSceneKind, Float> {
            if (!RegrasCena.needsBodyCheck(n)) return n
            if (!olhou) { olhou = true; caixas = NudeNet.detectarEmPartes(c, bmp); if (caixas != null) nCorpo++ }
            return caixas?.let { RegrasCena.bodyCheck(n, it) } ?: n
        }
        val partes = if (ensinando) ArrayList<FloatArray>(3) else null
        val notas = ModeloCena.notas(c, bmp, partes) { meio -> noMeio(conferir(meio)) } ?: return null
        val conf = conferir(notas)
        if (conf != notas) nCorpoLimpou++
        if (partes != null) aulas.notar(pos, partes, conf)
        return conf
    }

    private fun adicionar(minha: Int, pos: Long, notas: Map<AiSceneKind, Float>) {
        synchronized(trava) {
            // Um fio do filme anterior que terminou uma conta depois da troca nao escreve no novo
            if (minha != geracao) return
            frames.removeAll { it.positionMs == pos }
            frames += AiSceneFrame(pos, notas)
            cenas = RegrasCena.scenes(frames)
        }
    }

    private fun clarear(bmp: Bitmap, ganho: Float): Bitmap {
        if (ganho <= 1f) return bmp
        val out = Bitmap.createBitmap(bmp.width, bmp.height, Bitmap.Config.ARGB_8888)
        val tinta = Paint().apply { colorFilter = ColorMatrixColorFilter(ColorMatrix().apply { setScale(ganho, ganho, ganho, 1f) }) }
        Canvas(out).drawBitmap(bmp, 0f, 0f, tinta)
        return out
    }

    /** A imagem da SurfaceView do player, 224 px de altura; null quando nao da. */
    private fun copiar(): Bitmap? {
        val s = sv?.get() ?: return null
        val w = s.width; val h = s.height
        if (w <= 0 || h <= 0) return null
        val bw = (ALTURA.toFloat() * w / h).toInt().coerceIn(1, ALTURA * 3)
        val bmp = try { Bitmap.createBitmap(bw, ALTURA, Bitmap.Config.ARGB_8888) } catch (_: OutOfMemoryError) { return null }
        val fim = CountDownLatch(1)
        var ok = false
        principal.post {
            try {
                if (!s.holder.surface.isValid) { fim.countDown(); return@post }
                PixelCopy.request(s, bmp, { r -> ok = r == PixelCopy.SUCCESS; fim.countDown() }, principal)
            } catch (_: Throwable) { fim.countDown() }
        }
        // Esgotado o prazo, a copia ainda pode estar na fila (no Android 14+ ela roda depois no
        // RenderThread e le este bitmap): nao reciclar, o coletor solta quando ninguem usar
        if (!fim.await(800, TimeUnit.MILLISECONDS)) return null
        if (!ok) { bmp.recycle(); return null }
        return bmp
    }

    private fun linha(): String {
        val porTipo = cenas.groupingBy { it.kind.id }.eachCount()
        val quase = synchronized(trava) { RegrasCena.quaseBeijos(frames, cenas) }
        fun hora(ms: Long) = "%d:%02d".format(java.util.Locale.US, ms / 60_000, ms / 1000 % 60)
        return "$nFotos pictures" + (if (nFotos > 0) " (${msTotal / nFotos} ms each)" else "") +
            ", $nPretas black (not checked), brightened $nClareadas" +
            (if (nCorpo > 0) ", body check $nCorpo (cleared $nCorpoLimpou)" else "") +
            (if (nLembradas > 0) ", $nLembradas remembered from an earlier viewing" else "") +
            "; scenes: ${porTipo["kissing"] ?: 0} kissing, ${porTipo["nudity"] ?: 0} nudity, ${porTipo["sex"] ?: 0} sex" +
            (if (quase.isEmpty()) "" else "; ${quase.size} kiss(es) with too few pictures, last: " +
                quase.takeLast(4).joinToString { "${hora(it.posMs)} (%.2f, ${it.fotos})".format(java.util.Locale.US, it.pico) }) +
            "; brightness ${luz.nivel}" + (if (luz.preto != Ajudantes.PRETO) " (a dark copy: black under ${luz.preto})" else "") +
            (if (semFrente.isEmpty()) "" else "; from the screen: ${semFrente.take(110)}")
    }

    // --- Notas guardadas por copia ---

    private fun pastaLembradas(c: Context) = File(ModelosIa.pasta(c), "lembradas").apply { mkdirs() }

    private fun arquivoDe(c: Context, k: String): File {
        val h = MessageDigest.getInstance("SHA-256").digest(k.toByteArray()).joinToString("") { "%02x".format(it) }.take(24)
        return File(pastaLembradas(c), "$h.txt")
    }

    private fun carregar(c: Context) {
        val k = chave.takeIf { it.isNotEmpty() } ?: return
        val f = arquivoDe(c, k)
        if (!f.isFile) return
        val lidas = runCatching { Lembradas.ler(versaoNotas(), f.readText()) }.getOrDefault(emptyList())
        synchronized(trava) {
            for (x in lidas) if (frames.none { it.positionMs == x.positionMs }) frames += x
            cenas = RegrasCena.scenes(frames)
        }
        nLembradas = lidas.size
    }

    /** Com a trava. Grava as imagens perto de alguma coisa; mantem os 200 filmes mais novos. */
    private fun salvar() {
        val c = ctx ?: return
        val k = chave.takeIf { it.isNotEmpty() } ?: return
        val perto = Lembradas.perto(frames)
        if (perto.isEmpty()) return
        runCatching {
            val f = arquivoDe(c, k)
            val tmp = File(f.parentFile, f.name + ".tmp")
            tmp.writeText(Lembradas.escrever(versaoNotas(), perto))
            tmp.renameTo(f)
            val todos = pastaLembradas(c).listFiles { x -> x.name.endsWith(".txt") }?.sortedByDescending { it.lastModified() } ?: emptyList()
            todos.drop(GUARDADAS_MAX).forEach { it.delete() }
        }
    }
}

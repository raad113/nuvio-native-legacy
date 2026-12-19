package space.nuvio.nativelegacy.ai

import android.content.Context
import android.graphics.Bitmap
import android.graphics.ImageFormat
import android.media.Image
import android.media.ImageReader
import android.os.Handler
import android.os.HandlerThread
import androidx.annotation.OptIn
import androidx.media3.common.C
import androidx.media3.common.MediaItem
import androidx.media3.common.MimeTypes
import androidx.media3.common.PlaybackException
import androidx.media3.common.Player
import androidx.media3.common.util.UnstableApi
import androidx.media3.exoplayer.DefaultLoadControl
import androidx.media3.exoplayer.DefaultRenderersFactory
import androidx.media3.exoplayer.ExoPlayer
import androidx.media3.exoplayer.SeekParameters
import androidx.media3.exoplayer.mediacodec.MediaCodecSelector
import androidx.media3.exoplayer.source.ProgressiveMediaSource
import androidx.media3.extractor.DefaultExtractorsFactory
import space.nuvio.nativelegacy.NvPlayer
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit

/**
 * NUVIO CLEAN LEGACY: le imagens do filme que esta tocando no cache em disco do player, a frente da
 * tela, para a IA (plano docs/superpowers/plans/2026-12-19-ai-look-ahead.md). Porte do
 * CleanStreamCacheFrameReader do Nuvio Clean, so o caminho por software.
 *
 * Um ExoPlayer pequeno e parado, num fio proprio, abre o filme pela fonte SO DE LEITURA do cache
 * (NvPlayer.FonteIa: sem upstream, sem gravacao): nunca vai a rede, so le o que o player do filme ja
 * baixou. So decodificadores por software (o decodificador da TV fica com o filme); audio e legenda
 * desligados. Cada imagem e uma busca a imagem-chave seguinte, cujo primeiro quadro cai num
 * ImageReader (YUV) e vira um bitmap pequeno. Um trecho fora do cache da erro no player: [quadro]
 * responde [Resultado.NaoGuardado] e o leitor se recupera.
 *
 * As chamadas bloqueiam o fio que chama (o da IA) e esperam o fio do leitor, que fica livre.
 */
@OptIn(UnstableApi::class)
class LeitorCache(private val context: Context, private val fonte: NvPlayer.FonteIa) {
    sealed class Resultado {
        class Quadro(val posMs: Long, val bmp: Bitmap) : Resultado()
        /** Este trecho ainda nao esta no cache. */
        object NaoGuardado : Resultado()
        /** A mesma imagem da leitura anterior: nada se sabe deste momento (nao conta como limpa). */
        object Repetido : Resultado()
        class Falhou(val motivo: String) : Resultado()
    }

    private val fio = HandlerThread("nv-ia-leitor").apply { start() }
    private val handler = Handler(fio.looper)
    private var player: ExoPlayer? = null
    private var reader: ImageReader? = null
    private var tamanho: Pair<Int, Int>? = null
    @Volatile private var erro: PlaybackException? = null
    @Volatile private var aviso: CountDownLatch? = null      // uma imagem chegou (ou erro)
    @Volatile private var pronto: CountDownLatch? = null     // o filme abriu (ou erro)
    private var assinatura: IntArray? = null
    /** Imagens de 10 bits (HDR) que o decodificador so entrega como P010 (Android 13+). */
    @Volatile private var useP010 = false
    /** Por que este leitor nunca vai dar imagens (formato que o Android nao entrega): a IA volta a tela. */
    @Volatile var inutil: String? = null
        private set

    /** Por que o leitor falhou por ultimo (para o registro; sem o link). */
    @Volatile var motivo: String? = null
        private set
    @Volatile var decoder: String? = null
        private set

    companion object {
        /** A bandeira de seguranca do decodificador do leitor (como a dos modelos). */
        internal val guarda = Guarda("leitor")
    }

    /** Roda [bloco] no fio do leitor e espera o resultado (no maximo [prazoMs]). */
    private fun <T> noFio(prazoMs: Long, bloco: () -> T): T? {
        var r: T? = null
        val fim = CountDownLatch(1)
        handler.post { try { r = bloco() } catch (t: Throwable) { motivo = "${t.javaClass.simpleName}: ${t.message?.take(100)}" } finally { fim.countDown() } }
        return if (fim.await(prazoMs, TimeUnit.MILLISECONDS)) r else null
    }

    /** Abre o filme no cache a partir de [posMs] (onde o player baixou); false (com [motivo]) quando nao da. */
    fun abrir(posMs: Long): Boolean = guarda.rodar(context) { abrirInterno(posMs) }

    private fun abrirInterno(posMs: Long): Boolean {
        erro = null
        val abriu = CountDownLatch(1)
        pronto = abriu
        val montou = noFio(5_000L) {
            // Uma tentativa anterior: solta o player e o leitor de imagens dela (revisao: vazavam)
            runCatching { player?.release() }; player = null
            runCatching { reader?.close() }; reader = null
            val seletor = MediaCodecSelector { mime, seguro, tunel ->
                // Dolby Vision: o player usa o decodificador HEVC/AVC da camada base
                if (mime == MimeTypes.VIDEO_DOLBY_VISION) emptyList()
                else MediaCodecSelector.DEFAULT.getDecoderInfos(mime, seguro, tunel).filter { it.softwareOnly }
            }
            val renderers = DefaultRenderersFactory(context).setMediaCodecSelector(seletor)
            // Buffer pequeno: o leitor so precisa da imagem para onde busca
            val carga = DefaultLoadControl.Builder().setBufferDurationsMs(1_000, 2_000, 250, 500).build()
            val p = ExoPlayer.Builder(context, renderers)
                .setLooper(fio.looper)
                .setLoadControl(carga)
                .setMediaSourceFactory(ProgressiveMediaSource.Factory(fonte.fabrica, DefaultExtractorsFactory()))
                .build()
            player = p
            p.volume = 0f
            p.playWhenReady = false
            p.trackSelectionParameters = p.trackSelectionParameters.buildUpon()
                .setTrackTypeDisabled(C.TRACK_TYPE_AUDIO, true)
                .setTrackTypeDisabled(C.TRACK_TYPE_TEXT, true)
                .build()
            p.addAnalyticsListener(object : androidx.media3.exoplayer.analytics.AnalyticsListener {
                override fun onVideoDecoderInitialized(
                    eventTime: androidx.media3.exoplayer.analytics.AnalyticsListener.EventTime,
                    decoderName: String, initializedTimestampMs: Long, initializationDurationMs: Long,
                ) { decoder = decoderName }
            })
            p.addListener(object : Player.Listener {
                override fun onPlaybackStateChanged(state: Int) { if (state == Player.STATE_READY) pronto?.countDown() }
                override fun onPlayerError(error: PlaybackException) { erro = error; pronto?.countDown(); aviso?.countDown() }
            })
            p.setMediaItem(MediaItem.Builder().setUri(fonte.url).build(), posMs.coerceAtLeast(0L))
            p.prepare()
            true
        } ?: false
        if (!montou) { motivo = motivo ?: "the reader couldn't be set up"; return false }
        if (!abriu.await(12_000L, TimeUnit.MILLISECONDS)) { motivo = "the film didn't open from the cache in 12 s"; return false }
        erro?.let { motivo = descrever(it); return false }
        return noFio(3_000L) {
            val f = player?.videoFormat
            if (f == null || f.width <= 0 || f.height <= 0) { motivo = "no video track"; false }
            else { fazerReader(f.width, f.height); true }
        } ?: false
    }

    private fun fazerReader(w: Int, h: Int) {
        reader?.close()
        val formato = if (useP010 && android.os.Build.VERSION.SDK_INT >= 33) ImageFormat.YCBCR_P010 else ImageFormat.YUV_420_888
        val r = ImageReader.newInstance(w, h, formato, 2)
        r.setOnImageAvailableListener({ aviso?.countDown() }, handler)
        reader = r
        tamanho = w to h
        player?.setVideoSurface(r.surface)
    }

    /** A imagem-chave em [posMs] ou logo depois, com [altura] px de altura. Nunca le o que nao esta no cache. */
    fun quadro(posMs: Long, altura: Int = 224): Resultado {
        val r = guarda.rodar(context) { lerQuadro(posMs, altura) }
        if (r is Resultado.Quadro) guarda.deuCerto(context)
        return r
    }

    private fun lerQuadro(posMs: Long, altura: Int): Resultado {
        var espera = CountDownLatch(1)
        aviso = espera
        val pediu = noFio(2_000L) {
            val p = player ?: return@noFio false
            if (erro != null) { erro = null; p.prepare() }   // depois de um trecho fora do cache
            drenar()
            p.setSeekParameters(SeekParameters.NEXT_SYNC)
            p.seekTo(posMs)
            true
        } ?: false
        if (!pediu) return Resultado.Falhou(motivo ?: "not open")
        // Ate 8 s pela imagem (ou o erro). O aviso novo e posto ANTES de olhar, para uma imagem que chega
        // entre o olhar e o esperar nao se perder (revisao)
        val prazo = System.currentTimeMillis() + 8_000L
        while (true) {
            val r = noFio(3_000L) { pegar()?.let { img -> converter(img, altura) } }
            if (r != null) return r
            erro?.let { e -> return if (faltaNoCache(e)) Resultado.NaoGuardado else Resultado.Falhou(descrever(e)) }
            inutil?.let { return Resultado.Falhou(it) }
            val resta = prazo - System.currentTimeMillis()
            if (resta <= 0 || !espera.await(resta, TimeUnit.MILLISECONDS)) {
                return Resultado.Falhou("no picture within 8 s")
            }
            espera = CountDownLatch(1)
            aviso = espera
        }
    }

    /** No fio do leitor: a imagem em bitmap, ou Repetido quando e igual a anterior. */
    private fun converter(img: Image, altura: Int): Resultado = try {
        val bmp = yuvParaBitmap(img, altura)
        val a = assinatura(bmp)
        val igual = assinatura?.contentEquals(a) == true
        assinatura = a
        if (igual) { bmp.recycle(); Resultado.Repetido } else Resultado.Quadro(player?.currentPosition ?: 0L, bmp)
    } catch (e: Exception) {
        Resultado.Falhou("picture: ${e.javaClass.simpleName}: ${e.message?.take(100)}")
    } finally {
        img.close()
    }

    private fun assinatura(b: Bitmap): IntArray {
        val passo = 8
        val out = IntArray(((b.width + passo - 1) / passo) * ((b.height + passo - 1) / passo))
        var i = 0; var y = 0
        while (y < b.height) { var x = 0; while (x < b.width) { out[i++] = b.getPixel(x, y); x += passo }; y += passo }
        return out
    }

    /** A imagem mais nova; um tamanho diferente (linhas alinhadas a 16) refaz o leitor no tamanho que o Android diz. */
    private fun pegar(): Image? {
        val r = reader ?: return null
        return try {
            r.acquireLatestImage()
        } catch (e: RuntimeException) {
            val m = Regex("(\\d+)x(\\d+)").find(e.message.orEmpty())
            val w = m?.groupValues?.get(1)?.toIntOrNull(); val h = m?.groupValues?.get(2)?.toIntOrNull()
            if (w != null && h != null && (w to h) != tamanho) fazerReader(w, h)
            else if (!useP010 && android.os.Build.VERSION.SDK_INT >= 33) {
                // Formato errado: imagem de 10 bits (HDR) que nao vem em 8 bits; refaz o leitor em P010
                useP010 = true
                tamanho?.let { (tw, th) -> fazerReader(tw, th) }
            } else inutil = "the picture format can't be read (${e.javaClass.simpleName})"
            null
        }
    }

    private fun drenar() {
        while (true) { val i = runCatching { reader?.acquireLatestImage() }.getOrNull() ?: return; i.close() }
    }

    /** YUV 4:2:0 para um bitmap RGB pequeno, lendo so os pixels necessarios (BT.709, faixa limitada). */
    private fun yuvParaBitmap(img: Image, altura: Int): Bitmap {
        val crop = img.cropRect
        val sw = crop.width(); val sh = crop.height()
        val oh = altura.coerceAtMost(sh)
        val ow = (sw.toLong() * oh / sh).toInt().coerceAtLeast(1)
        val y = img.planes[0]; val u = img.planes[1]; val v = img.planes[2]
        val yb = y.buffer; val ub = u.buffer; val vb = v.buffer
        val hi = if (useP010 || y.pixelStride == 2) 1 else 0   // 10 bits em 2 bytes: o byte alto e o valor de 8 bits
        val px = IntArray(ow * oh)
        for (oy in 0 until oh) {
            val sy = crop.top + (oy.toLong() * sh / oh).toInt(); val cy = sy / 2
            for (ox in 0 until ow) {
                val sx = crop.left + (ox.toLong() * sw / ow).toInt(); val cx = sx / 2
                val yy = (yb.get(sy * y.rowStride + sx * y.pixelStride + hi).toInt() and 0xFF) - 16
                val uu = (ub.get(cy * u.rowStride + cx * u.pixelStride + hi).toInt() and 0xFF) - 128
                val vv = (vb.get(cy * v.rowStride + cx * v.pixelStride + hi).toInt() and 0xFF) - 128
                val c = 1.164f * yy
                val r = (c + 1.793f * vv).toInt().coerceIn(0, 255)
                val g = (c - 0.213f * uu - 0.533f * vv).toInt().coerceIn(0, 255)
                val b = (c + 2.112f * uu).toInt().coerceIn(0, 255)
                px[oy * ow + ox] = (0xFF shl 24) or (r shl 16) or (g shl 8) or b
            }
        }
        return Bitmap.createBitmap(px, ow, oh, Bitmap.Config.ARGB_8888)
    }

    /** Uma leitura que o cache nao respondeu (a fonte so de leitura nao tem nada atras). */
    private fun faltaNoCache(e: PlaybackException): Boolean {
        if (e.errorCode == PlaybackException.ERROR_CODE_IO_UNSPECIFIED ||
            e.errorCode == PlaybackException.ERROR_CODE_IO_NETWORK_CONNECTION_FAILED) return true
        var c: Throwable? = e.cause
        while (c != null) { if (c is java.io.IOException) return true; c = c.cause }
        return false
    }

    private fun descrever(e: PlaybackException): String = "${e.errorCodeName}: ${(e.cause?.message ?: e.message)?.take(100)}"

    /** Solta tudo (sem esperar): o player, o leitor de imagens e o fio. */
    fun soltar() {
        aviso?.countDown(); pronto?.countDown()
        handler.post {
            runCatching { player?.release() }; player = null
            runCatching { reader?.close() }; reader = null
            fio.quitSafely()
        }
    }
}

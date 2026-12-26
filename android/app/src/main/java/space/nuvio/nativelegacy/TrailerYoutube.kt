package space.nuvio.nativelegacy

import android.annotation.SuppressLint
import android.graphics.Bitmap
import android.graphics.Color
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.view.Gravity
import android.view.KeyEvent
import android.view.View
import android.view.ViewGroup
import android.webkit.JavascriptInterface
import android.webkit.RenderProcessGoneDetail
import android.webkit.WebChromeClient
import android.webkit.WebResourceRequest
import android.webkit.WebView
import android.webkit.WebViewClient
import android.widget.FrameLayout
import android.widget.ProgressBar

// NUVIO CLEAN LEGACY (24/12/2026, the owner: "some movies trailers go to YouTube"): a trailer that only YouTube has
// plays INSIDE the app, in YouTube's own embedded player (IFrame API), in a view over the app. The view never takes
// the focus: NuvioActivity.dispatchKeyEvent hands it the remote (OK pauses, left/right 10 s, Back closes).
// A video whose owner doesn't allow embedding, or that doesn't start (9 s, twice), gives way to the title's next one
// (in the same page: loading the page again cost 3 s each time); with none left, `falhou` opens the YouTube app as before.
// Error 150 has two meanings: the owner doesn't allow it, or YouTube doesn't accept THIS APP (codes 152, 153). On 26/12/2026
// every trailer was refused (HBO, Netflix), though Netflix's had played on the 24th. So a refused video is tried once more
// the other way YouTube documents for apps: its player page opened directly, the app named in the Referer (`direto`).
// That page also shows the real reason, which goes to the log. If the app itself is refused, the YouTube app opens at once
// until the next start. Everything here runs on the UI thread.
// The web view and YouTube's script are made ready HIDDEN when the remote rests on a trailer (starting them takes the
// TV a second or more, which the owner saw as lag after OK). The PLAYER is only made once visible.
// The page ASKS for the video when it loads (Ponte.video), and comecar() is for a page already there: in 3.1.11 and
// 3.1.12 an OK given before the page had loaded was lost with the empty page, and nothing played for 9-12 s. While shown, the app under it does not
// draw (`cobriu`, android_trailer_yt_cobre in main.c): both at once fought for the processor.
@SuppressLint("SetJavaScriptEnabled")
class TrailerYoutube(
    private val act: NuvioActivity,
    private val pai: ViewGroup,
    private var ids: List<String>,
    private val cobriu: (Int, Int) -> Unit,   // 1 shown, 2 playing, 0 closed, 3 again, 10+N: N videos refused, 100+N error, 300+N too slow in state N-3; ms since OK
    private val fechou: () -> Unit,
    private val falhou: (String) -> Unit,     // the video for the YouTube app
    private val registro: (String) -> Unit    // to nuvio.log (Log.i never reaches the sent log)
) {
    private val mao = Handler(Looper.getMainLooper())
    private val caixa = FrameLayout(act)
    private val web = WebView(act)
    private val espera = ProgressBar(act)
    private var qual = 0
    private var tocou = false
    private var denovo = false      // this video was already loaded a second time
    @Volatile private var alvo = "" // the video to play now, with its place in the list ("0 id"); "" while only prepared
    private var estadoYt = -2       // the player's last state: -2 no player yet, -1 made, 3 loading, 5 ready
    private var direto = false      // YouTube's player page itself, not our page around it
    private var diretoTentado = false
    @Volatile private var embedVisto = false
    private var fim = false
    private var visivel = false
    private var pedidoEm = 0L
    private val desde get() = if (pedidoEm == 0L) 0 else (SystemClock.elapsedRealtime() - pedidoEm).toInt()
    private val prazo = Runnable {
        cobriu(303 + estadoYt, desde)
        if (direto) web.evaluateJavascript("(document.body?document.body.innerText:'').slice(0,200)") { t ->
            if (!fim && !tocou) { registro("player page, nothing after 8 s; it says $t"); recusadoDireto("") }
        }
        else if (denovo) proximo() else { denovo = true; cobriu(3, desde); carregar() }
    }

    init {
        PodeEmbutir.abrir(act)
        caixa.setBackgroundColor(Color.BLACK)
        caixa.isClickable = true          // touch screens: nothing under it is pressed
        caixa.visibility = View.INVISIBLE
        web.setBackgroundColor(Color.BLACK)
        web.isFocusable = false
        web.isFocusableInTouchMode = false
        web.settings.javaScriptEnabled = true
        web.settings.mediaPlaybackRequiresUserGesture = false
        web.settings.allowFileAccess = false
        web.settings.allowContentAccess = false
        web.addJavascriptInterface(Ponte(), "nuvio")
        web.webChromeClient = object : WebChromeClient() {
            // Without it Android draws a grey play picture until the first frame
            override fun getDefaultVideoPoster(): Bitmap = Bitmap.createBitmap(1, 1, Bitmap.Config.ARGB_8888)
        }
        web.webViewClient = object : WebViewClient() {
            // The page never leaves the player (YouTube's logo and links would open the site here)
            override fun shouldOverrideUrlLoading(v: WebView, r: WebResourceRequest) = r.isForMainFrame
            override fun onPageFinished(v: WebView, url: String?) { if (direto && !fim) js(roteiroDireto()) }
            override fun shouldInterceptRequest(v: WebView, r: WebResourceRequest): android.webkit.WebResourceResponse? {
                if (!embedVisto && r.url.path?.startsWith("/embed/") == true) {
                    embedVisto = true
                    val de = r.requestHeaders["Referer"] ?: r.requestHeaders["referer"] ?: "none"
                    mao.post { registro("player asked for with referer $de") }
                }
                return null
            }
            override fun onRenderProcessGone(v: WebView, d: RenderProcessGoneDetail): Boolean {
                desistir("web view process gone")
                return true
            }
        }
        val cheia = ViewGroup.LayoutParams.MATCH_PARENT
        caixa.addView(web, FrameLayout.LayoutParams(cheia, cheia))
        val d = act.resources.displayMetrics.density
        caixa.addView(espera, FrameLayout.LayoutParams((48 * d).toInt(), (48 * d).toInt(), Gravity.CENTER))
        pai.addView(caixa, ViewGroup.LayoutParams(cheia, cheia))
        carregar()
        PodeEmbutir.verificar(ids)
        if (!PodeEmbutir.contado) {
            PodeEmbutir.contado = true
            val v = if (android.os.Build.VERSION.SDK_INT >= 26) WebView.getCurrentWebViewPackage()?.versionName else null
            registro("web view ${v ?: "?"}")
        }
    }

    // What YouTube says beforehand is only believed after the player itself has refused one of the title's videos:
    // a wrong answer must never send a trailer that plays here to the YouTube app.
    private var recusas = 0
    private fun pular(id: String) = PodeEmbutir.recusado(id) || (recusas > 0 && PodeEmbutir.duvidoso(id)) ||
        (recusas > 1 && PodeEmbutir.mesmoDono(id, ids))

    // OK on the trailer. `lista`: the chosen video first, then the title's others.
    fun mostrar(lista: List<String>, quando: Long) {
        if (fim || visivel) return
        pedidoEm = quando
        ids = lista
        qual = if (PodeEmbutir.appRecusado) -1 else ids.indexOfFirst { !pular(it) }
        val recusados = ids.count { PodeEmbutir.recusado(it) }
        if (recusados > 0) cobriu(10 + recusados, desde)
        if (qual < 0) { fechar(); falhou(ids[0]); return }
        visivel = true
        caixa.visibility = View.VISIBLE
        caixa.keepScreenOn = true
        cobriu(1, desde)
        PodeEmbutir.verificar(ids)
        if (PodeEmbutir.diretoFunciona) abrirDireto() else pedir()
    }

    // The page makes a player for this video. A page still loading reads `alvo` itself.
    private fun pedir() {
        tocou = false
        estadoYt = -2
        espera.visibility = View.VISIBLE
        contarPrazo()
        alvo = "$qual ${ids[qual]}"
        js("window.comecar && comecar('$alvo')")
    }

    private fun contarPrazo() {
        mao.removeCallbacks(prazo)
        if (visivel) mao.postDelayed(prazo, if (direto) 8_000 else 9_000)
    }

    // YouTube's player page, opened directly with the app's own address as the Referer (YouTube's instructions for web views)
    private fun abrirDireto() {
        direto = true
        diretoTentado = true
        embedVisto = false
        tocou = false
        estadoYt = -2
        espera.visibility = View.VISIBLE
        contarPrazo()
        alvo = "$qual ${ids[qual]}"
        val casa = "https://" + act.packageName.lowercase()
        web.loadUrl("https://www.youtube.com/embed/${ids[qual]}?autoplay=1&controls=1&rel=0&fs=0&playsinline=1&disablekb=1" +
            "&origin=" + android.net.Uri.encode(casa) + "&widget_referrer=" + android.net.Uri.encode(casa), mapOf("Referer" to "$casa/"))
    }

    private fun recusadoDireto(texto: String) {
        if (fim || !direto) return
        PodeEmbutir.recusar(ids[qual])
        if (Regex("\\b15[23]\\b").containsMatchIn(texto)) {
            PodeEmbutir.appRecusado = true
            desistir("YouTube doesn't accept this app")
        } else proximo()
    }

    private fun carregar() {
        direto = false
        tocou = false
        estadoYt = -2
        espera.visibility = View.VISIBLE
        contarPrazo()
        // YouTube asks an app to name itself by its package as the page's address (else error 153)
        alvo = if (visivel) "$qual ${ids[qual]}" else ""
        val casa = "https://" + act.packageName.lowercase()
        web.loadDataWithBaseURL("$casa/", pagina(casa), "text/html", "utf-8", null)
    }

    private fun proximo(paginaMorta: Boolean = false) {
        if (fim) return
        if (!visivel) { fechar(); return }   // only prepared: OK tries again from the start
        denovo = false
        val prox = (qual + 1 until ids.size).firstOrNull { !pular(ids[it]) }
        if (prox == null || desde > (if (PodeEmbutir.tocouAlgum) 14_000 else 6_000)) { desistir("no video left"); return }
        val lenta = estadoYt == -2 && desde > 9_000   // no player was ever made here: a new page
        qual = prox
        if (PodeEmbutir.diretoFunciona) abrirDireto() else if (paginaMorta || lenta || direto) carregar() else pedir()
    }

    private fun desistir(porque: String) {
        if (fim) return
        registro("gave up ($porque)")
        val pedido = visivel
        fechar()
        if (pedido) falhou(ids[0])
    }

    fun fechar() {
        if (fim) return
        fim = true
        mao.removeCallbacks(prazo)
        pai.removeView(caixa)
        caixa.removeAllViews()
        web.removeJavascriptInterface("nuvio")
        web.destroy()
        if (visivel) cobriu(0, desde)
        fechou()
    }

    private fun js(s: String) { if (!fim) web.evaluateJavascript(s, null) }

    // A key pressed while the trailer is up. The volume and the other system keys pass (false).
    fun tecla(ev: KeyEvent): Boolean {
        when (ev.keyCode) {
            KeyEvent.KEYCODE_BACK, KeyEvent.KEYCODE_ESCAPE, KeyEvent.KEYCODE_MEDIA_STOP ->
                if (ev.repeatCount == 0) fechar()
            KeyEvent.KEYCODE_DPAD_CENTER, KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_NUMPAD_ENTER,
            KeyEvent.KEYCODE_SPACE, KeyEvent.KEYCODE_MEDIA_PLAY_PAUSE ->
                if (ev.repeatCount == 0) js("alternar()")
            KeyEvent.KEYCODE_MEDIA_PLAY -> js("tocar()")
            KeyEvent.KEYCODE_MEDIA_PAUSE -> js("parar()")
            KeyEvent.KEYCODE_DPAD_LEFT, KeyEvent.KEYCODE_MEDIA_REWIND -> js("andar(-10)")
            KeyEvent.KEYCODE_DPAD_RIGHT, KeyEvent.KEYCODE_MEDIA_FAST_FORWARD -> js("andar(10)")
            KeyEvent.KEYCODE_VOLUME_UP, KeyEvent.KEYCODE_VOLUME_DOWN, KeyEvent.KEYCODE_VOLUME_MUTE -> return false
        }
        return true
    }

    // Called from the page, on a web view thread. The frames inside it see it too: it only takes numbers and names the video.
    private inner class Ponte {
        @JavascriptInterface fun video(): String = alvo
        @JavascriptInterface fun estado(video: Int, s: Int) { mao.post {
            if (!fim && video == qual) estadoYt = s
            if (!fim && video == qual) when (s) {
                1 -> {
                    mao.removeCallbacks(prazo)
                    espera.visibility = View.GONE
                    if (!tocou && visivel) {
                        cobriu(2, desde)
                        PodeEmbutir.tocouAlgum = true
                        if (direto && !PodeEmbutir.diretoFunciona) { PodeEmbutir.diretoFunciona = true; registro("the player page itself works") }
                    }
                    tocou = true
                }
                0 -> if (tocou) fechar()
            }
        } }
        @JavascriptInterface fun detalhe(t: String) { val curto = t.take(300).replace('\n', ' '); mao.post { if (!fim) registro("details: $curto") } }
        @JavascriptInterface fun recusa(video: Int, t: String) { val curto = t.take(200).replace('\n', ' '); mao.post {
            if (!fim && direto && video == qual && !tocou) { registro("player page refused ${ids[video]}: $curto"); recusadoDireto(curto) }
        } }
        @JavascriptInterface fun erro(video: Int, c: Int) { mao.post { if (!fim && !direto && video == qual) {
            if (visivel) cobriu(100 + maxOf(c, 0), desde)   // 101 and 150: embedding not allowed; 100: gone or no script
            if (c == 100 || c == 101 || c == 150) {
                recusas++
                registro("refused ${ids[video]}; asked beforehand: ${PodeEmbutir.resumo(ids)}")
                if (c != 100 && visivel && !diretoTentado) { abrirDireto(); return@post }
                PodeEmbutir.recusar(ids[video])
            }
            proximo(c < 0)
        } } }
    }

    // The same remote functions as pagina(), on YouTube's own page, and what the player shows when it refuses.
    private fun roteiroDireto() = """(function () {
  if (window.nvDireto) return; window.nvDireto = 1;
  var ult = -9, dito = false;
  function v() { return document.querySelector('video'); }
  window.tocar = function () { var e = v(); if (e) e.play(); };
  window.parar = function () { var e = v(); if (e) e.pause(); };
  window.alternar = function () { var e = v(); if (e) { if (e.paused) e.play(); else e.pause(); } };
  window.andar = function (s) { var e = v(); if (e) e.currentTime = Math.max(0, e.currentTime + s); };
  setInterval(function () {
    var x = document.querySelector('.ytp-error'), t = x ? (x.innerText || '') : '';
    if (!t) { var m = /.{0,80}error[^0-9]{0,20}15[0-9]\b.{0,20}/i.exec(document.body ? document.body.innerText : ''); if (m) t = m[0]; }
    if (t && !dito) { dito = true; nuvio.recusa($qual, t); return; }
    var e = v(); if (!e) return;
    var s = e.ended ? 0 : e.paused ? 2 : e.currentTime > 0 ? 1 : 3;
    if (s != ult) { ult = s; nuvio.estado($qual, s); }
  }, 300);
})()"""

    private fun pagina(casa: String) = """<!DOCTYPE html><html><head>
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="referrer" content="strict-origin-when-cross-origin">
<style>html,body,#p{margin:0;width:100%;height:100%;background:#000;overflow:hidden;border:0}</style></head><body>
<div id="p"></div><script>
var p, pronto = false, api = false, alvo = nuvio.video();
function criar() {
  if (p || !api || !alvo) return;
  var n = +alvo.split(' ')[0];
  p = new YT.Player('p', { width: '100%', height: '100%', videoId: alvo.split(' ')[1],
    playerVars: { autoplay: 1, controls: 1, rel: 0, fs: 0, playsinline: 1, disablekb: 1, origin: '$casa', widget_referrer: '$casa' },
    events: { onReady: function () { pronto = true; p.playVideo(); },
              onStateChange: function (e) { nuvio.estado(n, e.data); },
              onError: function (e) { try { nuvio.detalhe(String(p.getDebugText())); } catch (x) {} nuvio.erro(n, e.data); } } });
}
function comecar(v) {
  if (p && v == alvo) return;
  alvo = v; pronto = false;
  if (p) { try { p.destroy(); } catch (e) {} p = null; }
  if (!document.getElementById('p')) { var d = document.createElement('div'); d.id = 'p'; document.body.insertBefore(d, document.body.firstChild); }
  criar();
}
function onYouTubeIframeAPIReady() { api = true; criar(); }
function tocar() { if (pronto) p.playVideo(); }
function parar() { if (pronto) p.pauseVideo(); }
function alternar() { if (pronto) { if (p.getPlayerState() == 1) p.pauseVideo(); else p.playVideo(); } }
function andar(s) { if (pronto) p.seekTo(Math.max(0, p.getCurrentTime() + s), true); }
var s = document.createElement('script');
s.src = 'https://www.youtube.com/iframe_api';
s.onerror = function () { nuvio.erro(alvo ? +alvo.split(' ')[0] : 0, -1); };
document.body.appendChild(s);
</script></body></html>"""
}

// Which YouTube videos may play inside other apps. Refusals are kept until the app closes (not longer: YouTube refusing
// the app itself looks the same, and may pass). Beforehand, the page of YouTube's embedded player is read for its own "can this play here" (no key, only the
// video's id is sent) and oEmbed names the channel: YouTube's oEmbed answers 200 even for refused videos (Harry Potter).
object PodeEmbutir {
    @Volatile var appRecusado = false       // YouTube said 152 or 153: it doesn't accept this app, whatever the video
    @Volatile var diretoFunciona = false    // the player page opened directly plays here, our own page was refused
    @Volatile var tocouAlgum = false       // since the app opened; until one plays, a refused title isn't tried for long
    var contado = false
    private val certeza = java.util.Collections.synchronizedSet(HashSet<String>())   // refused by the player
    private val dito = java.util.concurrent.ConcurrentHashMap<String, String>()    // what the page said: OK, ERROR, UNPLAYABLE...; "" = nothing
    private val dono = java.util.concurrent.ConcurrentHashMap<String, String>()
    private val fila = java.util.concurrent.Executors.newFixedThreadPool(3) { r -> Thread(r, "nv-yt-pode").apply { isDaemon = true } }
    @Volatile private var casa = ""

    fun abrir(ctx: android.content.Context) {
        casa = "https://" + ctx.packageName.lowercase() + "/"
    }

    fun recusado(id: String) = certeza.contains(id)
    fun recusar(id: String) { certeza.add(id) }
    fun duvidoso(id: String) = dito[id].let { !it.isNullOrEmpty() && it != "OK" }
    fun mesmoDono(id: String, ids: List<String>) = dono[id].let { d -> d != null && ids.count { it != id && recusado(it) && dono[it] == d } > 1 }
    fun resumo(ids: List<String>) = ids.joinToString(", ") { "$it ${dito[it] ?: "?"}" }

    fun verificar(ids: List<String>) {
        for (id in ids) {
            if (recusado(id) || dito.putIfAbsent(id, "") != null) continue
            fila.execute {
                val pagina = ler("https://www.youtube.com/embed/$id", 1_500_000)
                if (pagina != null) dito[id] = estado(pagina) else dito.remove(id)
                ler("https://www.youtube.com/oembed?format=json&url=https%3A%2F%2Fwww.youtube.com%2Fwatch%3Fv%3D$id", 20_000)
                    ?.let { Regex("\"author_url\"\\s*:\\s*\"([^\"]+)\"").find(it) }?.let { dono[id] = it.groupValues[1] }
            }
        }
    }

    // The page holds the player's answer as JSON inside a string, so its quotes come escaped: \"status\":\"OK\"
    fun estado(pagina: String): String {
        if (Regex("playableInEmbed[^a-zA-Z0-9]{1,8}false").containsMatchIn(pagina)) return "NOT_EMBEDDABLE"
        return Regex("[pP]layabilityStatus[^a-zA-Z0-9]{1,12}status[^a-zA-Z0-9]{1,12}([A-Z_]{2,30})").find(pagina)?.groupValues?.get(1) ?: ""
    }

    private fun ler(url: String, maximo: Int): String? {
        var c: java.net.HttpURLConnection? = null
        return try {
            c = java.net.URL(url).openConnection() as java.net.HttpURLConnection
            c.connectTimeout = 4_000; c.readTimeout = 4_000
            c.setRequestProperty("Referer", casa)
            if (c.responseCode != 200) null
            else c.inputStream.use { e ->
                val saida = java.io.ByteArrayOutputStream()
                val b = ByteArray(16_384)
                while (saida.size() < maximo) { val n = e.read(b); if (n < 0) break; saida.write(b, 0, n) }
                saida.toString("UTF-8")
            }
        } catch (_: Exception) { null } finally { c?.disconnect() }
    }
}

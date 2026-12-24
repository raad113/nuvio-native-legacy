package space.nuvio.nativelegacy

import android.annotation.SuppressLint
import android.graphics.Bitmap
import android.graphics.Color
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.util.Log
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
// A video whose owner doesn't allow embedding, or that doesn't start (9 s, twice), gives way to the title's next one;
// with none left, `falhou` opens the YouTube app as before. Everything here runs on the UI thread.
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
    private val cobriu: (Int, Int) -> Unit,   // 1 shown, 2 playing, 0 closed, 3 again, 100+N error, 200+N too slow in state N-3; ms since OK
    private val fechou: () -> Unit,
    private val falhou: () -> Unit
) {
    private val mao = Handler(Looper.getMainLooper())
    private val caixa = FrameLayout(act)
    private val web = WebView(act)
    private val espera = ProgressBar(act)
    private var qual = 0
    private var tocou = false
    private var denovo = false      // this video was already loaded a second time
    @Volatile private var alvo = "" // the video to play now; "" while only prepared
    private var estadoYt = -2       // the player's last state: -2 no player yet, -1 made, 3 loading, 5 ready
    private var fim = false
    private var visivel = false
    private var pedidoEm = 0L
    private val desde get() = if (pedidoEm == 0L) 0 else (SystemClock.elapsedRealtime() - pedidoEm).toInt()
    private val prazo = Runnable {
        cobriu(203 + estadoYt, desde)
        if (denovo) proximo() else { denovo = true; cobriu(3, desde); carregar() }
    }

    init {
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
    }

    // OK on the trailer. `lista`: the chosen video first, then the title's others.
    fun mostrar(lista: List<String>, quando: Long) {
        if (fim || visivel) return
        pedidoEm = quando
        visivel = true
        caixa.visibility = View.VISIBLE
        caixa.keepScreenOn = true
        cobriu(1, desde)
        ids = lista; qual = 0
        contarPrazo()
        alvo = ids[0]                 // before the call: a page still loading reads it itself
        js("window.comecar && comecar('$alvo')")
    }

    private fun contarPrazo() {
        mao.removeCallbacks(prazo)
        if (visivel) mao.postDelayed(prazo, 9_000)
    }

    private fun carregar() {
        tocou = false
        estadoYt = -2
        espera.visibility = View.VISIBLE
        contarPrazo()
        // YouTube asks an app to name itself by its package as the page's address (else error 153)
        alvo = if (visivel) ids[qual] else ""
        val casa = "https://" + act.packageName.lowercase()
        web.loadDataWithBaseURL("$casa/", pagina(casa), "text/html", "utf-8", null)
    }

    private fun proximo() {
        if (fim) return
        if (!visivel) { fechar(); return }   // only prepared: OK tries again from the start
        denovo = false
        if (qual + 1 < ids.size) { qual++; carregar() } else desistir("no video left")
    }

    private fun desistir(porque: String) {
        if (fim) return
        Log.i("nuvio", "[trailer] youtube inside the app: gave up ($porque)")
        val pedido = visivel
        fechar()
        if (pedido) falhou()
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
                    if (!tocou && visivel) cobriu(2, desde)
                    tocou = true
                }
                0 -> if (tocou) fechar()
            }
        } }
        @JavascriptInterface fun erro(video: Int, c: Int) { mao.post { if (!fim && video == qual) {
            if (visivel) cobriu(100 + maxOf(c, 0), desde)   // 101 and 150: embedding not allowed; 100: gone or no script
            proximo()
        } } }
    }

    private fun pagina(casa: String) = """<!DOCTYPE html><html><head>
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="referrer" content="strict-origin-when-cross-origin">
<style>html,body,#p{margin:0;width:100%;height:100%;background:#000;overflow:hidden;border:0}</style></head><body>
<div id="p"></div><script>
var p, pronto = false, api = false, video = nuvio.video();
function criar() {
  if (p || !api || !video) return;
  p = new YT.Player('p', { width: '100%', height: '100%', videoId: video,
    playerVars: { autoplay: 1, controls: 1, rel: 0, fs: 0, playsinline: 1, disablekb: 1, origin: '$casa' },
    events: { onReady: function () { pronto = true; p.playVideo(); },
              onStateChange: function (e) { nuvio.estado($qual, e.data); },
              onError: function (e) { nuvio.erro($qual, e.data); } } });
}
function comecar(v) { video = v; criar(); }
function onYouTubeIframeAPIReady() { api = true; criar(); }
function tocar() { if (pronto) p.playVideo(); }
function parar() { if (pronto) p.pauseVideo(); }
function alternar() { if (pronto) { if (p.getPlayerState() == 1) p.pauseVideo(); else p.playVideo(); } }
function andar(s) { if (pronto) p.seekTo(Math.max(0, p.getCurrentTime() + s), true); }
var s = document.createElement('script');
s.src = 'https://www.youtube.com/iframe_api';
s.onerror = function () { nuvio.erro($qual, -1); };
document.body.appendChild(s);
</script></body></html>"""
}

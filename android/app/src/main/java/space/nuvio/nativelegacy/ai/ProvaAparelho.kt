package space.nuvio.nativelegacy.ai

import android.content.Context
import android.content.SharedPreferences
import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import android.util.Base64
import android.util.Log
import org.json.JSONArray
import org.json.JSONObject
import space.nuvio.nativelegacy.ai.regras.RegrasProva
import java.net.HttpURLConnection
import java.net.URL
import java.security.KeyPairGenerator
import java.security.KeyStore
import java.util.UUID

/**
 * NUVIO CLEAN LEGACY: prova ao servidor de pulos que este e o Nuvio Clean Legacy verdadeiro
 * (o dono, 18/12/2026: "Server trusts Legacy"). Portado do CleanStreamDeviceProof do Nuvio Clean.
 *
 * O chip seguro da TV faz uma chave com o desafio de uma vez do servidor e assina uma cadeia de
 * certificados dizendo qual app a fez (pacote com.nuviotvclean.legacy e o certificado de
 * assinatura). O servidor confere com as raizes do Google e devolve um passe (30 dias), que o C
 * manda em cada pedido ao servidor como X-CleanStream-Token, junto do id desta instalacao
 * (X-CleanStream-Device). TVs que nao conseguem provar continuam funcionando.
 *
 * O endereco do servidor vem do C (build) e nunca vai para o registro.
 */
object ProvaAparelho {
    private const val TAG = "NvProva"
    private const val PREFS = "nv_prova"
    private const val ALIAS = "nv_prova"
    private const val DIA_MS = 24 * 60 * 60 * 1000L
    private const val RENOVAR_MS = 7 * DIA_MS
    private const val PASSE_MS = 29 * DIA_MS

    @Volatile private var prefs: SharedPreferences? = null
    private val trava = Any()
    private val rodando = java.util.concurrent.atomic.AtomicBoolean(false)

    private fun p(c: Context): SharedPreferences =
        prefs ?: c.applicationContext.getSharedPreferences(PREFS, Context.MODE_PRIVATE).also { prefs = it }

    /** O id desta instalacao (gerado uma vez; o passe fica preso a ele). */
    fun aparelho(c: Context): String {
        val pr = p(c)
        pr.getString("id", null)?.takeIf { it.isNotEmpty() }?.let { return it }
        val novo = UUID.randomUUID().toString()
        pr.edit().putString("id", novo).apply()
        return novo
    }

    /** O passe, ou "" quando nao ha (ainda) ou venceu. */
    fun passe(c: Context): String {
        val pr = p(c)
        val t = pr.getString("passe", null).orEmpty()
        return if (t.isNotEmpty() && pr.getLong("vence", 0L) > System.currentTimeMillis()) t else ""
    }

    /** Pede um passe num fio proprio quando nao ha ou tem uma semana; nunca bloqueia. */
    fun garantirEmFundo(c: Context, base: String) {
        if (base.isBlank() || !rodando.compareAndSet(false, true)) return
        val ctx = c.applicationContext
        Thread({ try { runCatching { garantir(ctx, base) } } finally { rodando.set(false) } }, "nv-prova").apply {
            isDaemon = true; priority = Thread.MIN_PRIORITY
        }.start()
    }

    private fun garantir(c: Context, base0: String) = synchronized(trava) {
        val pr = p(c)
        val agora = System.currentTimeMillis()
        if (passe(c).isNotEmpty() && agora - pr.getLong("em", 0L) in 0 until RENOVAR_MS) return@synchronized
        val tentar = pr.getLong("tentar", 0L)
        if (passe(c).isEmpty() && tentar > agora && tentar - agora <= RegrasProva.DEPOIS_MS) return@synchronized
        val base = base0.trimEnd('/')
        val id = aparelho(c)
        var tipo: RegrasProva.Falha = RegrasProva.Falha.Rede
        val falha: String? = try {
            val (cod, txt) = http("GET", "$base/api/device/challenge", null, id)
            if (cod !in 200..299 || txt == null) {
                tipo = RegrasProva.Falha.Servidor(cod, null); "the server did not answer (HTTP $cod)"
            } else {
                val desafio = JSONObject(txt).getString("challenge")
                val cadeia = try {
                    cadeia(Base64.decode(desafio, Base64.URL_SAFE or Base64.NO_WRAP or Base64.NO_PADDING))
                } catch (e: Throwable) { tipo = RegrasProva.Falha.Aparelho; throw e }
                val corpo = JSONObject().put("challenge", desafio).put("chain", JSONArray(cadeia)).toString()
                val (c2, t2) = http("POST", "$base/api/device/register", corpo, id)
                val passe = t2?.let { runCatching { JSONObject(it).optString("token") }.getOrNull() }.orEmpty()
                if (c2 == 201 && passe.isNotEmpty()) {
                    pr.edit().putString("passe", passe).putLong("vence", agora + PASSE_MS).putLong("em", agora)
                        .remove("tentar").remove("motivo").apply()
                    Log.i(TAG, "[prova] proven")
                    null
                } else {
                    val motivo = t2?.let { runCatching { JSONObject(it).optString("error") }.getOrNull() }?.takeIf { it.isNotBlank() }
                    tipo = RegrasProva.Falha.Servidor(c2, motivo); motivo ?: "HTTP $c2"
                }
            }
        } catch (e: Throwable) {
            RegrasProva.motivo(e)   // nunca o host/IP do servidor
        }
        if (falha != null) {
            Log.w(TAG, "[prova] not proven: $falha")
            pr.edit().putLong("tentar", agora + RegrasProva.esperarMs(tipo)).putString("motivo", falha).apply()
        }
    }

    /** Para o registro: "proven" ou "not proven: <por que>". */
    fun estado(c: Context): String =
        if (passe(c).isNotEmpty()) "proven" else p(c).getString("motivo", null)?.let { "not proven: $it" } ?: "not checked yet"

    private fun cadeia(desafio: ByteArray): List<String> {
        val ks = KeyStore.getInstance("AndroidKeyStore").apply { load(null) }
        if (ks.containsAlias(ALIAS)) ks.deleteEntry(ALIAS)
        val g = KeyPairGenerator.getInstance(KeyProperties.KEY_ALGORITHM_EC, "AndroidKeyStore")
        g.initialize(
            KeyGenParameterSpec.Builder(ALIAS, KeyProperties.PURPOSE_SIGN)
                .setDigests(KeyProperties.DIGEST_SHA256)
                .setAttestationChallenge(desafio)
                .build()
        )
        g.generateKeyPair()
        val c = ks.getCertificateChain(ALIAS) ?: error("no certificate chain")
        return c.map { Base64.encodeToString(it.encoded, Base64.NO_WRAP) }
    }

    private fun http(metodo: String, url: String, json: String?, id: String): Pair<Int, String?> {
        val conn = URL(url).openConnection() as HttpURLConnection
        return try {
            conn.requestMethod = metodo
            conn.connectTimeout = 20_000
            conn.readTimeout = 20_000
            conn.setRequestProperty("Accept", "application/json")
            conn.setRequestProperty("User-Agent", "NuvioCleanLegacy")
            conn.setRequestProperty("X-CleanStream-Device", id)
            if (json != null) {
                conn.doOutput = true
                conn.setRequestProperty("Content-Type", "application/json")
                conn.outputStream.use { it.write(json.toByteArray(Charsets.UTF_8)) }
            }
            val cod = conn.responseCode
            val s = if (cod in 200..299) conn.inputStream else conn.errorStream
            cod to s?.bufferedReader()?.use { it.readText() }
        } finally {
            conn.disconnect()
        }
    }
}

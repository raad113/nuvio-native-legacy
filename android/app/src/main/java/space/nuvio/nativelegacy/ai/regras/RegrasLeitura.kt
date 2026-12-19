package space.nuvio.nativelegacy.ai.regras

/**
 * NUVIO CLEAN LEGACY: quando ler a proxima imagem do filme no cache do player, a frente da tela
 * (plano docs/superpowers/plans/2026-12-19-ai-look-ahead.md). Uma imagem-chave a cada 2 s de filme,
 * nunca alem do que o player ja baixou menos 5 s, no maximo 60 s a frente da tela. Testado por
 * tools/ai-test.
 */
object RegrasLeitura {
    const val PASSO_MS = 2_000L
    const val FRENTE_MS = 60_000L
    const val BORDA_MS = 5_000L
    const val FALHAS_MAX = 15
    const val LENTO_MS = 4_000L

    /** A proxima posicao a ler depois de [cursorMs], ou null para esperar (a frente demais, ou ainda nao baixado). */
    fun proximo(cursorMs: Long, telaMs: Long, bufferMs: Long): Long? {
        val prox = cursorMs + PASSO_MS
        if (prox > telaMs + FRENTE_MS) return null
        if (prox > bufferMs - BORDA_MS) return null
        return prox
    }

    /** Depois de uma busca (a tela pulou para longe da leitura), a leitura recomeca na tela. */
    fun recomecar(cursorMs: Long, telaMs: Long): Long =
        if (cursorMs < telaMs - PASSO_MS || cursorMs > telaMs + FRENTE_MS + 30_000L) telaMs else cursorMs

    /** Por que voltar para a tela, ou null para seguir lendo a frente. */
    fun desistir(falhasSeguidas: Int, mediaMs: Long, lidas: Int): String? = when {
        falhasSeguidas >= FALHAS_MAX -> "$falhasSeguidas pictures in a row not in the cache"
        lidas >= 5 && mediaMs > LENTO_MS -> "too slow ($mediaMs ms a picture)"
        else -> null
    }
}

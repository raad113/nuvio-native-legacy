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
    /** Margem ate o que o player baixou: cobre um pedaco de 5 MB do cache ainda sendo gravado (revisao). */
    const val BORDA_MS = 15_000L
    const val FALHAS_MAX = 15
    const val ERROS_MAX = 5
    const val INUTEIS_MAX = 10
    const val ATRAS_MAX = 5
    /** Mais que isto por imagem (decodificar + avaliar) nao fica a frente de uma imagem a cada 2 s. */
    const val LENTO_MS = 2_500L

    /**
     * As contagens da leitura: faltas no cache seguidas, erros de leitura seguidos, imagens inuteis
     * seguidas (verde/roxo, nao avaliadas), leituras seguidas atras da tela, e as imagens avaliadas
     * com o tempo total delas.
     */
    data class Contagem(
        val faltas: Int = 0, val erros: Int = 0, val inuteis: Int = 0, val atras: Int = 0,
        val lidas: Int = 0, val msTotal: Long = 0L,
    )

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

    /** Por que voltar para a tela, ou null para seguir lendo a frente. A velocidade e julgada uma vez, na 5a imagem. */
    fun desistir(c: Contagem): String? = when {
        c.faltas >= FALHAS_MAX -> "${c.faltas} pictures in a row not in the cache"
        c.erros >= ERROS_MAX -> "${c.erros} pictures in a row couldn't be read"
        c.inuteis >= INUTEIS_MAX -> "the pictures come out green or purple"
        c.atras >= ATRAS_MAX -> "reading can't keep ahead of the screen"
        c.lidas == 5 && c.msTotal / 5 > LENTO_MS -> "too slow (${c.msTotal / 5} ms a picture)"
        else -> null
    }
}

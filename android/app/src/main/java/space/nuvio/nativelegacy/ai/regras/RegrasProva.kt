package space.nuvio.nativelegacy.ai.regras

/**
 * NUVIO CLEAN LEGACY: quando tentar de novo provar que este e o app verdadeiro (ProvaAparelho),
 * portado do CleanStreamProofRules do Nuvio Clean. Problema que passa (sem rede ainda, servidor
 * ocupado) tenta em 15 min; uma TV que nao consegue provar (sem chip seguro, desbloqueada)
 * espera um dia. Testado por tools/ai-test.
 */
object RegrasProva {
    const val LOGO_MS = 15 * 60 * 1000L
    const val DEPOIS_MS = 24 * 60 * 60 * 1000L

    sealed class Falha {
        object Rede : Falha()
        data class Servidor(val codigo: Int, val motivo: String?) : Falha()
        object Aparelho : Falha()
    }

    /**
     * O motivo de uma falha para o registro: erros de rede so pelo nome, porque a mensagem deles
     * traz o host ou o IP do servidor ("Unable to resolve host ...", "failed to connect to /...").
     */
    fun motivo(e: Throwable): String =
        if (e is java.io.IOException) e.javaClass.simpleName else "${e.javaClass.simpleName}: ${e.message?.take(100)}"

    fun esperarMs(f: Falha): Long = when (f) {
        Falha.Rede -> LOGO_MS
        Falha.Aparelho -> DEPOIS_MS
        is Falha.Servidor -> when {
            f.codigo != 400 -> LOGO_MS
            f.motivo == null || f.motivo == "challenge expired" -> LOGO_MS
            else -> DEPOIS_MS
        }
    }
}

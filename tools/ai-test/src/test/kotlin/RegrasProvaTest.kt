package space.nuvio.nativelegacy.ai.regras

import org.junit.Assert.assertEquals
import org.junit.Test

class RegrasProvaTest {
    // Trouble that passes is tried again in 15 minutes; a TV that can't prove it waits a day
    @Test fun whenToTryAgain() {
        assertEquals(RegrasProva.LOGO_MS, RegrasProva.esperarMs(RegrasProva.Falha.Rede))
        assertEquals(RegrasProva.DEPOIS_MS, RegrasProva.esperarMs(RegrasProva.Falha.Aparelho))
        assertEquals(RegrasProva.LOGO_MS, RegrasProva.esperarMs(RegrasProva.Falha.Servidor(503, null)))
        assertEquals(RegrasProva.LOGO_MS, RegrasProva.esperarMs(RegrasProva.Falha.Servidor(400, "challenge expired")))
        assertEquals(RegrasProva.DEPOIS_MS, RegrasProva.esperarMs(RegrasProva.Falha.Servidor(400, "wrong_package")))
    }
}

package space.nuvio.nativelegacy.ai.regras

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class RegrasLeituraTest {
    @Test fun nextReadIsTwoSecondsOnAndWaitsWhenAhead() {
        assertEquals(12_000L, RegrasLeitura.proximo(10_000, 10_000, 120_000))
        assertNull(RegrasLeitura.proximo(70_001, 10_000, 120_000))   // more than 60 s ahead
        assertNull(RegrasLeitura.proximo(10_000, 10_000, 14_000))    // the buffer minus 5 s is reached
    }

    @Test fun readingRestartsAfterASeek() {
        assertEquals(100_000L, RegrasLeitura.recomecar(cursorMs = 50_000, telaMs = 100_000))
        assertEquals(500_000L, RegrasLeitura.recomecar(cursorMs = 160_000, telaMs = 500_000))
        assertEquals(130_000L, RegrasLeitura.recomecar(cursorMs = 130_000, telaMs = 100_000))
    }

    @Test fun givesUpWhenTooSlowOrNothingCached() {
        assertNotNull(RegrasLeitura.desistir(15, 300, 5))
        assertNotNull(RegrasLeitura.desistir(0, 4_500, 6))
        assertNull(RegrasLeitura.desistir(3, 900, 10))
        assertNull(RegrasLeitura.desistir(0, 4_500, 2))   // the average needs 5 pictures
    }

    @Test fun aheadCoverJoinsCloseUps() {
        fun p(sec: Double, v: Float) = AiSceneFrame((sec * 1000).toLong(), mapOf(AiSceneKind.SEX to v))
        val f = listOf(
            p(408.9, 0.05f), p(416.1, 0.97f), p(426.5, 0.99f), p(429.0, 0.05f), p(433.2, 0.04f),
            p(441.3, 0.05f), p(446.4, 0.97f), p(451.0, 0.97f), p(457.3, 0.99f), p(461.5, 0f), p(465.7, 0f),
            p(468.0, 0f), p(490.0, 0f),
        )
        val out = RegrasCena.coberturaAdiante(f, RegrasCena.scenes(f), fora = emptyList())
        assertEquals(1, out.size)
        assertTrue(out[0].ini <= 416_100L && out[0].fim >= 461_500L)
        assertEquals(AiSceneKind.SEX, out[0].kind)
    }
}

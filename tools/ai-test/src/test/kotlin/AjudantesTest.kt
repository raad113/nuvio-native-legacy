package space.nuvio.nativelegacy.ai.regras

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class AjudantesTest {
    private fun cinza(v: Int) = (0xFF shl 24) or (v shl 16) or (v shl 8) or v

    @Test fun brightestPartsOfAPicture() {
        // 98th percentile of the brightest channel
        val px = IntArray(100) { if (it < 99) cinza(10) else cinza(250) }
        assertEquals(10, Ajudantes.alto(px))
        assertEquals(-1, Ajudantes.alto(IntArray(0)))
        assertTrue(Ajudantes.alto(IntArray(100) { cinza(20) }) < Ajudantes.PRETO)
    }

    @Test fun brightenGainIsAtMostFour() {
        assertEquals(1f, Ajudantes.ganho(200), 0.001f)   // bright enough
        assertEquals(1f, Ajudantes.ganho(20), 0.001f)    // black: left as it is
        assertEquals(4f, Ajudantes.ganho(40), 0.001f)
        assertEquals(2f, Ajudantes.ganho(90), 0.001f)
    }

    // Dolby Vision copied through PixelCopy can come out green or purple
    @Test fun oddColoursAreNoticed() {
        assertTrue(Ajudantes.corEstranha(40, 160, 40))   // green
        assertTrue(Ajudantes.corEstranha(150, 30, 160))  // purple
        assertFalse(Ajudantes.corEstranha(120, 110, 100))
        assertFalse(Ajudantes.corEstranha(5, 20, 5))      // too dark to judge
    }

    @Test fun stutterIsTwentyDroppedPicturesInThirtySeconds() {
        val t = Tropeco()
        assertFalse(t.notar(0L, 100))          // first reading: the counter's start
        assertFalse(t.notar(10_000L, 110))
        assertFalse(t.notar(20_000L, 119))
        assertTrue(t.notar(25_000L, 121))      // 21 within 25 s
        val t2 = Tropeco()
        t2.notar(0L, 0); t2.notar(10_000L, 15)
        assertFalse(t2.notar(45_000L, 30))     // 15 more, but the first 15 are older than 30 s
        val t3 = Tropeco()
        t3.notar(0L, 50)
        assertFalse(t3.notar(1_000L, 0))       // the counter restarted (new player): no stutter
        assertFalse(t3.notar(2_000L, 5))
    }

    @Test fun rememberedPicturesSurviveTheFile() {
        val frames = listOf(
            AiSceneFrame(1_000L, mapOf(AiSceneKind.KISSING to 0.1f, AiSceneKind.NUDITY to 0.95f, AiSceneKind.SEX to 0.3f)),
            AiSceneFrame(2_000L, mapOf(AiSceneKind.KISSING to 0f, AiSceneKind.NUDITY to 0f, AiSceneKind.SEX to 0f)),
        )
        val txt = Lembradas.escrever(4, frames)
        val back = Lembradas.ler(4, txt)
        assertEquals(2, back.size)
        assertEquals(0.95f, back[0].scores.getValue(AiSceneKind.NUDITY), 0.01f)
        // Another head version: not used
        assertTrue(Lembradas.ler(5, txt).isEmpty())
        assertTrue(Lembradas.ler(4, "junk\n1 2").isEmpty())
    }

    // Only the pictures within 30 s of a score of 0.3 or more are kept
    @Test fun onlyPicturesNearSomethingAreKept() {
        fun f(s: Int, v: Float) = AiSceneFrame(s * 1000L, mapOf(AiSceneKind.NUDITY to v))
        val frames = (0..200).map { if (it == 100) f(it, 0.4f) else f(it, 0f) }
        val kept = Lembradas.perto(frames)
        assertEquals(61, kept.size)
        assertEquals(70_000L, kept.first().positionMs)
    }

    // 26 Dec 2026: a 4K film came out dark in every copy and nearly half of it counted as black
    @Test fun aDarkCopyLowersTheBlackLine() {
        val l = Luz()
        repeat(19) { l.notar(50) }
        assertEquals(-1, l.nivel); assertEquals(Ajudantes.PRETO, l.preto)
        repeat(60) { l.notar(20) }; repeat(30) { l.notar(60) }
        assertEquals(60, l.nivel); assertEquals(9, l.preto)
        assertTrue(20 >= l.preto); assertEquals(9f, Ajudantes.ganho(20, l.preto, l.ganhoMax), 0.01f)
        // A normal film, dark scenes and all, stays as before
        val n = Luz()
        repeat(100) { n.notar(20) }; repeat(60) { n.notar(220) }
        assertEquals(Ajudantes.PRETO, n.preto); assertEquals(4f, n.ganhoMax, 0f); assertEquals(1f, Ajudantes.ganho(20, n.preto, n.ganhoMax), 0f)
        l.limpar(); assertEquals(-1, l.nivel)
        // A wholly black start: no division by zero, still black
        val p = Luz(); repeat(30) { p.notar(0) }
        assertEquals(8, p.preto); assertTrue(p.ganhoMax <= 10f)
    }
}

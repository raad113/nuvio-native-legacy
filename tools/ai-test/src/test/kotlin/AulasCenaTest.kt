import org.junit.Assert.*
import org.junit.Test
import space.nuvio.nativelegacy.ai.regras.*

class AulasCenaTest {
    private val vec = FloatArray(512) { if (it % 2 == 0) 0.05f else -0.1f }
    private fun Aulas.ler(de: Int, ate: Int, beijo: Float = 0f) {
        for (s in de..ate) notar(s * 1000L, listOf(vec), mapOf(AiSceneKind.KISSING to beijo))
    }

    @Test fun notASceneGoesOnceItsPicturesWereRead() {
        val a = Aulas(); a.ler(0, 15)
        a.ensinar("safe", "not_a_scene", 10_000L, 20_000L)
        assertTrue(a.prontas(15_000L, emptyList(), emptyList()).isEmpty())
        a.ler(16, 20)
        val x = a.prontas(20_000L, emptyList(), emptyList()).single()
        assertEquals("safe", x.rotulo)
        assertEquals(listOf(11_000L, 19_000L), listOf(x.quadros.first().posMs, x.quadros.last().posMs))
        a.ensinar("safe", "not_a_scene", 10_000L, 20_000L)   // the same answer twice
        assertTrue(a.prontas(21_000L, emptyList(), emptyList()).isEmpty())
    }

    @Test fun stoppingTheFilmSendsWhatIsWaiting() {
        val a = Aulas(); a.ler(10, 14)
        a.ensinar("kissing", "right", 10_000L, 20_000L)
        a.ensinar("kissing", "right", 90_000L, 99_000L)   // no pictures of it: nothing to send
        assertEquals(1, a.prontas(14_000L, emptyList(), emptyList(), tudo = true).size)
    }

    @Test fun theNewestAnswerAboutAMomentWins() {
        val a = Aulas(); a.ler(0, 30)
        a.ensinar("kissing", "right", 10_000L, 20_000L)
        a.ensinar("safe", "not_a_scene", 11_000L, 20_000L)
        assertEquals(listOf("safe"), a.prontas(30_000L, emptyList(), emptyList()).map { it.rotulo })
    }

    @Test fun confirmedScenesAndACleanMomentBecomeExamples() {
        val a = Aulas(); a.ler(0, 400)
        val s = Aulas.lerSabidas("kissing,200000,210000;-,100000,101000;x;sex,500000,510000")
        assertEquals(3, s.size)
        val out = a.prontas(400_000L, s, emptyList())
        assertEquals(setOf("kissing/confirmed", "safe/background"), out.map { "${it.rotulo}/${it.fonte}" }.toSet())
        assertEquals(399_000L, out.first { it.fonte == "background" }.iniMs)
        assertTrue(a.prontas(401_000L, s, emptyList()).isEmpty())
    }

    @Test fun aFlaggedPictureIsNeverACleanMoment() {
        val a = Aulas(); a.ler(0, 400, beijo = 0.9f)
        assertTrue(a.prontas(400_000L, Aulas.lerSabidas("sex,900000,910000"), emptyList()).isEmpty())
    }

    @Test fun numbersKeepTheirShapeAndMemoryIsLimited() {
        val p = Aulas.encolher(vec)
        assertEquals(127, kotlin.math.abs(p.q[1].toInt()))
        assertEquals(0.05f, p.q[0] / 127f * p.escala, 0.001f)
        val a = Aulas(); a.ler(0, 1000)
        assertEquals(900, a.quantos())
    }
}

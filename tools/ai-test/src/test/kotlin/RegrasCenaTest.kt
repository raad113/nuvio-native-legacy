package space.nuvio.nativelegacy.ai.regras

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class RegrasCenaTest {
    private fun f(s: Int, kiss: Float = 0f, nude: Float = 0f, sex: Float = 0f) = AiSceneFrame(
        s * 1000L,
        mapOf(AiSceneKind.KISSING to kiss, AiSceneKind.NUDITY to nude, AiSceneKind.SEX to sex),
    )

    @Test fun cleanFilmHasNoScenes() =
        assertTrue(RegrasCena.scenes((0..60 step 2).map { f(it) }).isEmpty())

    @Test fun fourKissingPicturesMakeOneScene() {
        val scenes = RegrasCena.scenes(listOf(f(10), f(12, kiss = 0.8f), f(14, kiss = 0.6f), f(16, kiss = 0.7f), f(18, kiss = 0.7f), f(20)))
        assertEquals(1, scenes.size)
        val s = scenes[0]
        assertEquals(AiSceneKind.KISSING, s.kind)
        // Starts just after the last clean picture, ends at the next clean one
        assertEquals(10_001L, s.startMs)
        assertEquals(20_000L, s.endMs)
        assertEquals(0.8f, s.peak, 0.001f)
    }

    // Two heads close together scored as kissing on a picture or two (December 2026): a kiss
    // needs four sure pictures (three until The Handmaid's Tale S2E4), and one picture is never enough
    @Test fun threeKissingPicturesAreNotAScene() =
        assertTrue(RegrasCena.scenes(listOf(f(10), f(12, kiss = 0.93f), f(14, kiss = 0.93f), f(15, kiss = 0.93f), f(16))).isEmpty())

    @Test fun oneVerySureKissingPictureIsNotAScene() =
        assertTrue(RegrasCena.scenes(listOf(f(10), f(12, kiss = 0.99f), f(14))).isEmpty())

    @Test fun kissingUnderTheNewThresholdIsIgnored() =
        assertTrue(RegrasCena.scenes(listOf(f(10), f(12, kiss = 0.55f), f(14, kiss = 0.55f), f(16, kiss = 0.55f), f(18))).isEmpty())

    // Clayface (December 2026): clay and skin textures gave 35 one-picture "sex" scenes. One
    // picture is never enough for sex, however sure
    @Test fun oneSexPictureIsNeverAScene() {
        assertTrue(RegrasCena.scenes(listOf(f(10), f(12, sex = 0.8f), f(14))).isEmpty())
        assertTrue(RegrasCena.scenes(listOf(f(10), f(12, sex = 0.99f), f(14))).isEmpty())
        val two = RegrasCena.scenes(listOf(f(10), f(12, sex = 0.6f), f(14, sex = 0.5f), f(16))).single()
        assertEquals(AiSceneKind.SEX, two.kind)
        assertEquals(2, two.pictures)
    }

    private fun box(label: String, score: Float) = AiBox(label, score, 0f, 0f, 0.1f, 0.1f)

    @Test fun bodyCheckLowersNudityWithoutBareParts() {
        val out = RegrasCena.bodyCheck(
            mapOf(AiSceneKind.NUDITY to 0.9f, AiSceneKind.SEX to 0.6f, AiSceneKind.KISSING to 0.3f),
            listOf(box("FACE_FEMALE", 0.9f), box("MALE_BREAST_EXPOSED", 0.8f), box("FEMALE_BREAST_EXPOSED", 0.3f)),
        )
        assertTrue(out.getValue(AiSceneKind.NUDITY) < RegrasCena.THRESHOLDS.getValue(AiSceneKind.NUDITY))
        // 0.3 is enough for sex (0.25), not for nudity (0.4)
        assertEquals(0.6f, out.getValue(AiSceneKind.SEX), 0.001f)
        assertEquals(0.3f, out.getValue(AiSceneKind.KISSING), 0.001f)
    }

    @Test fun bodyCheckKeepsNudityWithABarePart() {
        val out = RegrasCena.bodyCheck(mapOf(AiSceneKind.NUDITY to 0.9f), listOf(box("BUTTOCKS_EXPOSED", 0.5f)))
        assertEquals(0.9f, out.getValue(AiSceneKind.NUDITY), 0.001f)
    }

    // A very sure sex score no longer skips the body check (Clayface: clay scored 0.9 as sex)
    @Test fun bodyCheckClearsSureSexWithoutBareParts() {
        val out = RegrasCena.bodyCheck(mapOf(AiSceneKind.SEX to 0.95f, AiSceneKind.NUDITY to 0.2f), emptyList())
        assertTrue(out.getValue(AiSceneKind.SEX) < RegrasCena.THRESHOLDS.getValue(AiSceneKind.SEX))
        assertEquals(0.2f, out.getValue(AiSceneKind.NUDITY), 0.001f)
        val bare = RegrasCena.bodyCheck(mapOf(AiSceneKind.SEX to 0.95f), listOf(box("FEMALE_BREAST_EXPOSED", 0.3f)))
        assertEquals(0.95f, bare.getValue(AiSceneKind.SEX), 0.001f)
    }

    @Test fun bodyCheckLowersUnsureSexWithoutBareParts() {
        val out = RegrasCena.bodyCheck(mapOf(AiSceneKind.SEX to 0.7f), emptyList())
        assertTrue(out.getValue(AiSceneKind.SEX) < RegrasCena.THRESHOLDS.getValue(AiSceneKind.SEX))
        assertTrue(RegrasCena.needsBodyCheck(mapOf(AiSceneKind.SEX to 0.7f)))
        assertFalse(RegrasCena.needsBodyCheck(mapOf(AiSceneKind.KISSING to 0.9f, AiSceneKind.SEX to 0.2f)))
    }

    @Test fun oneWeakPictureIsIgnored() =
        assertTrue(RegrasCena.scenes(listOf(f(10), f(12, kiss = 0.6f), f(14))).isEmpty())

    @Test fun oneSurePictureIsAScene() =
        assertEquals(1, RegrasCena.scenes(listOf(f(10), f(12, nude = 0.97f), f(14))).size)

    @Test fun shortCleanBreakKeepsOneScene() {
        // A clean picture in the middle (a cut to a face) does not split the scene
        val scenes = RegrasCena.scenes(listOf(f(10), f(12, sex = 0.7f), f(14), f(16, sex = 0.7f), f(18)))
        assertEquals(1, scenes.size)
        assertEquals(10_001L, scenes[0].startMs)
        assertEquals(18_000L, scenes[0].endMs)
    }

    @Test fun longCleanBreakMakesTwoScenes() {
        val frames = listOf(f(10), f(12, sex = 0.9f), f(14, sex = 0.9f), f(16), f(18), f(20), f(22), f(24, sex = 0.9f), f(26, sex = 0.9f), f(28))
        assertEquals(2, RegrasCena.scenes(frames).size)
    }

    @Test fun firstPictureStartsOneStepEarlier() {
        val s = RegrasCena.scenes(listOf(f(30, nude = 0.97f), f(32))).single()
        assertEquals(28_000L, s.startMs)
    }

    @Test fun oneNudityPictureNeedsToBeVerySure() {
        // A bare-chested fighter scored 0.91 on one picture (Troy 10:13)
        assertEquals(0, RegrasCena.scenes(listOf(f(10), f(12, nude = 0.91f), f(14))).size)
        // Two pictures over the line still make a scene
        assertEquals(1, RegrasCena.scenes(listOf(f(10), f(12, nude = 0.6f), f(14, nude = 0.6f), f(16))).size)
        // One sex picture is never enough (Clayface)
        assertEquals(0, RegrasCena.scenes(listOf(f(10), f(12, sex = 0.91f), f(14))).size)
    }

    @Test fun kindsAreSeparate() {
        val scenes = RegrasCena.scenes(listOf(f(10), f(12, sex = 0.9f, nude = 0.97f), f(14, sex = 0.9f), f(16)))
        assertEquals(setOf(AiSceneKind.SEX, AiSceneKind.NUDITY), scenes.map { it.kind }.toSet())
    }

    @Test fun scoresAddUpPerClass() {
        val head = AiSceneHead(
            classes = listOf("safe", "kissing", "nudity", "sex"),
            scale = 100f,
            rows = listOf(floatArrayOf(1f, 0f), floatArrayOf(0f, 1f), floatArrayOf(0f, 1f)),
            rowClass = intArrayOf(0, 1, 1),
            rowBias = floatArrayOf(0f, 0f, 0f),
        )
        val s = RegrasCena.score(head, floatArrayOf(0f, 1f))
        assertEquals(1f, s.getValue("kissing"), 0.001f)
        assertEquals(0f, s.getValue("safe"), 0.001f)
        assertEquals(0f, s.getValue("sex"), 0.001f)
        assertEquals(1f, s.values.sum(), 0.001f)
    }






    // Few key frames: two sure pictures 10 s apart with nothing between count for each other
    // (the blur joins them); with a clean picture between them, two single pictures (no scene)
    @Test fun sparsePicturesWithNothingBetweenCountTogether() {
        val sparse = RegrasCena.scenes(listOf(f(0), f(10, sex = 0.9f), f(20, sex = 0.9f), f(22)))
        assertEquals(listOf(2, 2), sparse.map { it.pictures })
        assertTrue(RegrasCena.scenes(listOf(f(0), f(10, sex = 0.9f), f(15), f(20, sex = 0.9f), f(22))).isEmpty())
    }

    // For the log: kisses over the line that had too few pictures to be a scene
    @Test fun nearKissesAreListed() {
        val fr = listOf(f(0), f(2, kiss = 0.7f), f(4, kiss = 0.8f), f(6, kiss = 0.65f), f(8), f(40), f(60, kiss = 0.7f), f(62),
            f(100, kiss = 0.9f), f(102, kiss = 0.9f), f(104, kiss = 0.9f), f(106, kiss = 0.9f), f(108))
        val q = RegrasCena.quaseBeijos(fr, RegrasCena.scenes(fr))
        assertEquals(listOf(2_000L to 3, 60_000L to 1), q.map { it.posMs to it.fotos })
        assertEquals(0.8f, q[0].pico, 0.001f)
    }
}

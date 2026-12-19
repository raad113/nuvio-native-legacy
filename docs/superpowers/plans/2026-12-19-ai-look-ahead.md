# AI Reading Ahead Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The AI on the TV reads pictures of the film from the player's disk cache ahead of the screen, so covers start exactly when a scene starts.

**Architecture:** A paused second ExoPlayer on its own thread (`LeitorCache.kt`, port of Nuvio Clean's `CleanStreamCacheFrameReader`, software decoders only) opens the film through a read-only `CacheDataSource` over the player's own `SimpleCache` (no upstream). `IaTela` gains a "reading ahead" mode that schedules key-frame reads (pure rules in `regras/RegrasLeitura.kt`, tested) and falls back to the existing screen loop. C forces the seek cache on (≥ 512 MB) while the AI setting is on and shows the new status.

**Tech Stack:** Kotlin + Media3 1.8.0 (ExoPlayer, `CacheDataSource`, `ImageReader`), ONNX Runtime 1.28.0, C11 over JNI.

**Spec:** `docs/superpowers/specs/2026-12-19-ai-look-ahead-design.md`

## Global Constraints

- No second connection: the reader's data source has **no upstream** and **no cache write sink**; a miss = wait and retry.
- Software decoders only (`MediaCodecInfo.softwareOnly`); audio and text renderers off.
- Reads: next key frame every 2 000 ms of film; never past `bufferedPosition − 5 000 ms`; at most 60 000 ms ahead of the screen; sleep when ahead enough.
- Fallback to the screen loop on: no cache this film, open failure, 15 misses in a row, average over 4 000 ms per picture, 20 dropped frames in 30 s while reading. Reason logged as `[ia] reading ahead off: <reason>`.
- Cover spans from read-ahead pictures: `RegrasCena.blurSpans(..., openEnded = true, tailMs = 15 000, joinMs = 15 000)`.
- One low-priority worker thread for scoring (as now); ONNX Runtime 2 threads; reader on its own `HandlerThread`.
- Seek cache: with `ajustes_ia_tv()` on, `max(ajustes_cache_seek_mb(), 512)` MB for films (never for live channels); the viewer's setting is not written.
- Status line: "IA: lendo à frente · %d s à frente" (EN "AI: reading ahead · %d s ahead", AR "الذكاء الاصطناعي: يقرأ مسبقاً · %d ثانية للأمام").
- Logs never carry the film's link; no picture leaves the TV.

## Review Focus

1. A seek far forward or back while reading: reading restarts at the new position; old pictures stay; no cover from a stale read.
2. A film whose cache is off or fails (HLS/DASH, low disk): screen mode as before, reason in the log.
3. 4K HEVC that the software decoder can't keep up with: falls back within a few pictures, no stutter in the film.
4. The cache trims the start of the file during a long film: the open reader keeps working; a failed reopen falls back.
5. Turning the AI setting off mid-film: reader released at once, cover gone, cache stays as the player had it.

---

### Task 1: Reading rules (pure Kotlin, tested)

**Files:** Create `android/app/src/main/java/space/nuvio/nativelegacy/ai/regras/RegrasLeitura.kt`; Test `tools/ai-test/src/test/kotlin/RegrasLeituraTest.kt`.

**Interfaces — Produces:**
- `object RegrasLeitura { const val PASSO_MS = 2_000L; const val FRENTE_MS = 60_000L; const val BORDA_MS = 5_000L; const val FALHAS_MAX = 15; const val LENTO_MS = 4_000L }`
- `fun proximo(cursorMs: Long, telaMs: Long, bufferMs: Long): Long?` — the next film position to read, or null to wait (ahead enough, or not buffered yet).
- `fun recomecar(cursorMs: Long, telaMs: Long): Long` — restart point after a seek (as Nuvio Clean's `resumeFrom`).
- `fun desistir(falhasSeguidas: Int, mediaMs: Long, lidas: Int): String?` — fallback reason or null.
- `fun cobertura(frames, scenes, fora)` variant for read-ahead: `RegrasCena.coberturaAdiante(frames, scenes, fora): List<Trecho>` using `blurSpans(openEnded = true, tailMs = 15_000, joinMs = JOIN_AHEAD_MS)`.

- [ ] **Step 1: Failing tests**
  - `nextReadIsTwoSecondsOnAndWaitsWhenAhead`: `proximo(10_000, 10_000, 120_000) == 12_000`; `proximo(70_001, 10_000, 120_000) == null` (more than 60 s ahead); `proximo(10_000, 10_000, 14_000) == null` (buffer − 5 s reached).
  - `readingRestartsAfterASeek`: `recomecar(50_000, 100_000) == 100_000`; `recomecar(160_000, 500_000) == 500_000`; `recomecar(130_000, 100_000) == 130_000` (copied from Nuvio Clean's test).
  - `givesUpWhenTooSlowOrNothingCached`: `desistir(15, 300, 5) != null`; `desistir(0, 4_500, 6) != null`; `desistir(3, 900, 10) == null`; `desistir(0, 4_500, 2) == null` (average needs ≥ 5 pictures).
  - `aheadCoverJoinsCloseUps`: the Troy close-ups case from Nuvio Clean's `readingAheadKeepsTheBlurThroughCleanLookingCloseUps`, through `coberturaAdiante`: one span from ≤ 416 100 to ≥ 461 500.
- [ ] **Step 2:** `cd tools/ai-test && gradle test --offline -q` → FAIL (unresolved).
- [ ] **Step 3:** Implement.
- [ ] **Step 4:** Same command → PASS (all earlier tests too).
- [ ] **Step 5:** Commit.

### Task 2: Read-only cache view and the cache switched on with the AI

**Files:** Modify `android/.../CacheMidia.kt`, `android/.../NvPlayer.kt`, `src/player.c` (the two `cacheboost_backend_cache(...)` calls), `src/iatv.c/.h` (pure helper, tested), `tests/iatv.c`.

**Interfaces — Produces:**
- `CacheMidia.fabricaSoLeitura(): DataSource.Factory` — `CacheDataSource.Factory().setCache(cache).setUpstreamDataSourceFactory(null).setCacheWriteDataSinkFactory(null)` with the **same** `CacheKeyFactory` as `fabrica`.
- `NvPlayer.fonteParaIa(): FonteIa?` (main thread) — `data class FonteIa(val fabrica: DataSource.Factory, val uri: Uri, val chave: String?)` for the playing film, or null with `NvPlayer.porqueSemFonteIa(): String` ("cache off", "live", "HLS/DASH", "cache failed").
- `NvPlayer.bufferMs()` (volatile, updated in `tique`) for the reader.
- C: `int iatv_cache_mb(int ajuste_mb, int ia_ligada, int canal)` → `canal ? 0 : ia_ligada ? max(ajuste_mb, 512) : ajuste_mb`.

- [ ] **Step 1: Failing C test** `cache_com_ia` in `tests/iatv.c`: `iatv_cache_mb(0,1,0)==512`, `iatv_cache_mb(1024,1,0)==1024`, `iatv_cache_mb(256,0,0)==256`, `iatv_cache_mb(512,1,1)==0`.
- [ ] **Step 2:** `bash tests/iatv.sh` → FAIL (undefined).
- [ ] **Step 3:** Implement; use it in both `cacheboost_backend_cache` calls in `player.c`; add the Kotlin pieces.
- [ ] **Step 4:** `bash tests/iatv.sh` → PASS; `cc -fsyntax-only` on `player.c` (with and without `-DNV_ANDROID`).
- [ ] **Step 5:** Commit.

### Task 3: The reader (`LeitorCache.kt`)

**Files:** Create `android/.../ai/LeitorCache.kt`.

**Interfaces — Consumes:** `NvPlayer.FonteIa` (Task 2). **Produces:**
- `class LeitorCache(context: Context, fonte: FonteIa)` with `fun abrir(posMs: Long): Boolean` (blocking on its own thread, 3 tries 5 s apart on misses), `fun quadro(posMs: Long, altura: Int = 224): Resultado`, `fun soltar()`.
- `sealed class Resultado { class Quadro(val posMs: Long, val bmp: Bitmap); object NaoGuardado; object Repetido; class Falhou(val motivo: String) }`.

- [ ] **Step 1:** Port `CleanStreamCacheFrameReader` (software path only: `MediaCodecSelector` filtered to `softwareOnly`; `ImageReader` `YUV_420_888`; `NEXT_SYNC` seeks; cache-miss detection from the player error; repeated-picture signature → `Repetido`, never counted as clean). Drop the GL/hardware grabber and P010.
- [ ] **Step 2:** Guard the decoder with the existing `Guarda` ("leitor"): a crash during it turns the AI off as for the models.
- [ ] **Step 3:** Commit (compiled by the GitHub build in Task 6).

### Task 4: Reading-ahead mode in `IaTela`

**Files:** Modify `android/.../ai/IaTela.kt`.

**Interfaces — Consumes:** Tasks 1-3. **Produces:** state `E_ADIANTE = 9` with `"f"` (seconds ahead) in the JSON; log lines `[ia] reading ahead on` / `[ia] reading ahead off: <reason>`.

- [ ] **Step 1:** At start, ask `NvPlayer.fonteParaIa()` (posted to the main thread). With a source and the reader open: loop `RegrasLeitura.proximo` → `LeitorCache.quadro` → the same brighten / black / body-check / score path as the screen loop (factor it into one function used by both) → `adicionar`. Without: the screen loop as today.
- [ ] **Step 2:** A jump of the screen position (seek) → `RegrasLeitura.recomecar`. Misses, slowness → `RegrasLeitura.desistir` → screen loop. Stutter guard → screen loop (and the existing stop-for-the-film rule still applies there).
- [ ] **Step 3:** In reading-ahead mode the cover uses `RegrasCena.coberturaAdiante`; screen mode keeps `cobertura`.
- [ ] **Step 4:** `ligar(false)`, a new film or the setting off → `LeitorCache.soltar()` at once.
- [ ] **Step 5:** `cd tools/ai-test && gradle test --offline -q` → PASS; commit.

### Task 5: C side — status, log

**Files:** `src/iatv.c/.h`, `tests/iatv.c`, `src/player.c`, translations (`tools/i18n_add.py`).

- [ ] **Step 1: Failing test** in `tests/iatv.c`: `{"e":9,"f":45,...}` → `iatv_ler` gives `estado == IATV_ADIANTE`, `adiante_s == 45`; `iatv_linha_fmt` → `"IA: lendo à frente · %d s à frente"` with 45.
- [ ] **Step 2:** `bash tests/iatv.sh` → FAIL. **Step 3:** implement; add the three strings. **Step 4:** PASS; `python3 tools/idiomas.py` ok.
- [ ] **Step 5:** Commit.

### Task 6: Build, review, hand-over

- [ ] Push, dispatch the Legacy build, fix any compile error from the job log (`e: file://`).
- [ ] Final whole-branch review (fresh reviewer on the most capable model) with the Review Focus above; one fix pass.
- [ ] Tell the owner how to test: Fallout S1E1 with the AI on, status line shows "reading ahead", cover at the scene's start; send the log.

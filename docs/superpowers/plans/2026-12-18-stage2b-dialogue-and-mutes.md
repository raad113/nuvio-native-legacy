# Stage 2b: Dialogue Placement and Subtitle Mutes Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Place imported scenes by their dialogue and mute swear words found in subtitles, on every film, as Nuvio Clean does.

**Architecture:** Three pure C modules ported from Kotlin with their tests (`cleanalinhar` whole-film fit, `cleanpalavras` word finder, `cleanancoras` anchor matching); `cleanstream.c` gets anchors, the dialogue step in placement, the background English subtitle and the subtitle-mute list; `player.c` feeds the shown subtitle and checks the mute list.

**Tech Stack:** C99, pthreads, `js.c`, `legenda_extrair`, `rede_pedir`; bash+cc tests.

**Spec:** `docs/superpowers/specs/2026-12-18-stage2b-dialogue-and-mutes-design.md`

## Global Constraints

- Ports keep Kotlin's constants: anchors (windows 15/40 min, ≥4 agreeing, share 0.5, lead 1.5, same shift 3 s, line slack 400 ms, max shift 25 min, refine 6 points/5 min/0.003/3 rounds, global agreement 0.6, 4 starts, global share 0.6, the five scales); words (pad 400 ms, min 700 ms, whole line ≤ 2000 ms, English stems and Arabic list verbatim); whole-film fit (share 0.25, ≥ 60 matches).
- Subtitle mutes: own list, this copy's times, checked with 250 ms each side, never scaled, never in the 400-item skip list.
- Every film: subtitle muting runs with no skip list (404, no server).
- No subtitle address or file name in logs.
- Setting "Silenciar palavrões das legendas", whole TV, on by default, append-only, English + Arabic texts.

## Review Focus

1. A title change while the English subtitle is downloading: its mutes never land on the next title — Task 4 test.
2. Subtitle with Windows-1252 accents or Arabic diacritics/tatweel: still matched — Task 2 test.
3. Shown subtitle changed or delay changed: shown-subtitle mutes rebuilt from the new times — Task 5 (player) check by reading.
4. No local fingerprint: English mutes and dialogue placement are skipped (nothing guessed) — Task 4 test.
5. Mute list grows large (500+ words): lookup stays cheap per frame (sorted, binary search) — Task 2 test.

---

### Task 1: Whole-film fit
**Files:** `src/cleanalinhar.h/.c`, `tests/cleanalinhar.c`
**Produces:** `int clean_transf_filme(const CleanRef *local, const CleanRef *outra, CleanTransf *out)` (port of `wholeFilmTransform`).
- [ ] Port `CleanStreamAlignerWholeFilmTest.kt` cases; fail; implement (reuse `naJanela` with share/min parameters); pass (also SANITIZE=1); commit.

### Task 2: Word finder
**Files:** create `src/cleanpalavras.h/.c`, `tests/cleanpalavras.c/.sh`
**Produces:** `typedef struct { long ini_ms, fim_ms; } CleanMudo;` `int clean_palavras_mudos(const LegendaCue *v, int n, double desloc_s, CleanMudo *out, int max)` (cue times in s, as `LegendaCue`; result ms, sorted, merged when overlapping); `int clean_mudo_em(const CleanMudo *v, int n, long pos_ms, long folga_ms)` (binary search).
- [ ] Port every case of `SubtitleProfanityTest.kt` (find/skip words, stems, Arabic incl. renderings, tags/diacritics ignored, per-word timing, padding, minimum, whole short line, never outside the line); plus 1252 decoding is the caller's job (legenda_utf8) — test a Latin-1 accented line passes through untouched; plus 600-mute lookup; fail; implement a UTF-8 tokenizer (letters = ASCII letters, Latin-1 letters, Arabic block U+0600–U+06FF minus diacritics U+064B–U+065F, U+0670, tatweel U+0640 removed); pass; commit.

### Task 3: Anchor matching
**Files:** create `src/cleanancoras.h/.c`, `tests/cleanancoras.c/.sh`
**Produces:** `typedef struct { long t_ms; char texto[160]; } CleanAncora;` `int clean_ancoras_extrair(const char *json, CleanAncora *out, int max)`; `CleanAncMatch *clean_ancoras_casar(const CleanAncora *a, int na, const LegendaCue *v, int n)`; `int clean_ancoras_transf(CleanAncMatch *m, long t_ms, CleanTransf *out)`; `void clean_ancoras_liberar(CleanAncMatch *m)`.
- [ ] Port `CleanStreamAnchorsTest.kt` cases (masked words `*`, shifted copy, frame-rate copy, unrelated subtitle → none); plus the Terminator answer's anchor format; fail; implement following the Kotlin file; pass; commit.

### Task 4: Placement and the background English subtitle
**Files:** `src/cleanalinhar.h/.c` (dialogue step in `clean_posicionar`: new param `const CleanDialogo *dlg` with a function pointer `long (*mapa)(void *u, long t)` returning this-copy time or -1), `src/cleanstream.h/.c`, `tests/cleanalinhar.c`, `tests/cleanstream.c`.
**Produces:** `CLEAN_COMO_DIALOGO` (lends); cleanstream: anchors parsed with the skip list; `void cleanstream_ingles_pedir(const char *imdb, int t, int e, const char *extras)` (worker: OpenSubtitles v3 list → first English → download ≤3 MB/15 s → gunzip → `legenda_utf8` → `legenda_extrair`; also accepts a player-provided English URL `cleanstream_ingles_url(const char *url)` that wins); placement maps English times to this copy (`clean_transf_em`, else `clean_transf_filme`); `int cleanstream_mudos_legenda(CleanMudo *out, int max)` (English mutes on this copy; the shown-subtitle mutes are added by the player through `cleanstream_mudos_mostrada(const CleanMudo*, int)`); `cleanstream_quer_local()` true when subtitle muting is on.
- [ ] Tests: dialogue places a no-fingerprint item before correction; dialogue item lends; fake fetcher returns OpenSubtitles list + SRT → English mutes appear on this copy's times; title change mid-download drops them; no local fingerprint → no English mutes and no dialogue placement; 404 skip list still allows mutes; fail; implement; pass (SANITIZE, TSan for src); commit.

### Task 5: Player and setting
**Files:** `src/player.c` (NUVIO CLEAN section), `src/ajustes.c` + `.inc` + language files.
- [ ] `AJ_LEGENDA_MUDO` setting (append-only, default on); `cleanQuadro` mutes when `clean_mudo_em(listas, pos, 250)` even with `cleanN == 0`; shown-subtitle mutes rebuilt when the shown subtitle, its generation, delay or sync change (same 0.5 s sampling as stage 2a); English request at title start (and on episode change), file name/size extras when known; log lines `[nuvioclean]`. Verify: syntax check, all clean tests, i18n, idiomas, ajustes_secoes; commit.

### Task 6: Build and hand-over
- [ ] Push, dispatch, wait, check assets; BUILD.md two lines; tell the owner what to check (The Terminator early scenes "by dialogue" in the sent log; a swear word muted from the Arabic subtitle).

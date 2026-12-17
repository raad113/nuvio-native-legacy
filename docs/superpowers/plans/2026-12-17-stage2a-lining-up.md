# Stage 2a: Lining Scenes Up Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Place each skip/mute from the skip server on the viewer's copy of the film, using subtitle line-time fingerprints, shared corrections, frame rate and borrowing.

**Architecture:** A pure C module `cleanalinhar` (no SDL, tested) holds the aligner port and the placement rules. `cleanstream.c` fetches fingerprints and corrections, takes this copy's line times from the player, runs the placement on its worker thread and hands placed times to the player. `player.c` reads this copy's line times with its own `LegRef` (built-in track) or the shown synced subtitle.

**Tech Stack:** C99, pthreads, the legacy app's `js.c` JSON reader, `legref` (HTTP Range reader), `dados_*` storage; tests are bash + cc like `tests/cleanregras.sh`.

**Spec:** `docs/superpowers/specs/2026-12-17-stage2a-lining-up-design.md`

## Global Constraints

- Aligner constants are Nuvio Clean's (`CleanStreamAligner.kt` in raad113/nuviotv-clean): windows 90 s / 4 min / 8 min, >= 15 lines a window, 400 ms tolerance, 200 ms bins, shifts up to 20 min, scales 1, 23.976/25, 25/23.976, 24/25, 25/24 (frame-rate tolerance 0.003), >= 50 % and >= 10 matches, lead >= 1.5 over the runner-up; local fingerprint needs >= 50 lines (TimingRef.MIN_CUES), at most 6000.
- Borrowing: lenders = items placed by fingerprint or shared correction; one lender is enough; between two lenders at any distance = interpolated; one side only = within 10 min (600000 ms, by marked-copy start), else no change.
- Built-in track reading: budget 12 MB, at most 8 Ranges a second, paused while buffer ahead < 8 s or seeking/buffering; started 5 s after playback starts, at once when any item starts in the first 10 min; only when some item has a refId or corrections exist.
- Never log, store or send the stream link or the server address. Learned-shift keys are hashes.
- Learned shifts: up to 300 entries on the TV, newest kept.
- Note "Skip times lined up with this version of the film" when any item moved >= 1 s; English and Arabic via `tools/idiomas.py`.
- Android regex rule does not apply (C), but no locale-dependent parsing: use `js.c`.

## Review Focus

1. A local fingerprint arriving after a seek or a new title: placements from the old title must never be published (generation check) — test in Task 4.
2. A fingerprint fetch failing (404/network) for one refId: the other items still get placed; that item keeps stage 1 placement — test in Task 4.
3. An item with refId equal to the local copy's own line list (same copy): no change, not "unclear" — test in Task 1.
4. Learned shift present and this run places nothing: learned shift stays; run places something: replaced — test in Task 4.
5. Items placed to negative times or end before start: start clamped at 0, end at least start + 500 ms — test in Task 2.

---

### Task 1: Aligner core (`transformAt`, frame rate)

**Files:**
- Create: `src/cleanalinhar.h`, `src/cleanalinhar.c`
- Test: `tests/cleanalinhar.c`, `tests/cleanalinhar.sh`

**Interfaces:**
- Produces:
  - `typedef struct { long ini, fim; } CleanFala;`
  - `typedef struct { CleanFala *falas; int n; long dur_ms; } CleanRef;` (falas sorted by `ini`, caller owns)
  - `typedef struct { double escala; long desloc_ms; } CleanTransf;` with `long clean_transf_aplicar(CleanTransf t, long ms)` = round(ms*escala + desloc), at least 0.
  - `int clean_transf_em(const CleanRef *local, const CleanRef *marcada, long t_ms, CleanTransf *out)` → 1 found, 0 unclear. Port of `transformAt` + `transformInWindow` + `countMatches` (vote table of shift bins, as Kotlin after build 283).
  - `int clean_transf_quadros(long dur_local_ms, long dur_marcada_ms, CleanTransf *out)` → port of `frameRateTransform`.

- [ ] **Step 1: Port the tests.** Translate every case of `app/src/test/java/com/nuvio/tv/core/cleanstream/CleanStreamAlignerTest.kt` (nuviotv-clean) into `tests/cleanalinhar.c` functions with the same numbers, plus: `mesma_copia` (identical line lists → escala 1, desloc 0, return 1); `poucas_falas` (local of 14 lines → 0).
- [ ] **Step 2:** `bash tests/cleanalinhar.sh` → fails (no module).
- [ ] **Step 3:** Implement in `src/cleanalinhar.c`, following the Kotlin file line by line.
- [ ] **Step 4:** `bash tests/cleanalinhar.sh` → `ok: cleanalinhar`; also with `SANITIZE=1`.
- [ ] **Step 5:** Commit "Nuvio Clean stage 2a: aligner core".

### Task 2: Placement rules (correction, frame rate, borrowing, learned shift)

**Files:**
- Modify: `src/cleanalinhar.h`, `src/cleanalinhar.c`, `tests/cleanalinhar.c`

**Interfaces:**
- Consumes: Task 1; `CleanItem` with `ref_id[17]` (Task 3 adds the field; add it here first if Task 3 is not done, in `src/cleanregras.h`).
- Produces:
  - `enum { CLEAN_COMO_NADA, CLEAN_COMO_DIGITAL, CLEAN_COMO_CORRECAO, CLEAN_COMO_QUADROS, CLEAN_COMO_EMPRESTADO, CLEAN_COMO_APRENDIDO };`
  - `typedef struct { char ref_id[17]; long desloc_ms; } CleanCorrecao;`
  - `typedef struct { const char *ref_id; const CleanRef *ref; } CleanRefDe;` (fingerprints fetched, by id; ref NULL = not fetched)
  - `int clean_posicionar(CleanItem *v, int n, unsigned char *como, const CleanRef *local, long dur_local_ms, const CleanRefDe *refs, int nrefs, const CleanCorrecao *cor, int ncor, int tem_aprendido, long aprendido_ms, long *mediana_ms)` → rewrites `v[i].ini_ms/fim_ms` in place to this copy's times, fills `como[i]`, returns how many items were lined up (DIGITAL + CORRECAO). `*mediana_ms` = median shift of items without refId when the return is > 0.
- Rules (spec goals 1, 3, 4, 5): refId item → fingerprint transform, else frame rate from `ref->dur_ms` or `v.dur_ms`, else unchanged. No-refId item → first correction whose copy lines up at `ini+desloc` (or equals local) → frame rate → borrowing → learned shift (only when this run lined up nothing) → unchanged. Lenders = DIGITAL and CORRECAO items, keyed by original start; interpolation `before.shift + (after.shift-before.shift)*(t-before.t)/(after.t-before.t)`; one side within 600000 ms. End = max(mapped end, start + 500); start >= 0.

- [ ] **Step 1: Tests:**
  - `troia`: local and marked refs built so the fingerprinted scene (455374–459374) maps by +30000 ms; five no-ref items at 508509, 729170, 751196, 903159, 938642 → all `CLEAN_COMO_EMPRESTADO`, each moved +30000; return 1; mediana 30000.
  - `entre_dois`: lenders at 100000 (+10000) and 3700000 (+40000); item at 1900000 → +25000 (interpolated, 30 min from each).
  - `um_lado_dentro`: one lender at 100000 (+5000); item at 699000 → borrows; `um_lado_fora`: item at 700001 → `CLEAN_COMO_NADA`, unchanged.
  - `quadros_nao_empresta`: only frame-rate-placed neighbours → no borrowing.
  - `aprendido`: nothing lined up, `tem_aprendido=1, aprendido=-2000` → no-ref items `CLEAN_COMO_APRENDIDO` −2000; refId items untouched by it.
  - `correcao`: correction +3000 on a copy equal to local → no-ref item +3000, `CLEAN_COMO_CORRECAO`, lends to others.
  - `limites`: item at 200 ms with shift −5000 → start 0, end >= 500.
  - `palavras`: an `audio` item with refId lends like a scene.
- [ ] **Step 2:** run → fail. **Step 3:** implement. **Step 4:** run → pass (and SANITIZE=1).
- [ ] **Step 5:** Commit "Nuvio Clean stage 2a: placement rules and borrowing".

### Task 3: Parsing refIds, corrections and fingerprints

**Files:**
- Modify: `src/cleanregras.h`, `src/cleanregras.c`, `tests/cleanregras.c`, `src/cleanalinhar.h/.c`, `tests/cleanalinhar.c`

**Interfaces:**
- Produces:
  - `CleanItem.ref_id[17]` filled from `refId` when it is exactly 16 lowercase hex digits, else empty.
  - `int clean_correcoes(const char *json, CleanCorrecao *out, int max)` reads `corrections` (`[{refId, offsetMs}]`) → count (0 when absent).
  - `int clean_ref_extrair(const char *json, CleanRef *out)` reads `/api/refs` (`{cues:[[s,e],...], durationMs}`), drops s < 0 or e <= s, sorts, dedups, keeps at most 6000; returns 0 when fewer than 50; caller frees `out->falas`.
- [ ] **Step 1: Tests:** Troy's answer (`skips[0].refId` = `"8250fa053ad5fd8f"`, pending none) → ref_id set / empty; refId `"XYZ"` → empty; corrections `[{"refId":"0123456789abcdef","offsetMs":-1500}]` → 1 item; a ref of 60 cues with one reversed pair → 59; a ref of 40 → 0.
- [ ] **Step 2–4:** fail, implement with `js.c`, pass (both test scripts).
- [ ] **Step 5:** Commit "Nuvio Clean stage 2a: read fingerprints and corrections".

### Task 4: Running the placement in `cleanstream.c`

**Files:**
- Modify: `src/cleanstream.h`, `src/cleanstream.c`, `tests/cleanstream.c`

**Interfaces:**
- Consumes: Tasks 1–3.
- Produces:
  - `int cleanstream_quer_local(void)` → 1 when the current list has a refId item or corrections (player starts reading).
  - `void cleanstream_local(const CleanFala *v, int n, const char *fonte)` — this copy's line times (copied; `fonte` "embedded"/"subtitle"); n < 50 = none.
  - `void cleanstream_copia(const char *chave)` — the copy key (hash string; Task 5 builds it) for the learned shift; call before or after `cleanstream_pedir`.
  - `void cleanstream_duracao(long dur_ms)` — this copy's length once known.
  - `int cleanstream_alinhado(int *movido_ms)` → generation counter of placements published (player shows the note when it changes and `*movido_ms >= 1000`).
  - `int cleanstream_relato(char *dst, size_t n)` → the log lines of the last placement (source, line count, each item `m:ss -> m:ss (how)`), no links.
- Behaviour: after the list arrives, the worker fetches each distinct refId and correction ref from `<base>/api/refs/<id>` once per session (memory cache, 64 entries). Until a local fingerprint arrives, items are published placed with learned shift / frame rate only (`clean_posicionar` with local NULL). Each new local fingerprint or duration re-runs placement on a worker for the current generation only; a run for an old generation is dropped. Learned shift saved in `cleanstream-desloc.txt` (`<chave> <ms>` lines, newest first, 300 max, under the save mutex) only when the run lined up >= 1 item. `clean_cena_ativa`/`clean_mudo_ativo` in the player then get `escala` 1.0 for items whose `como` is not NADA (expose `como` through `cleanstream_itens` by adding `unsigned char *como` out param, NULL allowed).
- [ ] **Step 1: Tests (fake fetcher answering `/api/refs/` too):** `refs_e_local` (Troy-like list + ref + local → items moved +30 s, `cleanstream_alinhado` advanced, relato contains "emprestado"/"borrowed"); `local_titulo_velho` (local sent, then `cleanstream_pedir` another title before the run ends → new title's items untouched); `ref_404` (one refId 404 → its item unchanged, others placed); `aprendido_fica` (save +2000 for key K, second session with no local → +2000 applied; a run with nothing lined up does not change the file).
- [ ] **Step 2–4:** fail, implement, pass (also SANITIZE=1 and a `-fsanitize=thread` run with no races in `src/`).
- [ ] **Step 5:** Commit "Nuvio Clean stage 2a: fetch fingerprints and place on the worker".

### Task 5: This copy's line times and the player

**Files:**
- Modify: `src/player.c` (NUVIO CLEAN section; `cleanIniciar`, `cleanParar`, the frame step near `legsync_passo`), `src/idioma_tab.h`, `src/idioma_ar.h` (via the tool)
- Possibly create: none (keep it in the NUVIO CLEAN section).

**Interfaces:**
- Consumes: Task 4 functions; `legref_criar/pedir/pausar/status/tomar/destruir`, `legenda_documento_dados/info/liberar`, `legenda_documento_ativo`.
- Behaviour:
  - One `LegRef *cleanRef` created lazily when `legref_disponivel()`; `legref_pedir(cleanRef, video_url_atual(), sessao, "", NULL, 0, &{12 MB, 6000, 8})` when `cleanstream_quer_local()` and 5 s after start (0 s when any item starts before 600000 ms); never for `xtream_url_limitada` URLs; `legref_pausar(cleanRef, scrubbing || bufferando || folga < 8 s)` every frame beside `legsync_passo`; `legref_tomar` when `LEGREF_PRONTO` → `cleanstream_local(falas, n, "embedded")`.
  - Fallback when the read ends without a document (or `!legref_disponivel()`): the shown subtitle once AutoSync accepted it (`legsync` reports synced; else not used), its document's line times plus the viewer's subtitle delay → `cleanstream_local(..., "subtitle")`; re-sent when the subtitle or delay changes.
  - Copy key: FNV-1a 64 hex of `"<imdb>:<t>:<e>|<file name>|<size>"` from the playing stream's add-on hints when known, else of the URL without its query; only the hash leaves the player.
  - `cleanstream_duracao` when `duracaoReal` becomes 1.
  - Escala per item: 1.0 when placed, else as in stage 1.
  - Note when `cleanstream_alinhado` advances with moved >= 1000: `player_toast(i18n("Tempos dos pulos alinhados com esta versão do filme"), 3500u)`; English "Skip times lined up with this version of the film", Arabic "تمت مطابقة أوقات التخطي مع هذه النسخة من الفيلم".
  - Log `cleanstream_relato` with `SDL_Log` once per placement.
  - `cleanParar` cancels the read (`legref_cancelar`).
- [ ] **Step 1:** Add the language entry with `tools/idiomas.py` (`--sincronizar`, then check). 
- [ ] **Step 2:** Implement in `player.c`.
- [ ] **Step 3:** Verify: `cc -fsyntax-only $(sdl2-config --cflags) -Isrc src/player.c`; `bash tests/cleanregras.sh tests/cleanstream.sh tests/cleanalinhar.sh tests/intro.sh tests/i18n.sh`; `python3 tools/idiomas.py`.
- [ ] **Step 4:** Commit "Nuvio Clean stage 2a: read this copy's subtitle times in the player".

### Task 6: Build and hand-over

- [ ] Add `src/cleanalinhar.c` to the Android build source list if sources are listed explicitly (check `android/app/src/main/cpp/CMakeLists.txt`), and to any other build lists that compile `cleanregras.c`.
- [ ] Push `nuvio-clean`, dispatch `build-legacy.yml` (ref nuvio-clean), wait, check the release has both APK names.
- [ ] Update `docs/nuvio-clean/BUILD.md` with stage 2a's behaviour in two lines.
- [ ] Tell the owner what to check on Troy.

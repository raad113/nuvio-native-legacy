# Stage 1: skipping and muting from the skip server, Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Films in Nuvio Clean Legacy skip flagged scenes (children's profiles by themselves, others with a card) and mute marked swear words, from the owner's skip server.

**Architecture:** A pure-C rules unit (`src/cleanregras.c`) holds every decision and is unit-tested; a fetch unit (`src/cleanstream.c`, modelled on `src/intro.c`: background thread, generation counter, injectable fetcher) loads and saves skip lists; `src/player.c` asks it on title start and consults the rules each frame, drawing the card like the intro "Pular" pill.

**Tech Stack:** C99, SDL2/GLES2 app code, `js.h` JSON reader, `rede_pedir`, pthreads; tests compiled with `cc` from `tests/*.sh`.

**Spec:** `docs/superpowers/specs/2026-12-17-stage1-skips-design.md`

## Global Constraints

- Branch `nuvio-clean`; builds through the `build-legacy.yml` workflow in `raad113/nuviotv-clean`.
- The server address never appears in this fork: build key `NUVIO_CLEANSTREAM_URL` -> `-DNV_CLEANSTREAM_URL`; the workflow reads it from `app/src/main/java/com/nuvio/tv/core/cleanstream/CleanStream.kt` (`DEFAULT_SERVER_URL`) of `raad113/nuviotv-clean` without printing it, and masks it.
- Request `GET <url>/api/skips/<id>?pending=1&config=<urlencoded {"nudity":"high","sex":"high","violence":"medium","language":"high","drugs":"off","fear":"off"}>`; id `tt\d+` or `tt\d+:<season>:<episode>` (IMDb numbering, `epT`/`epE`).
- Margin 1000 ms before; active until end + 1000 − 300 ms; skip lands at end + 1000 + 50 ms.
- Frame-rate ratios 23.976/25, 25/23.976, 24/25, 25/24, tolerance 0.3 %.
- Saved lists: per id and filter text, newest 300, in the app's data folder.
- Offline with nothing saved: retry about every 60 s for 9 minutes; a children's profile pauses once until Play.
- Texts are Portuguese keys in code, English in `src/idioma_tab.h`, Arabic in `src/idioma_ar.h`, other languages empty (the runtime falls back to English); `python3 tools/idiomas.py` must pass.
- Mute restores the volume that was set before it.

## Review Focus

- A title with no IMDb id (live TV, addon-only ids): no request, nothing skipped, no error note.
- A scene that runs to the film's end: the skip target is clamped to the duration minus 1 s, never past it.
- Seeking backwards into a scene the adult chose "Don't skip": the card doesn't come back for that same scene in this playback.
- Muting while the user changes the volume or a Dolby Vision screen sets it: the restore uses the latest level set outside the mute.
- Switching profile or title during a fetch: a late answer for the old title is dropped (generation counter).

---

### Task 1: The rules (pure C, tested)

**Files:**
- Create: `src/cleanregras.h`, `src/cleanregras.c`, `tests/cleanregras.c`, `tests/cleanregras.sh`

**Interfaces:**
- Produces:
  - `typedef struct { long ini_ms, fim_ms; int audio; int confirmada; int disputada; int criancas; char categoria[16], severidade[8]; long dur_ms; } CleanItem;`
  - `int clean_extrair(const char *json, CleanItem *out, int max);` — reads `skips` (confirmada=1) and `pending` (0); drops items with start < 0 or end <= start; `channel`=="audio" -> audio=1; `forChildren` default 1; sorted by start; returns count, -1 on unreadable JSON.
  - `double clean_escala(double dur_copia_s, double dur_marcada_s);` — the ratio when the two lengths differ by one of the frame-rate ratios (dur_copia/dur_marcada within 0.3 %), else 1.0; 1.0 when either is 0.
  - `int clean_cena_ativa(const CleanItem *v, int n, long pos_ms, double escala, int infantil, long dur_ms, long *destino_ms);` — index of the scene to act on at pos (non-audio items; infantil: all except pending with criancas==0; adult: all except disputed), -1 if none; `destino_ms` = landing point chained past overlapping/touching scenes, clamped to dur_ms − 1000 when dur_ms > 0.
  - `int clean_mudo_ativo(const CleanItem *v, int n, long pos_ms, double escala);` — 1 when an audio item is active.

- [ ] **Step 1: Write the failing tests** `tests/cleanregras.c` (assert macro like `tests/intro.c`):
  - `extrai_skips_e_pending`: JSON with 1 skip (2000–5000, both) and 2 pending (audio 9000–9500; scene 20000–25000 forChildren false, disputed true) -> 3 items, confirmada 1/0/0, audio 0/1/0, criancas 1/1/0, disputada 0/0/1.
  - `json_ruim`: `"oops"` -> -1; `{}` -> 0.
  - `margem`: scene 10000–20000: active at 9000 (start − 1 s), not at 8999; active at 20699, not at 20700; destino 21050.
  - `encadeia`: scenes 10000–20000 and 21000–30000 -> destino 31050.
  - `fim_do_filme`: scene 100000–200000, dur 199000 -> destino 198000.
  - `infantil_e_adulto`: pending scene criancas 0 -> -1 for infantil, index for adult; disputed scene -> index for infantil, -1 for adult.
  - `mudo`: audio 5000–5500 active at 4000 and 5199, not at 5200; scenes don't mute.
  - `escala_quadros`: clean_escala(7200*25/23.976, 7200) ≈ 25/23.976; clean_escala(7200, 7300) == 1.0; clean_escala(0, 7200) == 1.0; with escala 25/23.976 a scene at 100000 starts at ≈104271 (−1 s margin applied after scaling).
- [ ] **Step 2: Run** `bash tests/cleanregras.sh` → fails to compile (no `src/cleanregras.c`).
- [ ] **Step 3: Implement** `src/cleanregras.c` with `js_array`/`js_prox`/`js_fim`/`js_num`/`js_texto`/`js_bruto` (booleans read with `js_bruto` == "true"/"false").
- [ ] **Step 4: Run** `bash tests/cleanregras.sh` → all pass; also with `SANITIZE=1`.
- [ ] **Step 5: Commit.**

### Task 2: Fetching, saving and offline (with the server address as a build key)

**Files:**
- Create: `src/cleanstream.h`, `src/cleanstream.c`, `tests/cleanstream.c`, `tests/cleanstream.sh`
- Modify: `tools/env.sh` (key `NUVIO_CLEANSTREAM_URL` -> `NV_CLEANSTREAM_URL`, optional), `android/app/src/main/cpp/CMakeLists.txt` only if keys are listed there by name
- Modify (nuviotv-clean): `.github/workflows/build-legacy.yml` (Keys step appends `NUVIO_CLEANSTREAM_URL=<value of DEFAULT_SERVER_URL>` read with `sed` from the checked-out nuviotv-clean file, masked; never echoed)

**Interfaces:**
- Consumes: Task 1 `CleanItem`, `clean_extrair`.
- Produces:
  - `int cleanstream_montar_url(char *url, size_t n, const char *base, const char *imdb, int t, int e);` — 0 for an id that isn't `tt\d+` or base empty.
  - `void cleanstream_pedir(const char *imdb, int t, int e);` (background; bumps generation) and `void cleanstream_desligar(void);`
  - `int cleanstream_itens(CleanItem *out, int max, int *estado);` copy of the current list; estado: `CLEAN_NADA`, `CLEAN_CARREGANDO`, `CLEAN_OK`, `CLEAN_SALVO` (offline, saved list), `CLEAN_FALHOU` (offline, nothing saved; still retrying), `CLEAN_SEM_SERVIDOR` (no build key).
  - `int cleanstream_ligado(void);` / `void cleanstream_definir_ligado(int);` (setting, saved in the data folder, default on)
  - `void cleanstream_definir_buscador(int (*f)(const char *url, char **corpo, int *status));` (tests)
- [ ] **Step 1: Failing tests** `tests/cleanstream.c` with a fake fetcher: URL built for `tt0111161` and `tt0944947:1:2` (config text url-encoded), none for `kitsu:1`; 200 -> CLEAN_OK with items; 404 -> CLEAN_OK with 0 items; 500 after a saved 200 -> CLEAN_SALVO with the saved items; 500 with nothing saved -> CLEAN_FALHOU; a late answer after `cleanstream_pedir` of another title is dropped.
- [ ] **Step 2: Run** `bash tests/cleanstream.sh` → fails.
- [ ] **Step 3: Implement** (model: `intro.c` thread + `geracao` + `buscarPrazo`, 12 s; saved files `cleanstream-salvos/<hash>.json` with an index trimmed to 300; retry every 60 s for 9 min while CLEAN_FALHOU).
- [ ] **Step 4: Run** both test scripts → pass.
- [ ] **Step 5: Commit** (fork) and commit the workflow change (nuviotv-clean, `[skip ci]`).

### Task 3: In the player

**Files:**
- Modify: `src/player.c` (title start next to `intro_pedir_ids`; per-frame check next to `desenharAcoesEpisodio`; keys next to `skipFoco`; close on title end next to `intro_desligar`)
- Modify: `src/idioma_tab.h`, `src/idioma_ar.h` (+ empty rows in the other 28 via `python3 tools/idiomas.py --sincronizar`)

**Interfaces:**
- Consumes: Task 1 `clean_cena_ativa`, `clean_mudo_ativo`, `clean_escala`; Task 2 `cleanstream_pedir`, `cleanstream_itens`, `cleanstream_ligado`, `cleanstream_desligar`; `perfil_infantil_ativo()`, `video_buscar`, `video_volume`, `video_pausar`, `player_toast`.

- [ ] **Step 1:** Title start: `cleanstream_pedir(c->imdb, epT, epE)` (films t=e=0) when `cleanstream_ligado()`.
- [ ] **Step 2:** Each frame (only when `skipDisponivel()`): scale from `video_duracao()` and the items' `dur_ms`; children's profile: active scene -> `video_buscar(destino)` + `player_toast("Pulou uma cena", 2500)`; adults: active scene not dismissed -> the card "Pular · Não pular · ✕" bottom right (pill style of `desenharAcoesEpisodioCorpo`, focus on Pular, Left/Right move, OK presses, Back closes); "Não pular"/✕ remember the scene index for this playback.
- [ ] **Step 3:** Mutes: `clean_mudo_ativo` -> `video_volume(0)` once, remembering the last level set outside the mute (wrap `video_volume` calls from elsewhere through a small setter in player.c), restore on leaving.
- [ ] **Step 4:** States: CLEAN_SALVO -> toast "Offline · usando os pulos salvos nesta TV" once; CLEAN_FALHOU -> toast "Não foi possível carregar os pulos: as cenas não serão puladas" once, and on a children's profile `video_pausar(1)` once until Play.
- [ ] **Step 5:** Texts in the language table (English and Arabic), `python3 tools/idiomas.py` passes; `bash tests/cleanregras.sh`, `bash tests/cleanstream.sh`, and the existing `bash tests/intro.sh` pass.
- [ ] **Step 6: Commit.**

### Task 4: Settings row

**Files:**
- Modify: the Playback settings scene (`src/ajustes_ux_cenas_reproducao.inc`, next to the intro auto-skip row) and the language files.

- [ ] **Step 1:** Row "Nuvio Clean" with a switch bound to `cleanstream_ligado`/`cleanstream_definir_ligado`; subtitle "Pula cenas marcadas e silencia palavrões, com os dados do servidor do Nuvio Clean."; with `CLEAN_SEM_SERVIDOR`: "Indisponível nesta versão".
- [ ] **Step 2:** Texts in English and Arabic; `python3 tools/idiomas.py` passes; settings tests that exist for that scene pass (`ls tests | grep ajustes`).
- [ ] **Step 3: Commit.**

### Task 5: Build and try on the TV

- [ ] **Step 1:** Push `nuvio-clean`; dispatch `build-legacy.yml`; fix until green; release `v3.x.y` with both APKs.
- [ ] **Step 2:** The owner updates (Downloader 8453195 or the in-app update) and tries a film with confirmed scenes: children's profile skips with the note, adult profile gets the card, marked words are silent, the switch off stops it all. A film with no data plays normally.

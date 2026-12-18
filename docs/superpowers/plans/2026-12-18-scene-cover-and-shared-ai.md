# Scene Cover and Shared AI Scenes Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Cover kissing, nudity and sex scenes that other TVs' AI found (the server's `aiScenes`) with cover C, the soft blurred backdrop, on every platform, with no AI on this TV.

**Architecture:** `cleanregras` learns AI items and which of them to cover or skip; `cleanstream` reads `aiScenes` with the skip list, places them on this copy with the stage 2a rules and reports "Not a scene"; `player.c` draws the cover, lowers the sound and shows the adults' card. The on-TV AI is a later plan.

**Tech Stack:** C11, SDL2, GLES2 (`gfx_desfocado`), pthreads; tests are plain C programs run by `tests/*.sh` on Linux.

**Spec:** `docs/superpowers/specs/2026-12-18-legacy-scene-cover-and-ai-design.md`

## Global Constraints

- Cover C: the title's backdrop (`artehero_url(c)`), blurred (`gfx_desfocado`), dimmed; else the poster; else plain dark. A line "A kissing scene · back in 12 s" (seconds left, rounded up) and the subtitle drawn on top. The film keeps playing underneath.
- Sound while covered: kissing unchanged; nudity and sex at 25 % of the viewer's volume. A word mute (silence) wins over the 25 %.
- Shared AI scenes: adults cover every kind (kissing, nudity, sex); children skip kissing and sex and cover nudity. Same margins as skips (`CLEAN_MARGEM_MS` 1000 before, until end + 1000 - 300).
- Placement: like stage 2a fingerprint items (fingerprint, else frame rate); an AI scene that is neither placed is kept only when this copy's length and the marked copy's length differ by at most 1500 ms, else left out. Before the first placement round no AI scene is used.
- Adults' card while covered: "Hidden · ✗ Not a scene · ✕" (same keys as the scene card: Left/Right, OK, Back closes). "Not a scene" uncovers that scene for this playback and sends `POST <server>/api/ai-scenes/<id>/wrong` with `{"refId","startMs","endMs"}` in the SERVER's times. Children: no card.
- Texts in Portuguese source with English and Arabic via `idioma_tab.h` / `idioma_ar.h` (`tools/idiomas.py`). No link, server address or subtitle address in logs or the sync report.
- Out of this plan: a "Hide" choice for the skip data's own scenes (comes with stage 3's per-kind Skip / Ask / Allow), the on-TV AI, Legacy's device proof.

## Review Focus

1. A shared AI scene that overlaps a skip-data scene: the skip (or the scene card) wins; never both a skip and a cover at the same moment — test in Task 1 (`ia_sob_cena`).
2. The viewer seeks into the middle of a covered scene: the cover shows at once, and the seconds left count from the real position — test in Task 1 (`ia_meio`).
3. "Not a scene" pressed twice or on a scene that the next placement round moved: the report is sent once, with the server's own times — test in Task 2 (`ia_errada_uma_vez`).
4. Title changes while a report is being sent: no crash, no report for the new title — test in Task 2 (`ia_errada_titulo_novo`).
5. The cover is up and the scene ends while the controls are open: the cover and the lowered sound go away at the scene's end and the volume returns to the viewer's — checked in Task 3's TV steps.

---

### Task 1: AI items and their rules

**Files:**
- Modify: `src/cleanregras.h`, `src/cleanregras.c`
- Test: `tests/cleanregras.c` (run by `tests/cleanregras.sh`)

**Interfaces:**
- Produces: in `CleanItem`, `int ia;` (1 = shared AI scene) and `long srv_ini, srv_fim;` (the server's times, kept through placement; set by `clean_extrair` for every item). For AI items `categoria` holds the kind: `"kissing"`, `"nudity"` or `"sex"`.
- Produces: `int clean_ia_extrair(const char *json, CleanItem *out, int max);` reads `aiScenes` (`[{refId,startMs,endMs,kind}]`), only valid refIds and the three kinds, sorted by start; returns how many.
- Produces: `int clean_coberta(const CleanItem *v, int n, long pos_ms, int infantil, const unsigned char *dispensada, long *fim_ms);` index of the AI scene to cover at `pos_ms` (adults: any kind; children: nudity only), skipping `dispensada[i]` and any position where `clean_cena_ativa` would act; `*fim_ms` = its end with the margin. -1 = none.
- Changes: `clean_cena_ativa` treats AI items as scenes only on children's profiles and only for kissing and sex; adults never get an AI item from it.

- [ ] **Step 1: Write the failing tests** in `tests/cleanregras.c`: `ia_ler` (two valid, one bad refId, one kind "violence" dropped; sorted), `ia_adulto_cobre` (adult, nudity at 100–110 s: `clean_coberta` at 100 s returns it, `clean_cena_ativa` returns -1), `ia_crianca` (child: kissing skipped by `clean_cena_ativa` with destino = end + 1 s + 50 ms; nudity covered, not skipped), `ia_sob_cena` (skip-data scene 100–110 s and AI nudity 105–120 s: at 106 s `clean_coberta` = -1), `ia_meio` (pos 115 s inside AI 100–120 s: covered, `*fim_ms` = 120000 + 1000 - 300), `ia_dispensada` (dispensada[i] = 1: -1).
- [ ] **Step 2:** `set -o pipefail; bash tests/cleanregras.sh` fails (functions missing).
- [ ] **Step 3:** Implement in `src/cleanregras.c`.
- [ ] **Step 4:** `bash tests/cleanregras.sh` and `SANITIZE=1 bash tests/cleanregras.sh` pass; `bash tests/cleanstream.sh` still passes.
- [ ] **Step 5:** Commit "Shared AI scenes: reading and cover rules".

### Task 2: Shared AI scenes in the skip list, placement and "Not a scene"

**Files:**
- Modify: `src/cleanstream.h`, `src/cleanstream.c`
- Test: `tests/cleanstream.c`

**Interfaces:**
- Consumes: `clean_ia_extrair`, `CleanItem.ia/srv_ini/srv_fim` (Task 1); `clean_posicionar_dlg` (stage 2b).
- Produces: AI items appended to the list `cleanstream_itens` returns (after the skip data's items), only after a placement round, with this copy's times; unplaced ones left out by the 1500 ms rule (the marked copy's length is the fetched ref's `dur_ms`).
- Produces: `void cleanstream_ia_errada(const CleanItem *it);` sends the report once per scene and title on a worker thread (by `srv_ini`/`srv_fim`/`ref_id`), through a test hook `void cleanstream_definir_envio(int (*f)(const char *url, const char *corpo));` (app default: `rede_pedir` POST, JSON, 12 s).
- Produces: a sync report line "Shared AI scenes: N (placed M, left out K)".

- [ ] **Step 1: Write the failing tests:** `ia_posicionadas` (skip list with one fingerprint scene + two aiScenes on the same ref; local = marked + 30 s: both AI items come back moved by +30 s with `ia == 1`, report has "Shared AI scenes: 2"), `ia_sem_lugar` (aiScene on a ref that 404s, lengths 10 s apart: left out; within 1.5 s: kept as is), `ia_errada_uma_vez` (two calls for the same item: one POST, URL ends `/api/ai-scenes/tt0332452/wrong`, body has the server's times, not the placed ones), `ia_errada_titulo_novo` (call, then `cleanstream_pedir` another title at once: no crash; the stand-in sees at most the one POST for the old title).
- [ ] **Step 2:** `set -o pipefail; bash tests/cleanstream.sh` fails.
- [ ] **Step 3:** Implement in `src/cleanstream.c`.
- [ ] **Step 4:** `bash tests/cleanstream.sh`, `SANITIZE=1 bash tests/cleanstream.sh` pass; a TSan run shows no race inside `src/`.
- [ ] **Step 5:** Commit "Shared AI scenes in the skip list, placed on this copy".

### Task 3: Cover C, sound and the adults' card

**Files:**
- Modify: `src/player.c` (NUVIO CLEAN section), `src/idioma_tab.h`, `src/idioma_ar.h` (+ `python3 tools/idiomas.py --sincronizar`)

**Interfaces:**
- Consumes: `clean_coberta`, `cleanstream_ia_errada` (Tasks 1–2).
- Produces (in player.c): `static void cleanCobrir(void)` called every frame from `cleanQuadro`, and `static void cleanDesenharCobertura(void)` drawn after the video and before the subtitle line.

- [ ] **Step 1:** In `cleanQuadro`, after the scene logic: `c = clean_coberta(...)` with the player's own `cleanDispensadaIa[]`; remember the covered index and `fim_ms`.
- [ ] **Step 2:** Draw the cover: `tex_obter_larg(artehero_url(item()), 480)` → `gfx_desfocado` (as `player_fundo_fora_do_furo` does), veil 0.55 black; no backdrop: the poster (`item()->poster`); neither: `gfx_cor` (0.05, 0.06, 0.08). Centred line in `TXT_HERO_META`: `i18n("Uma cena de beijo · volta em %d s")` / `"...de nudez..."` / `"...de sexo..."` with ceil((fim - pos) / 1000).
- [ ] **Step 3:** Sound: while a nudity or sex scene is covered and no word mute is on, `video_volume(cleanVolEspectador() * 25 / 100)`, re-applied when the viewer's volume changes; back to `cleanVolEspectador()` when the cover ends (and in `cleanZerar`).
- [ ] **Step 4:** Adults' card (reuse the scene card's look and keys): "Escondida · ✗ Não é cena · ✕". "Não é cena" sets `cleanDispensadaIa[c] = 1`, calls `cleanstream_ia_errada(&cleanItens[c])`, toast "Obrigado"; ✕ and Back close the card only. `[nuvioclean] cover <kind> <start>-<end> (shared AI)` once per scene in the log.
- [ ] **Step 5:** Texts: add the four Portuguese keys with English ("A kissing scene · back in %d s", "A nudity scene · back in %d s", "A sex scene · back in %d s", "Hidden", "Not a scene") and Arabic; `python3 tools/idiomas.py` reports ok.
- [ ] **Step 6:** Verify: `cc -fsyntax-only -Wall -Isrc $(sdl2-config --cflags) -DNV_VERSAO=\"t\" src/player.c` has no errors; all `tests/clean*.sh` pass; commit "Cover C for shared AI scenes".

### Task 4: Build and hand-over

- [ ] Push, dispatch `build-legacy.yml`, wait, check the release has both APKs.
- [ ] Tell the owner what to check: a title with shared AI scenes (from the admin page) shows the blurred backdrop with the line and subtitles, nudity/sex quieter, kissing normal; "Not a scene" uncovers and the scene disappears for everyone after an editor's or two TVs' reports; children's profile skips kissing/sex; the sync report's "Shared AI scenes" line.

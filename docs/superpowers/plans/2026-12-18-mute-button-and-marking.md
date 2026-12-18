# Mute Button and Marking Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Bring Nuvio Clean's player mute button and "mark a missed scene" to Legacy, working the same way (the owner's request, 18/12/2026: "add the mute button and marking first, then start with the AI").

**Architecture:** `cleanstream` builds and sends the mark (`POST /api/contribute/<id>`) with this copy's fingerprint and file name, then reloads the skip list; `player.c` adds the mute action to the transport row and the hold-OK marking flow (tag, chooser card, 10 s default).

**Tech Stack:** C11, SDL2, GLES2; tests are plain C programs under `tests/`.

**Spec (short design, agreed in chat):** behaviour copied from Nuvio Clean (`PlayerRuntimeControllerCleanStream.kt`: `toggleCleanStreamMark`, `chooseCleanStreamMark`, `CleanStreamMarkKind`; CLAUDE.md "Marking a missed scene", "Mute button").

## Global Constraints

- Mute button: in the player's button row after Sources, on adults' profiles only (not `perfil_infantil_ativo()`), only while Nuvio Clean is on and a title is playing. Pressing it switches all word muting off for this title (skip-data words and subtitle words); the icon turns amber (`pl_volume-x`) and a toast says "Muting off for this film"; pressing again turns it on ("Muting on"). Every new title starts with muting on. Log: `[nuvioclean] muting switched off with the mute button` / `on`.
- Marking: with the controls hidden, **hold OK** (key repeats for 700 ms) to start: a red "● Marking m:ss" tag top left; the film keeps playing (if the first press paused it, playback resumes). **Press OK** to end. Then a card: Kissing · Nudity · Sex · Violence · Language · Cancel (Left/Right, OK; Back = Cancel). No choice in 10 s = Kissing. Under 1 s: "Too short, nothing saved." Kinds as Nuvio Clean: kissing `sex`/`low`, nudity `nudity`/`medium`, sex `sex`/`high`, violence `violence`/`medium`, language `language`/`medium` channel `audio`; others channel `both`; comment "<Kind> (marked on TV)"; contributor `nuvio-clean-legacy`.
- Sent times are this copy's playback times; `ref` = this copy's lines (`{kind: "embedded"|"subtitle", durationMs, cues}`) only with ≥ 50 lines; `copy` = `{name}` from the file name of the link (no query, no link). Toasts: "Shared ✓ It now applies for everyone. Thank you!" (status approved), "Shared ✓ It applies for you now, and for everyone once confirmed." (else), "Could not share the scene. Check the internet connection." (failure). After a share the skip list is fetched again, keeping this copy's lines and the English subtitle.
- No link, server address or subtitle address in logs. Texts in Portuguese source with English and Arabic.

## Review Focus

1. OK held while the scene card or the cover card is on screen: the card's buttons work as before; holding does not start marking.
2. Marking started, then the viewer leaves the film or the title changes: nothing is sent, no tag stays on screen.
3. A share whose answer arrives after the title changed: no reload of the new title's list from the old answer.
4. The mute button pressed during a muted word: the sound comes back at once.
5. Children's profile: no mute button, and holding OK does not start marking.

---

### Task 1: Sending a mark (cleanstream)

**Files:** Modify `src/cleanstream.h`, `src/cleanstream.c`; Test `tests/cleanstream.c`.

**Interfaces — Produces:**
- `int clean_marca_json(char *dst, size_t n, long ini_ms, long fim_ms, const char *categoria, const char *severidade, const char *canal, const char *comentario, const CleanFala *falas, int nfalas, const char *fonte, long dur_ms, const char *copia);` (in cleanstream.c, declared in the header) — the request body; returns bytes or -1 when it does not fit.
- `void cleanstream_marcar(long ini_ms, long fim_ms, const char *categoria, const char *severidade, const char *canal, const char *comentario, const char *copia);` — worker POST to `<base>/api/contribute/<id>` (id as in the skip URL); uses this copy's lines kept by `cleanstream_local`.
- `int cleanstream_marca_resultado(void);` — once per answer: 0 none yet, 1 shared (pending), 2 approved, -1 failed; reading clears it.
- After a successful answer for the current title, the skip list is fetched again (same generation, lists kept).

- [ ] Tests `marca_json` (body has startMs/endMs/category/severity/channel/comment/contributor, `ref` with kind "embedded" and 60 cues when given 60 lines, no `ref` with 10 lines, `copy` name), `marca_envia` (stand-in POST sees `/api/contribute/tt0332452`, answer `{"status":"approved"}` gives resultado 2 then 0, list fetched again), `marca_titulo_novo` (answer after another title: resultado stays 0, no reload). Watch them fail; implement; pass with SANITIZE=1; commit "Marks sent from the TV".

### Task 2: Mute button

**Files:** Modify `src/player.c`, `src/idioma_tab.h`, `src/idioma_ar.h`; icons `deploy/app/art/icones/pl_volume-2.png`, `pl_volume-x.png` (+ their SVGs in `deploy/app/art/icones/player/`).

- [ ] `PLR_MUDO` before `PLR_NBTNS`; in `transporteAcoes` after `PLR_FONTES` when `cleanChave[0] && cleanstream_ligado() && !perfil_infantil_ativo() && !ehCanal()`; icon `pl_volume-2` / `pl_volume-x` (amber when off: tint 0xF5B041 where the row draws the icon), label "Palavrões"; `ativarBotao` toggles `cleanMudoDesligado` (reset in `cleanIniciar`), toast, log line; in `cleanQuadro` word mutes (items and subtitle) count only when `!cleanMudoDesligado`, and turning it off calls `cleanSom(0)` at once.
- [ ] Verify: player.c syntax check, `python3 tools/idiomas.py` ok; commit "Mute button in the player".

### Task 3: Marking from the remote

**Files:** Modify `src/player.c`, `src/idioma_tab.h`, `src/idioma_ar.h`.

- [ ] Hold detection in `player_evento` before `cleanTecla`: a first OK keydown with the controls hidden (no card, no cover card, adult, Nuvio Clean on, not a channel) stores `cleanOkDesde`; repeats under 700 ms are swallowed; at 700 ms marking starts (resume playback if paused, hide controls); `SDL_KEYUP` of OK clears `cleanOkDesde`.
- [ ] While marking: OK ends (→ chooser), Back cancels marking ("Cancelled. Nothing was shared."); the red tag "● Marcando m:ss" drawn top left in the OSD layer.
- [ ] Chooser card (same look as the scene card): 6 buttons, Left/Right, OK, Back = Cancel, 10 s default Kissing with the seconds shown on the Kissing button; calls `cleanstream_marcar` with this copy's times and the file name; `cleanQuadro` polls `cleanstream_marca_resultado` and shows the toasts.
- [ ] Title change, leaving the player (`cleanIniciar`, `cleanParar`) clear the marking state.
- [ ] Verify: syntax, all `tests/clean*.sh`, idiomas; commit "Marking a missed scene from the remote".

### Task 4: Build and hand-over

- [ ] Push, dispatch `build-legacy.yml`, check the release; final whole-branch review (opus) and one fix pass; tell the owner how to use both.

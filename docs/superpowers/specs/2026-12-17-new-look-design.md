# New look: Nuvio Clean logo, opening animation and PIN wheel (Nuvio Clean Legacy)

**Changed 17 December 2026 (the owner):** the original legacy logo, launcher icon and banner
stay the default; Nuvio Clean's logo is a choice in Appearance > Logo do app.

## Why

The owner wants the legacy fork to look like Nuvio Clean: the same logo, the same opening
animation with its sound, and the round PIN wheel the owner designed. All three already exist
in Nuvio Clean on Reshaped (`raad113/nuviotv-clean`); the owner approved copying them as
closely as the legacy app can draw them (17 December 2026).

## Goals

### 1. Logo
- Android launcher icon (`android/app/src/main/res/mipmap-nodpi/ic_launcher.png`) and TV
  banner (`drawable-nodpi/banner.png`) become Nuvio Clean's
  (`app/src/main/res/mipmap-*/ic_launcher.png`, `drawable-nodpi/tv_banner.png` in
  nuviotv-clean; largest size, scaled as the existing files are). The supporter icon aliases
  (`src/iconeapp.c`, manifest activity-aliases) stay as they are; the default "Original" alias
  shows the Nuvio Clean icon.
- In-app logo: a third choice **Nuvio Clean** in Appearance > "Logo do app"
  (`LOGO_NUVIOCLEAN = 2`, `LOGO_N = 3`, `V_LOGO_APP` gets a third value), and it is the
  default for new installs and for TVs that never changed the setting. Art files
  `deploy/app/art/marcas/logo-nuvioclean-simbolo.png`, `-marca.png`, `-horizontal.png`, made
  from nuviotv-clean's `app_logo_mark.png` and `app_logo_wordmark.png` (mark alone; mark over
  "nuvio clean"; mark beside it). `logoapp_marca` draws the Nuvio Clean mark on the sign-in,
  profile and "preparing" screens when it is chosen.
- Settings are append-only: no existing enum value or saved value changes meaning.

### 2. Opening animation
- Port of `CleanStreamOpeningIntro.kt` (330 lines) drawn with the legacy `gfx`/`txt` layer,
  same timeline (3.45 s total), colours and shapes:
  - 0.00-0.45 s night-blue stage (`#0A111B`/`#121A28`) and teal glow (`#248795`) fade up;
  - 0.20-1.05 s the play mark's outline traces round in light (the same polyline as the
    Kotlin `markPath`, drawn as a chain of small glowing round dots up to the progress, since
    `gfx` has no path stroking);
  - 1.00-1.45 s it fills (green `#3FE08A` to teal `#2BB5B8`, the mark texture from the logo
    art), the white play arrow pops in, a soft flash;
  - 1.25-1.90 s "nuvio" and "clean" rise under it;
  - 1.80-2.50 s a light flare sweeps across (a rotated soft rectangle, `gfx_girar`);
  - 1.90-2.30 s "Made with ♥ by Raad" at the bottom (Arabic "صُنع بـ ♥ بواسطة رعد" when the app
    language is Arabic); always laid out left to right;
  - 2.75-3.45 s everything zooms towards the viewer and fades (`gfx_transformar`); Home is
    already drawn underneath.
- It **replaces** the legacy opening (`src/abertura.c`) while "Nuvio Clean" opening is on;
  `abertura_*` keeps its API so `main.c` changes little. Home builds underneath from the first
  frame as today.
- **When:** each time the app comes to the screen: a fresh start, and back from another app
  or the TV's home screen (`SDL_APP_DIDENTERFOREGROUND`). Not after something the app opened
  itself (the updater's installer, a browser for sign-in, an outside player): the Android host
  marks those launches, the same rule as Nuvio Clean's `CleanStreamOpening.onOwnLaunch`
  (counts when the app is covered within 10 s of the launch). Not when the screen is only
  redrawn for a language change.
- **Skip:** any key or tap skips it; the key that skips is used up (its key-up too), so
  nothing else reacts to it.
- **Sound:** Shimmer (`nuvio_clean_opening.ogg`, default) or Chime
  (`nuvio_clean_welcome.ogg`) or Off, copied from nuviotv-clean `res/raw/`; played on Android
  through the Kotlin host (`SoundPool` or `MediaPlayer`, via a new JNI call), starting with the
  animation. LG, Samsung and web builds: no sound (the call is a no-op there).
- **Settings** (whole TV, under Appearance next to the logo): "Abertura Nuvio Clean"
  On/Off (default On; turning it on plays it once as a preview) and "Som da abertura":
  Shimmer / Chime / Off (default Shimmer). English and Arabic texts through the language
  files. The legacy "Abertura" style setting stays for when the Nuvio Clean opening is off.

### 3. PIN wheel
- Replaces the 3x4 keypad on the profile PIN screen (`src/perfilsel.c`, the `PS_PIN_*`
  section) with the round "remote dial" (look A, Nuvio Clean's `ProfileSelectionScreen.kt`
  PIN dial):
  - the code boxes are plain white lines and dots (no ring, no cross-fade);
  - the dial shows one row at a time: 1 2 3, 4 5 6 or 7 8 9 (0 under 7 8 9); numbers placed
    where they are pressed (left, middle in a centre button, right), row dots beside it;
  - clear glass with a bright rim and white numbers with a soft shadow; posters show through;
  - ▲/▼ change the row, stopping at 1 2 3 and 7 8 9 (no wrapping); ◄ enters the row's left
    number, OK the middle, ► the right; ▼ on the 7 8 9 row enters 0;
  - the wheel stays on its row after a number; nothing shows which number was entered;
  - Back deletes one number; with none entered it closes;
  - after the 4th number the boxes stay filled while the PIN is checked (as today:
    `verificando`), and the screen stays until the app moves on;
  - number keys on the remote still work; touch (`NV_TOUCH_UI`) can tap the numbers and arrows;
  - the dial keeps its space when hidden after the 4th number (no jumping).
- **Film strips behind it** (`PinFilmStripBackdrop.kt`): three strips of posters sliding
  slowly like film in a projector, dimmed. Posters: the skip server's
  `/catalog/movie/cleanstream-discover/genre=<Family|Action (PG-13)|Drama (PG-13)>.json`
  (metas' IMDb ids → `https://images.metahub.space/poster/medium/<id>/img`), mixed, without
  ids on the server's not-for-children list when it is reachable. Loaded once per app session
  in the background, kept in memory; no connection = the strips are left out (plain dark
  background). The same strips sit behind the profile choice screen.

## Settled after the review (builder's calls)

- **Default logo on existing TVs:** ajustes.txt stores every value, so "never changed" can't
  be told from "chose Novo". A one-time switch to Nuvio Clean, guarded by a new version key
  (like `vidroOpacVersaoLocal`), runs once; only the owner's test TVs have this app id since
  16 December. `ajustes_logo_app()` and `logoapp_atual()` accept the new value.
- **Splash colour:** the Android window background colour (`@color/nuvio_abertura`) becomes
  the night blue `#0A111B`, so there is no colour jump before the first frame.
- **The mark:** Kotlin draws `roundedTriangle` with points (0.14,0.08), (0.92,0.50),
  (0.14,0.92), corner radius 0.16·s, traced with `PathMeasure`. The trace is ported from those
  points; the fill uses the Nuvio Clean mark picture (the logo art) fading in, since `gfx` has
  no gradient triangles. Close to the original, as the owner allowed.
- **Sound files:** copied to `android/app/src/main/res/raw/` (new folder).
- **PIN scope:** only the profile PIN in `perfilsel.c`; the administrator PIN (text keyboard)
  stays.
- **Own launches:** every `startActivity`/`startActivityForResult` in `NuvioActivity.kt`,
  `FontImport.kt` and `RegistroDownload.kt` marks an own launch.
- **Catalog address:** the film strips use the same build value `NV_CLEANSTREAM_URL`.

## Non-goals
- Parent PIN for children's profiles, Create Profile's "Add a PIN" step (stage 3).
- Changing the supporter icon gallery.
- Sound on LG/Samsung/web.

## Anti-goals
- The opening must not delay Home: Home loads underneath from the first frame.
- No flicker on the PIN screen: the boxes change at once, the dial keeps its space.
- No server address in code, docs or logs: the catalog base is the same build value as
  stage 1 (`NV_CLEANSTREAM_URL`).
- Don't break the existing logo/opening settings saved on TVs (append-only).

## Approaches considered
- **Draw it in the C layer (chosen):** one implementation for every TV, matches how the
  legacy app draws everything.
- A video file played at start: simpler animation, but the player would start before Home
  and the sound/skip handling would go through the video pipeline; rejected.
- A Kotlin overlay on Android only: LG and Samsung would not get it; rejected.

## Left to the builder
- How the outline trace is drawn (dots, short segments) as long as it reads as a line of
  light tracing the mark.
- Image sizes for the art files and the banner scaling.
- Exact file split (a new `src/cleanabertura.c` and `src/cleanpin.c` are suggested).

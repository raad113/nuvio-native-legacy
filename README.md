<p align="center">
  <img src="docs/assets/clean/banner.jpg" alt="Nuvio Clean Legacy" width="100%">
</p>

<h3 align="center">Movie night for the whole family, without the scenes you'd rather skip.</h3>

<p align="center">
  <a href="https://github.com/raad113/nuvio-native-legacy/releases/latest"><img src="https://img.shields.io/github/v/release/raad113/nuvio-native-legacy?label=latest&color=7c5cff&style=for-the-badge" alt="Latest release"></a>
  <img src="https://img.shields.io/badge/Android%20TV%20%C2%B7%20Google%20TV-supported-3ddc84?style=for-the-badge&logo=androidtv&logoColor=white" alt="Android TV and Google TV">
  <img src="https://img.shields.io/badge/Downloader%20code-8453195-ff8a00?style=for-the-badge" alt="Downloader code 8453195">
</p>

<p align="center">
  <a href="#english"><strong>English</strong></a> &nbsp;·&nbsp; <a href="#arabic"><strong>العربية</strong></a>
</p>

---

<a id="english"></a>

## What it is

**Nuvio Clean Legacy** is a fast, native TV app for movies and series that keeps family viewing
comfortable. It **skips** kissing, nudity and sex scenes, **mutes** swear words, and, new in 3.0, can
**find scenes nobody has marked yet with AI that runs on your TV**. Nothing about what you watch is sent
anywhere as pictures: the AI looks at the screen on the TV itself.

It's built on the light, native core of Nuvio Legacy (C, SDL2 and OpenGL ES), so it stays smooth on
modest TV boxes, and it uses the same skip data as the Nuvio Clean app for Android TV.

<p align="center">
  <img src="docs/assets/clean/guide-nuvio-clean.jpg" alt="The Nuvio Clean chapter of the built-in guide" width="92%">
</p>

## Get it in one minute

1. On your Android TV or Google TV, install **Downloader** from the Play Store.
2. Open it and type the code **`8453195`**.
3. Choose **Install**. That's it: the app updates itself from then on.

> **"App not installed"?** The TV is most likely full, although Android doesn't say so. The app needs about
> **500 MB free**. Open Settings › Storage on the TV, delete an app you don't use, then type the code again.

Prefer the file? Grab `NuvioCleanLegacy.apk` from the
[latest release](https://github.com/raad113/nuvio-native-legacy/releases/latest).

## The clean part

<table>
  <tr>
    <td width="50%"><img src="docs/assets/clean/scene-covered.jpg" alt="A covered scene"></td>
    <td width="50%"><img src="docs/assets/clean/mute-button.jpg" alt="The mute button in the player"></td>
  </tr>
  <tr>
    <td><b>Scenes skipped or covered.</b> Children's profiles skip flagged scenes by themselves. Adults get a
    small card (Skip · Don't skip), and scenes found by AI are covered with the film's own picture, blurred,
    while the film keeps playing underneath.</td>
    <td><b>Swear words muted.</b> Words come from the skip data, from the subtitle on screen, and from an
    English subtitle the app fetches and lines up with your copy. Off by default for adults, always on for
    children, and one button in the player switches it for a single film.</td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/assets/clean/mark-scene.jpg" alt="Marking a missed scene"></td>
    <td width="50%"><img src="docs/assets/clean/player.jpg" alt="Player and subtitles"></td>
  </tr>
  <tr>
    <td><b>Mark what was missed.</b> Hold OK where a scene starts, press OK where it ends, and choose what it
    was. Your mark helps every family that watches the same film.</td>
    <td><b>Timing that fits your copy.</b> Scenes are lined up with the exact version you're playing, using
    its subtitle timing, so a skip lands where it should, even on a different cut or frame rate.</td>
  </tr>
</table>

### AI on your TV <sup>new in 3.0</sup>

Turn on **Settings › Playback › Find scenes with AI on this TV**. About once a second the app looks at the
picture, and when it sees kissing, nudity or sex it covers the screen and lowers the sound until the scene
is over. A small line with the controls tells you what it's doing ("AI: watching · 2 scenes found").

- **Private by design.** No picture ever leaves the TV. The AI (52 MB) is downloaded once and checked file
  by file before it's used.
- **Careful.** A kiss needs three sure pictures and a sex scene two, and bare-skin scenes are double-checked
  for exposed body parts, so a hug or a beach scene isn't covered by mistake.
- **Shared, gently.** Scenes seen on two pictures or more are offered to the editors as hints; they turn the
  good ones into real skips for everyone.
- **Never in the way.** If the film starts to stutter, the AI steps back for that film and keeps what it
  already found.

## The rest of the app

<table>
  <tr>
    <td width="50%"><img src="docs/assets/clean/home.jpg" alt="Home"></td>
    <td width="50%"><img src="docs/assets/clean/title-page.jpg" alt="Title page"></td>
  </tr>
  <tr>
    <td><b>A Home that's yours.</b> Featured titles, Continue watching, your Library as a row, and any folder
    list you like as its own row.</td>
    <td><b>Title pages with everything.</b> Ratings, trailers, cast and studios. A cast member's page lists
    their work newest first, with ratings, a watched tick and their <b>awards and nominations</b>.</td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/assets/clean/profiles.jpg" alt="Profiles"></td>
    <td width="50%"><img src="docs/assets/clean/who-is-watching.jpg" alt="Who's watching"></td>
  </tr>
  <tr>
    <td><b>A profile for everyone.</b> Each profile keeps its own Continue watching and settings, and
    children's profiles always skip and mute.</td>
    <td><b>Who's watching?</b> Pick a profile over a moving wall of film posters, with a PIN for the ones
    that need it.</td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/assets/clean/new-look.jpg" alt="Appearance settings"></td>
    <td width="50%"><img src="docs/assets/clean/screensaver.jpg" alt="Screensaver"></td>
  </tr>
  <tr>
    <td><b>Your look.</b> Solid or glass panels, 18 accent colours (Jade by default), and an opening
    animation with sound.</td>
    <td><b>A screensaver worth leaving on.</b> When the TV sits idle it shows titles from your catalog, a
    clock, or simply dims.</td>
  </tr>
</table>

<p align="center">
  <img src="docs/assets/clean/settings.jpg" alt="Settings" width="80%">
</p>

Also inside: a **Schedule** of upcoming episodes and films with reminders, **Trakt** sync, live TV
(IPTV and Xtream), personal servers (Jellyfin, Emby, Plex), AutoSync for subtitles, and a guide on the TV
that explains every feature in a few minutes.

## Languages

The app speaks **English and Arabic** (and 29 more languages from Nuvio Legacy). Pick it in
**Settings › Languages and subtitles**.

## Questions

- **Does it need an account?** It uses your Nuvio account and add-ons, the same as the official app: sign
  in once and your things are there.
- **Does it come with movies?** No. It's a player: it plays what your own add-ons and services provide (see
  the disclaimer below).
- **Which devices?** Android TV and Google TV today. LG webOS and Samsung Tizen builds of the clean
  features are planned.

---

<a id="arabic"></a>

<div dir="rtl" align="right">

## ما هو؟

**نوفيو كلين ليجاسي** تطبيق تلفزيون سريع وخفيف للأفلام والمسلسلات، صُمم لتبقى المشاهدة العائلية مريحة.
**يتخطّى** مشاهد القُبلات والعري والمشاهد الجنسية، و**يكتم** الألفاظ النابية، ومنذ الإصدار 3.0 أصبح بإمكانه
**اكتشاف المشاهد التي لم يحددها أحد بعد بذكاء اصطناعي يعمل داخل تلفازك**. لا تخرج أي صورة من التلفاز؛
فالذكاء الاصطناعي ينظر إلى الشاشة على الجهاز نفسه.

بُني على نواة «نوفيو ليجاسي» الأصلية الخفيفة (لغة C وSDL2 وOpenGL ES)، لذلك يبقى سلساً حتى على أجهزة
التلفاز المتواضعة، ويستخدم بيانات التخطّي نفسها التي يستخدمها تطبيق نوفيو كلين لأندرويد TV.

## ثبّته في دقيقة واحدة

1. على جهاز أندرويد TV أو Google TV، ثبّت تطبيق **Downloader** من متجر Play.
2. افتحه واكتب الرمز **`8453195`**.
3. اختر **تثبيت**. هذا كل شيء، وبعدها يحدّث التطبيق نفسه بنفسه.

> **ظهرت رسالة «التطبيق ليس مثبتًا»؟** غالباً لا توجد مساحة كافية على التلفاز، لكن أندرويد لا يوضّح ذلك. يحتاج التطبيق
> إلى نحو **500 ميجابايت** فارغة. افتح الإعدادات › التخزين، واحذف تطبيقاً لا تستخدمه، ثم اكتب الرمز مرة أخرى.

تفضّل الملف مباشرة؟ نزّل `NuvioCleanLegacy.apk` من
[أحدث إصدار](https://github.com/raad113/nuvio-native-legacy/releases/latest).

## ميزات المشاهدة النظيفة

- **تخطّي المشاهد أو تغطيتها:** ملفات الأطفال تتخطّى المشاهد المحددة تلقائياً. أما ملفات الكبار فتظهر لها
  بطاقة صغيرة (تخطٍّ · لا تتخطَّ)، والمشاهد التي يكتشفها الذكاء الاصطناعي تُغطّى بصورة الفيلم نفسه
  مموّهة بينما يستمر الفيلم في الخلفية.
- **كتم الألفاظ النابية:** من بيانات التخطّي، ومن الترجمة الظاهرة على الشاشة، ومن ترجمة إنجليزية يجلبها
  التطبيق ويضبط توقيتها على نسختك. مغلق افتراضياً للكبار، ومفعّل دائماً للأطفال، وزر واحد في المشغّل يغيّره
  لفيلم واحد فقط.
- **حدّد ما فاتنا:** اضغط مطوّلاً على OK عند بداية المشهد، ثم OK عند نهايته، واختر نوعه. تحديدك يفيد كل
  عائلة تشاهد الفيلم نفسه.
- **توقيت يناسب نسختك:** تُضبط المشاهد على النسخة التي تشغّلها بالضبط اعتماداً على توقيت ترجمتها، فيقع
  التخطّي في مكانه الصحيح حتى مع نسخة مختلفة.

### الذكاء الاصطناعي على تلفازك <sup>جديد في 3.0</sup>

فعّل **الإعدادات › التشغيل › اكتشاف المشاهد بالذكاء الاصطناعي على هذا التلفاز**. ينظر التطبيق إلى الصورة
مرة كل ثانية تقريباً، وعندما يرى قُبلة أو عرياً أو مشهداً جنسياً يغطي الشاشة ويخفض الصوت حتى ينتهي
المشهد. ويخبرك سطر صغير مع أزرار التحكم بما يفعله («الذكاء الاصطناعي: يراقب · مشهدان»).

- **الخصوصية أولاً:** لا تخرج أي صورة من التلفاز. يُنزَّل الذكاء الاصطناعي (52 ميغابايت) مرة واحدة ويُفحص
  كل ملف قبل استخدامه.
- **دقيق:** القُبلة تحتاج إلى ثلاث صور مؤكدة والمشهد الجنسي إلى صورتين، ومشاهد العري يُعاد فحصها،
  فلا يُغطّى عناق أو مشهد على الشاطئ بالخطأ.
- **مشاركة لطيفة:** المشاهد التي رآها في صورتين أو أكثر تُقترح على المحررين، فيحوّلون الصحيح منها إلى
  تخطٍّ حقيقي للجميع.
- **لا يزعجك:** إذا بدأ الفيلم يتقطع، يتوقف الذكاء الاصطناعي لهذا الفيلم ويحتفظ بما اكتشفه.

## بقية التطبيق

- **واجهة رئيسية تخصّك:** عناوين مميزة، و«متابعة المشاهدة»، ومكتبتك كصف مستقل، وأي قائمة تختارها
  كصف خاص بها.
- **صفحات عناوين متكاملة:** التقييمات والإعلانات وطاقم العمل. وصفحة كل ممثل تعرض أعماله من الأحدث،
  مع التقييم وعلامة «شوهد» و**الجوائز والترشيحات**.
- **ملف لكل فرد:** لكل ملف متابعة مشاهدة وإعدادات خاصة به، وملفات الأطفال تتخطّى وتكتم دائماً.
- **من يشاهد؟** اختر ملفك فوق جدار متحرك من ملصقات الأفلام، مع رمز سري للملفات التي تحتاجه.
- **مظهرك أنت:** لوحات صلبة أو زجاجية، و18 لوناً (اليشم افتراضياً)، ورسوم افتتاحية مع صوت.
- **شاشة توقف تستحق البقاء:** عندما يُترك التلفاز، تعرض عناوين من مكتبتك أو ساعة أو تخفت الإضاءة.

وفيه أيضاً: **جدول** للحلقات والأفلام القادمة مع تذكيرات، ومزامنة **Trakt**، والبث المباشر (IPTV
وXtream)، وخوادمك الخاصة (Jellyfin وEmby وPlex)، ومزامنة الترجمة تلقائياً، ودليل على التلفاز يشرح كل
ميزة في دقائق.

## اللغات

التطبيق متاح **بالعربية والإنجليزية** (ومعهما 29 لغة أخرى من نوفيو ليجاسي). اختر اللغة من
**الإعدادات › اللغات والترجمة**.

## أسئلة شائعة

- **هل يحتاج إلى حساب؟** يستخدم حساب نوفيو وإضافاتك، تماماً مثل التطبيق الرسمي: سجّل الدخول مرة واحدة
  وستجد كل شيء.
- **هل يأتي بأفلام؟** لا. إنه مشغّل فقط، يشغّل ما توفره إضافاتك وخدماتك (انظر إخلاء المسؤولية أدناه).
- **ما الأجهزة المدعومة؟** أندرويد TV وGoogle TV حالياً، ونسخ LG webOS وSamsung Tizen مخطط لها.

</div>

---

## Credits

Nuvio Clean Legacy is a fork of [**Nuvio Native Legacy**](https://github.com/iqui27/nuvio-native-legacy)
by iqui27, the native C client that makes this app fast on TV hardware; all the credit for that core goes
there, and for Nuvio itself to NuvioMedia. This project isn't affiliated with either.

The AI uses [TinyCLIP](https://github.com/microsoft/Cream/tree/main/TinyCLIP) (MIT, Microsoft) and
[NudeNet](https://github.com/notAI-tech/NudeNet) (AGPL-3.0), downloaded to the TV on first use with their
licences, and runs them with [ONNX Runtime](https://onnxruntime.ai) (MIT). Awards come from
[Wikidata](https://www.wikidata.org) and film information from [TMDB](https://www.themoviedb.org).

Made with ♥ by Raad.

The original project's documentation (building, install details for every TV, how the core works) is still
in this repository: [INSTALL.md](INSTALL.md), [docs/](docs/).

## Disclaimer

Nuvio Clean Legacy is a **media player**. It does not host, store, index, upload or distribute any movies,
series, channels or other content, and it ships with no content sources. Everything it plays comes from
add-ons, playlists, servers and accounts that **you** choose to install or connect. Those are run by third
parties that have nothing to do with this project.

- You are responsible for what you add and watch, and for making sure you have the right to access it where
  you live.
- This project does not control, endorse or verify any add-on, playlist or service, and does not provide
  links to unlicensed content.
- Skipping and covering are a help, not a guarantee: scene data and the AI can miss things.
- Nuvio Clean Legacy is not affiliated with Stremio, the official Nuvio app, any streaming service, debrid
  service or TV maker.

## License

[GNU General Public License v3.0](LICENSE).

The C in `src/` is written from scratch, but the interface icons in
`deploy/app/art/icones/` come from the SVGs of the upstream web app, which is
GPLv3, as is the [web fork](https://github.com/iqui27/NuvioTVSmart-legacy-webos)
this grew alongside. So the whole thing goes out under the same terms.

Settings icons: [Lucide](https://lucide.dev), ISC license. The unmodified SVGs
and the license text are in `deploy/app/art/icones/lucide/`; the `aj_*.png` next
to them are rasterized by `tools/icones-lucide.sh`.

DTS-enabled builds use libraries from the [FFmpeg project](https://ffmpeg.org/)
under **LGPL 2.1 or later**. `tools/build-dts-ffmpeg.sh` records the exact release
source URL and checksum; `tools/arm.sh` includes its license and provenance in
`licenses/dts/` inside the app package. The
[DTS distribution notes](docs/features/dts/README.md#dependency-provenance-and-distribution)
describe the corresponding source and static relinking materials needed with
binary releases.

"Nuvio", the logo and the wordmark belong to the original authors. The GPL covers
the code, **not** the name or the branding. They appear here only to say which
project this one comes from.

Artwork fetched at runtime (TMDB, Trakt, Apple TV, addon CDNs) belongs to its
owners and isn't covered by this license.

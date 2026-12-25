#ifndef SELODIGITAL_H
#define SELODIGITAL_H
#include <stddef.h>
// Nuvio Clean Legacy: the band at the top of a film's poster while it is not out digitally yet (the
// owner's choice, 21/12/2026, style A at the top): purple "Digital · Jan 15" when the date is known.
// In cinemas with no digital date: nothing (the owner's choice; BetterPosters already says so). Nothing once out. A show not aired yet: its first date ("Release · Jan 15", 25/12/2026).
// The status comes from the skip server (GET /api/badges?ids=..., 40 at most), kept 12 h per film.
// SD_CINEMA_EM: not out anywhere yet, comes to cinemas on the date ("In cinemas · Jan 15");
// SD_ESTREIA: not out yet, first on disc or TV ("Release · Jan 15"). Server status "r-<via>".
enum { SD_NADA = 0, SD_DATA = 1, SD_CINEMA = 2, SD_CINEMA_EM = 3, SD_ESTREIA = 4 };

// Pure (tested): the band for a server status ("digital"/"upcoming"/"cinema"/"unknown") and its date
// ("YYYY-MM-DD" or ""), with today's date "YYYY-MM-DD". For SD_DATA dst gets the date, "Jan 15"
// ("Jan 15, 2027" when not this year); the caller writes i18n("Digital · %s") or i18n("Nos cinemas").
int selodigital_regra(const char *status, const char *data, const char *hoje, char *dst, size_t n);
// Pure (tested): reads one /api/badges answer and calls fn(id, status, date, u) for each id.
int selodigital_ler(const char *json, void (*fn)(const char *id, const char *status, const char *data, void *u), void *u);

// The band for this film now (SD_*), asking the server in the background when not known yet.
// `serie` = a show: only SD_ESTREIA, while its first episode has not aired.
int selodigital_para(const char *imdb, int serie, char *dst, size_t n);
#endif

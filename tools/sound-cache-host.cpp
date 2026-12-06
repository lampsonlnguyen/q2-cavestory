// SPDX-License-Identifier: GPL-3.0-or-later
// Host-only: synthesise NXEngine's sound-effect and drum caches ahead of
// time, so the Q2 never spends its first launch generating them.
#include <SDL/SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <sys/stat.h>
char pxt_init(void);
char pxt_LoadSoundFX(const char *path, const char *cache_name, int top);
int org_init(const char *wavetable_fname, const char *drum_pxt_dir, int org_volume);
FILE *fileopen(const char *name, const char *mode) { return fopen(name, mode); }
void visible_warning(const char *fmt, ...)
{
	va_list a; va_start(a, fmt); vfprintf(stderr, fmt, a); va_end(a); fputc('\n', stderr);
}
static bool nonempty(const char *name)
{
	struct stat st;
	return !stat(name, &st) && st.st_size > 0;
}
int main()
{
	// Same values as the pinned sound.cpp (NUM_SOUNDS, ORG_VOLUME).
	if (pxt_init() || pxt_LoadSoundFX("./pxt/", "sndcache.pcm", 0x75)) return 1;
	if (org_init("wavetable.dat", "./pxt/", 75)) return 1;
	if (!nonempty("sndcache.pcm") || !nonempty("drum.pcm")) return 1;
	return 0;
}

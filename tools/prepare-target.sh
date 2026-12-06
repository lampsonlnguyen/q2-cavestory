#!/usr/bin/env bash
# Use a separate source tree so the pinned checkout stays unchanged.
set -euo pipefail
cd "$(dirname "$0")/.."
bash tools/fetch-engine.sh
mkdir -p build
tmp=$(mktemp -d build/.target-src.XXXXXX)
trap 'rm -rf "$tmp"' EXIT
git -C build/nxengine archive HEAD | tar -x -C "$tmp"
sed -i 's/^#define CONFIG_DATA_EXTRACTOR$/\/\/ pre-extracted assets/' "$tmp/config.h"
! grep -q '^#define CONFIG_DATA_EXTRACTOR' "$tmp/config.h"
sed -i 's|^#define CONFIG_ENABLE_TTF$|// bitmap fonts only on Q2|' "$tmp/config.h"
cat >> "$tmp/main.cpp" <<'EOF'
extern "C" int q2_engine_title(void){return game.mode==GM_TITLE;}
extern "C" int q2_engine_menu(void){
 return game.paused || game.mode != GM_NORMAL;
}
EOF
# Dummy SDL video has no real window focus; Q2 Pod owns app lifecycle.
sed -i 's/if ((SDL_GetAppState() \& VISFLAGS) != VISFLAGS)/if (false)/' "$tmp/main.cpp"
# Fatal startup errors must return to the firmware, not wait for input forever.
sed -i 's/safemode::run_until_key();/\/\* Q2: return from fatal startup error \*\//g' "$tmp/main.cpp"
# Report tick rate and cost in launch.log.
python3 - "$tmp/main.cpp" <<'PY'
from pathlib import Path
import sys
p=Path(sys.argv[1])
s=p.read_text()
old="\t\t\trun_tick();\n"
assert s.count(old)==1
s=s.replace(old,"\t\t\tq2_perf_begin();\n\t\t\trun_tick();\n\t\t\tq2_perf_end();\n")
s=s.replace("void gameloop(void)\n{",'extern "C" void q2_perf_begin(void);\nextern "C" void q2_perf_end(void);\nvoid gameloop(void)\n{',1)
p.write_text(s)
PY
# Clock the silent fallback on the same thread as the game mixer.
sed -i '/static inline void run_tick()/i extern "C" void q2_audio_tick();' "$tmp/main.cpp"
sed -i 's/org_run();/org_run(); q2_audio_tick();/' "$tmp/main.cpp"
# Replace the desktop F-key pause screen with Q2 resume controls.
python3 - "$tmp/pause/pause.cpp" <<'PY'
from pathlib import Path
import sys
p=Path(sys.argv[1])
s=p.read_text()
start=s.index("void pause_tick()")
s=s[:start]+'''void pause_tick()
{
    ClearScreen(BLACK);
    const char *title = "PAUSED";
    const char *resume = "Centre / Return: Resume";
    const char *touch = "Tap Jump, Fire or Pause to resume";
    const char *exit = "Hold Return: Exit to Q2 Pod";
    font_draw((SCREEN_WIDTH-GetFontWidth(title,0))/2,72,title,0,&bluefont);
    font_draw((SCREEN_WIDTH-GetFontWidth(resume,0))/2,100,resume,0);
    font_draw((SCREEN_WIDTH-GetFontWidth(touch,0))/2,120,touch,0);
    font_draw((SCREEN_WIDTH-GetFontWidth(exit,0))/2,144,exit,0);
    if (justpushed(JUMPKEY) || justpushed(FIREKEY) ||
        justpushed(ESCKEY) || justpushed(F1KEY))
    {
        lastinputs[JUMPKEY] = lastinputs[FIREKEY] = lastinputs[ESCKEY] = lastinputs[F1KEY] = true;
        game.pause(false);
    }
}
'''
p.write_text(s)
PY
# Correct upstream mapping bounds on the Q2 target.
sed -i 's/for(i=0;i<=SDLK_LAST;i++)/for(i=0;i<SDLK_LAST;i++)/' "$tmp/input.cpp"
# Use a fixed-step deadline rather than accumulating every scheduling delay.
# Limit catch-up to two ticks; never change gameplay tick duration.
python3 - "$tmp/main.cpp" <<'PY'
from pathlib import Path
import sys
p=Path(sys.argv[1])
s=p.read_text()
old="nexttick = curtime + GAME_WAIT;"
assert s.count(old)==1
s=s.replace(old,"nexttick = (nexttick && !game.ffwdtime && curtime-nexttick <= 2*GAME_WAIT) ? nexttick + GAME_WAIT : curtime + GAME_WAIT;")
p.write_text(s)
PY
# Organya: render music incrementally instead of synthesising two seconds
# of 16-channel audio inside a single game tick (a periodic frame hitch on
# the Q2). Output samples are unchanged; only when they are computed moves.
python3 - "$tmp/sound/org.cpp" <<'PY'
from pathlib import Path
import sys
p=Path(sys.argv[1])
s=p.read_text()
def once(old,new):
    global s
    assert s.count(old)==1,old
    s=s.replace(old,new)
once("static int cache_ahead_time = 2000;","static int cache_ahead_time = 600;")
# Upstream can write a 1024-sample "pi" note past the end of a short buffer.
once("note_channel[i].outbuffer = (signed short *)malloc(outbuffer_size_bytes);",
     "note_channel[i].outbuffer = (signed short *)malloc(outbuffer_size_bytes + 2048 * 4);")
start=s.index("// combines all of the individual channel output buffers into a single, final, buffer.\nstatic void mix_buffers(void)")
end=s.index("// start whichever buffer is queued to play next")
s=s[:start]+"""// mixes channel samples [from, to) (in shorts) into the current final buffer.
static void mix_range(int from, int to)
{
int i, cursample;
int mixed_sample;
signed short *final = final_buffer[current_buffer].samples;

	for(cursample=from;cursample<to;cursample++)
	{
		mixed_sample = note_channel[0].outbuffer[cursample];
		for(i=1;i<16;i++) mixed_sample += note_channel[i].outbuffer[cursample];
		
		if (mixed_sample > 32767) mixed_sample = 32767;
		else if (mixed_sample < -32768) mixed_sample = -32768;
		
		final[cursample] = htole16(mixed_sample);
	}
}

"""+s[end:]
once("""void org_run(void)
{
	if (!song.playing)
		return;
	
	// keep both buffers queued. if one of them isn't queued, then it's time to
	// generate more music for it and queue it back on.
	if (!buffers_full)
	{
		generate_music();				// generate more music into current_buffer
		
		queue_final_buffer();			// enqueue current_buffer and switch buffers
		buffers_full = true;			// both buffers full again until OrgBufferFinished called
	}
""","""void org_run(void)
{
	if (!song.playing)
		return;
	
	// keep both buffers queued. if one of them isn't queued, generate a few
	// beats per tick (at least twice real time) while the other one plays.
	if (!buffers_full)
	{
		if (!gen_active) generate_begin();
		if (generate_step(1 + (2 * GAME_WAIT_MS) / (song.ms_per_beat > 0 ? song.ms_per_beat : 1)))
		{
			queue_final_buffer();		// enqueue current_buffer and switch buffers
			buffers_full = true;		// both buffers full again until OrgBufferFinished called
		}
	}
""")
gs=s.index("// generate a buffer's worth of music and place it in the current final buffer.\nstatic void generate_music(void)")
ge=s.index("// generate up to a 1 beat worth of music from channel")
s=s[:gs]+"""// start generating a buffer's worth of music into the current final buffer.
static void generate_begin(void)
{
	// save beat # of the first beat in buffer for calculating current beat for TrackFuncs
	final_buffer[current_buffer].firstbeat = song.beat;
	
	// clear all the channel buffers
	for(int m=0;m<16;m++)
	{
		note_channel[m].samples_so_far = 0;
		note_channel[m].outpos = 0;
	}
	
	gen_beats_left = buffer_beats;
	gen_out_position = 0;
	gen_active = true;
}

// generate up to max_beats beats; returns true once the buffer is complete.
static bool generate_step(int max_beats)
{
int m;
int mixed_from = gen_out_position * 2;

	while(gen_beats_left && max_beats-- > 0)
	{
		gen_out_position += song.samples_per_beat;
		
		// for each channel...
		for(m=0;m<16;m++)
		{
			// generate any music that's supposed to go into the current beat
			NextBeat(m);
			// ensure that exactly one beat of samples was added to the channel by inserting silence
			// if needed. sometimes NextBeat may not actually generate a full beats worth, for
			// example if there was no note playing on the track, of if it was the last beat of a note.
			ForceSamplePos(m, gen_out_position);
		}
		
		if (++song.beat >= song.loop_end)
		{
			song.beat = song.loop_start;
			song.haslooped = true;
			
			for(m=0;m<16;m++)
			{
				song.instrument[m].curnote = song.instrument[m].loop_note;
				note_channel[m].length = 0;
			}
		}
		
		gen_beats_left--;
	}
	
	mix_range(mixed_from, gen_out_position * 2);
	if (gen_beats_left) return false;
	gen_active = false;
	return true;
}

// generate a whole buffer's worth of music at once (used to start a song).
static void generate_music(void)
{
	generate_begin();
	generate_step(buffer_beats);
}


"""+s[ge:]
# org_stop must abandon a half-generated buffer.
once("""		song.playing = false;
		// cancel whichever buffer is playing""","""		song.playing = false;
		gen_active = false;
		// cancel whichever buffer is playing""")
once('#include "org.fdh"\n', """#include "org.fdh"
#define GAME_WAIT_MS 20
static bool gen_active = false;
static int gen_beats_left, gen_out_position;
static void generate_begin(void);
static bool generate_step(int max_beats);
static void mix_range(int from, int to);
""")
p.write_text(s)
PY
rm -rf build/nxengine-target
mv "$tmp" build/nxengine-target

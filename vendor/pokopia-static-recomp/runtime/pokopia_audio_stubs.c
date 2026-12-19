// SPDX-License-Identifier: GPL-3.0-or-later
// Headless audio stubs for this host: libopus headers are not installed, so
// audio_mixer.c is left out of the image (see tools/build_game.py
// --skip-runtime). audren.c still references the mixer interface, so provide
// honest "no device" implementations. This mirrors the audio part of
// pokopia_headless_stubs.c in the older private workspace.
#include <stdint.h>
#include <stdio.h>

#include "audren.h"

static void audio_warn_once(void) {
    static int done;
    if (!done) {
        done = 1;
        fprintf(stderr, "[host] audio: mixer built without libopus (stub, silent)\n");
    }
}

void audio_mixer_open(AudioRenderer *r) { (void)r; audio_warn_once(); }
void audio_mixer_set_running(AudioRenderer *r, int running) { (void)r; (void)running; }
void audio_mixer_close(AudioRenderer *r) { (void)r; }
void audio_mixer_update_routing(AudioRenderer *r, const uint8_t *splitters, uint32_t splitter_bytes,
                                const uint8_t *mixes, uint32_t mix_bytes, int mix_count) {
    (void)r; (void)splitters; (void)splitter_bytes; (void)mixes; (void)mix_bytes; (void)mix_count;
}
void audio_mixer_update_effects(AudioRenderer *r) { (void)r; }
void audio_mixer_effect_result(AudioRenderer *r, int id, void *output, unsigned size) {
    (void)r; (void)id; (void)output; (void)size;
}
uint32_t audio_mixer_sink_written(AudioRenderer *r, int id) { (void)r; (void)id; return 0; }
void audio_mixer_render(AudioRenderer *r, double seconds) { (void)r; (void)seconds; }
// No output device: let audren's renderer timer advance voices and events.
// Positive values are relative wait durations, not absolute host timestamps.
int64_t audio_mixer_pace_ns(AudioRenderer *r, uint64_t now) { (void)r; (void)now; return -1; }
void audio_device_handler(IpcSession *s, const IpcRequest *rq, IpcResponse *rs) {
    (void)s; (void)rq; (void)rs; audio_warn_once();
}

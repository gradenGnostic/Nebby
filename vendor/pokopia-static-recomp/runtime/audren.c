// Adapted from MacNativeGames games/totk/runtime/audio_renderer.c @ b75be8c (MIT, Copyright (c) 2026
// MacNativeGames contributors). Its voice lifetime (play state, wave buffer release, flush) is ported from
// Ryujinx.Audio VoiceInfo / DataSourceHelper (MIT, Copyright (c) Ryujinx Team and Contributors).
// audren:u. The SDK's nn::audio client builds RequestUpdate input unchanged; this
// service validates every section against the header, keeps server-side voice state, advances it in real time (one
// frame of sample_count / sample_rate seconds per render tick, signalling the renderer's event) and writes the output
// status the client expects. The mixer behind it is audio_mixer.c.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audren.h"
#include "host.h"
#include "ipc.h"
#include "platform/platform.h"

static volatile int32_t g_live;

long audren_renderers_live(void) { return plat_cas32(&g_live, 0, 0); }

static int revision_number(uint32_t rev) { return (int)(rev >> 24) - '0'; }

static void need(int ok, const char *what) {
    if (ok) return;
    ipc_backtrace();
    rt_fatal("audren: %s", what);
}

static AudioRenderer *renderer_new(const AudrenParameter *p) {
    need(p->sample_rate == 48000 || p->sample_rate == 32000, "unsupported output rate");
    need(p->sample_count > 0 && p->sample_count <= 4800, "sample count");
    need(p->voice_count > 0 && p->voice_count <= 1024 && p->sink_count > 0 && p->sink_count <= 256 &&
             p->effect_count >= 0 && p->effect_count <= 4096 && p->submix_count >= 0 && p->submix_count < 256,
         "renderer counts");
    AudioRenderer *r = calloc(1, sizeof *r);
    need(r != NULL, "renderer allocation");
    r->param = *p;
    r->revision = p->revision;
    r->voices = calloc((size_t)p->voice_count, sizeof *r->voices);
    r->pools = calloc((size_t)p->effect_count + 4u * (size_t)p->voice_count, sizeof *r->pools);
    r->mixes = calloc((size_t)p->submix_count + 1, sizeof *r->mixes);
    r->sinks = calloc((size_t)p->sink_count, sizeof *r->sinks);
    r->effects = calloc((size_t)(p->effect_count ? p->effect_count : 1), sizeof *r->effects);
    r->channels = calloc((size_t)p->voice_count * 6, sizeof *r->channels);
    need(r->voices && r->pools && r->mixes && r->sinks && r->effects && r->channels, "renderer tables");
    plat_mutex_init(&r->lock);
    r->event = kern_event_new();
    r->state = 1;   // stopped
    return r;
}

static void renderer_free(AudioRenderer *r) {
    free(r->voices);
    free(r->pools);
    free(r->mixes);
    free(r->sinks);
    free(r->effects);
    free(r->channels);
    free(r);
}

// ---- RequestUpdate
typedef struct { const uint8_t *p, *end; } Reader;

static const uint8_t *take(Reader *in, uint32_t n, const char *what) {
    if ((size_t)(in->end - in->p) < n) {
        rt_log("audren: input section %s (%u bytes) overruns the request", what, n);
        need(0, "update input section size");
    }
    const uint8_t *p = in->p;
    in->p += n;
    return p;
}

static void voice_reset(ServerVoice *v) {
    memset(v->valid, 0, sizeof v->valid);
    memset(v->pending, 0, sizeof v->pending);
    v->state = SV_STOPPED;
    v->flush = v->flush_from = 0;
    v->index = 0;
    v->offset = 0;
    v->fraction = 0;
    v->played = 0;
    v->consumed = 0;
    v->loops_done = 0;
    memset(&v->adpcm, 0, sizeof v->adpcm);
    memset(v->biquad_state, 0, sizeof v->biquad_state);
}

static void update_voice(AudioRenderer *r, const AudrenVoiceIn *in) {
    need(in->id < (uint32_t)r->param.voice_count, "voice id out of range");
    ServerVoice *v = &r->voices[in->id];
    if (in->is_new || !in->in_use) voice_reset(v);
    v->in = *in;
    v->use_float_biquads = 0;
    if (!in->in_use) return;
    need(in->wave_buffer_index < 4, "wave buffer index");
    // The play state as the DSP keeps it (Ryujinx VoiceInfo.UpdatePlayState): Stop on a voice that is not stopped
    // becomes Stopping, which the next render frame turns into Stopped after giving back every queued buffer.
    if (in->play_state == PLAY_STARTED) v->state = SV_STARTED;
    else if (in->play_state == PLAY_PAUSED) v->state = SV_PAUSED;
    else if (v->state != SV_STOPPED) v->state = SV_STOPPING;
    for (unsigned i = 0; i < 4; i++) {   // a new buffer waits until a render frame finds the voice playing
        const AudrenWaveBuffer *w = &in->wave_buffers[i];
        if (!w->sent) {
            v->buffers[i] = *w;
            v->pending[i] = 1;
        }
    }
    v->flush += in->flush_wave_buffer_count;
    v->flush_from = in->wave_buffer_index;
    if (in->clear_voice_drop) v->drops = 0;
}

// No samples (no memory, no size or an empty range): the DSP counts the buffer as played when it reaches it, so a
// stream's empty last buffer does not hold up the buffers queued behind it.
int audio_buffer_empty(const AudrenWaveBuffer *b) { return !b->address || !b->size || b->end <= b->start; }

static void skip_empty(AudioRenderer *r, ServerVoice *v) {
    while (v->valid[v->index] && audio_buffer_empty(&v->buffers[v->index])) {
        const AudrenWaveBuffer *b = &v->buffers[v->index];
        if (b->loop && b->loop_count < 0) break;   // an endless empty loop starves the voice, as on the DSP
        v->valid[v->index] = 0;
        v->consumed++;
        v->offset = 0;
        v->loops_done = 0;
        v->index = (v->index + 1) & 3;
        r->empty_played++;
        if (b->end_of_stream) {
            v->played = 0;
            break;
        }
    }
}

// Each render frame, before mixing (Ryujinx VoiceInfo.UpdateParametersForCommandGeneration): flush, stop, start.
static void voices_prepare(AudioRenderer *r) {
    for (int k = 0; k < r->param.voice_count; k++) {
        ServerVoice *v = &r->voices[k];
        if (!v->in.in_use) continue;
        if (v->flush) {   // FlushWaveBuffers: from the client's current buffer, the queued ones count as played
            unsigned i = v->flush_from & 3;
            for (uint32_t n = v->flush; n; n--, i = (i + 1) & 3) {
                v->pending[i] = 0;
                if (v->valid[i]) {
                    v->valid[i] = 0;
                    v->consumed++;
                    v->index = (v->index + 1) & 3;
                    v->offset = 0;
                    v->loops_done = 0;
                    r->flushed++;
                }
            }
            v->flush = 0;
        }
        if (v->state == SV_STOPPING) {   // every queued buffer counts as played; unsent ones are dropped
            for (int i = 0; i < 4; i++) {
                if (v->valid[i]) {
                    v->consumed++;
                    v->index = (v->index + 1) & 3;
                    r->stop_released++;
                }
                v->valid[i] = 0;
                v->pending[i] = 0;
            }
            v->offset = 0;
            v->played = 0;
            v->fraction = 0;
            v->loops_done = 0;
            v->state = SV_STOPPED;
            continue;
        }
        if (v->state == SV_STARTED) {
            for (int i = 0; i < 4; i++)
                if (v->pending[i]) {
                    v->pending[i] = 0;
                    v->valid[i] = 1;
                    if ((unsigned)i == v->index) {
                        v->offset = 0;
                        v->loops_done = 0;
                    }
                }
            skip_empty(r, v);
        }
    }
}

static uint32_t effect_out_bytes(const AudioRenderer *r) { return revision_number(r->revision) >= 9 ? 0x90u : 0x10u; }

static void request_update(AudioRenderer *r, const uint8_t *input, uint64_t in_size, uint8_t *output,
                           uint64_t out_size, uint64_t perf_size) {
    need(in_size >= sizeof(AudrenHeader), "update input too small");
    AudrenHeader h;
    memcpy(&h, input, sizeof h);
    need(h.total <= in_size, "update total size");
    Reader in = {input + sizeof h, input + h.total};
    plat_mutex_lock(&r->lock);
    r->revision = h.revision;
    const int vc = r->param.voice_count, ec = r->param.effect_count, sc = r->param.sink_count,
              mc = r->param.submix_count + 1;
    const uint32_t npools = (uint32_t)ec + 4u * (uint32_t)vc;
    if (!r->logged) {
        r->logged = 1;
        rt_log("audren: update REV%d sizes behavior=%u pools=%u voices=%u channels=%u effects=%u mixes=%u sinks=%u "
               "perf=%u splitters=%u render=%u total=%u out=%llu perf_out=%llu",
               revision_number(h.revision), h.behavior, h.memory_pools, h.voices, h.voice_resources, h.effects,
               h.mixes, h.sinks, h.performance, h.splitters, h.render_info, h.total, (unsigned long long)out_size,
               (unsigned long long)perf_size);
    }
    need(h.behavior == 0x10, "behavior section size");
    const uint8_t *behavior = take(&in, h.behavior, "behavior");
    memcpy(&r->behavior_flags, behavior + 8, 8);
    need(h.memory_pools == npools * sizeof(AudrenPoolIn), "memory pool section size");
    const AudrenPoolIn *pools = (const AudrenPoolIn *)take(&in, h.memory_pools, "memory pools");
    need(h.voice_resources % sizeof(AudrenChannelIn) == 0 &&
             h.voice_resources / sizeof(AudrenChannelIn) <= (uint32_t)vc * 6,
         "voice channel section size");
    const AudrenChannelIn *chans = (const AudrenChannelIn *)take(&in, h.voice_resources, "voice channels");
    const int float_voices = revision_number(h.revision) >= 15;
    const size_t voice_stride = float_voices ? sizeof(AudrenVoiceInV2) : sizeof(AudrenVoiceIn);
    need(h.voices == (uint32_t)vc * voice_stride, "voice section size");
    const uint8_t *voices = take(&in, h.voices, "voices");
    need(h.effects == (uint32_t)ec * sizeof(AudrenEffectIn), "effect section size");
    const AudrenEffectIn *effects = (const AudrenEffectIn *)take(&in, h.effects, "effects");
    const uint8_t *splitters = take(&in, h.splitters, "splitters");
    const uint8_t *mixes = take(&in, h.mixes, "mixes");
    need(h.sinks == (uint32_t)sc * sizeof(AudrenSinkIn), "sink section size");
    const AudrenSinkIn *sinks = (const AudrenSinkIn *)take(&in, h.sinks, "sinks");
    take(&in, h.performance, "performance");
    take(&in, h.render_info, "render info");
    need(in.p == in.end, "unconsumed update input");

    for (uint32_t i = 0; i < h.voice_resources / sizeof(AudrenChannelIn); i++) {
        need(chans[i].id < (uint32_t)vc * 6, "channel resource id");
        r->channels[chans[i].id] = chans[i];
    }
    for (int i = 0; i < vc; i++) {
        AudrenVoiceIn v;
        AudrenVoiceInV2 v2;
        if (float_voices) {
            memcpy(&v2, voices + i * voice_stride, sizeof v2);
            memset(&v, 0, sizeof v);
            memcpy(&v, v2.prefix, sizeof v2.prefix);
            memcpy((uint8_t *)&v + 0x3c, v2.tail, sizeof v2.tail);
            for (unsigned f = 0; f < 2; f++) {
                v.biquads[f].enable = v2.biquads[f].enable;
                if (!v.biquads[f].enable) continue;
                for (unsigned c = 0; c < 3; c++) need(isfinite(v2.biquads[f].numerator[c]), "voice biquad numerator");
                for (unsigned c = 0; c < 2; c++)
                    need(isfinite(v2.biquads[f].denominator[c]), "voice biquad denominator");
            }
        } else
            memcpy(&v, voices + i * voice_stride, sizeof v);
        update_voice(r, &v);
        ServerVoice *server = &r->voices[v.id];
        server->use_float_biquads = (uint8_t)float_voices;
        if (float_voices) memcpy(server->float_biquads, v2.biquads, sizeof v2.biquads);
    }
    for (int i = 0; i < ec; i++) r->effects[i] = effects[i];
    audio_mixer_update_effects(r);
    audio_mixer_update_routing(r, splitters, h.splitters, mixes, h.mixes, mc);
    for (int i = 0; i < sc; i++) r->sinks[i] = sinks[i];

    // ---- output
    const uint32_t eo = effect_out_bytes(r);
    AudrenHeader o = {0};
    o.revision = AUDREN_REV(revision_number(h.revision) >= 1 ? revision_number(h.revision) : 1);
    o.memory_pools = npools * sizeof(AudrenPoolOut);
    o.voices = (uint32_t)vc * sizeof(AudrenVoiceOut);
    o.effects = (uint32_t)ec * eo;
    o.sinks = (uint32_t)sc * sizeof(AudrenSinkOut);
    o.performance = 0x10;
    o.behavior = AUDREN_BEHAVIOR_OUT;
    o.render_info = AUDREN_RENDER_INFO_OUT;
    o.total = (uint32_t)sizeof o + o.memory_pools + o.voices + o.effects + o.sinks + o.performance + o.behavior +
              o.render_info;
    if (o.total > out_size) {
        rt_log("audren: output needs %u bytes, the client gave %llu (effect out %u)", o.total,
               (unsigned long long)out_size, eo);
        need(0, "update output size");
    }
    memset(output, 0, out_size);
    uint8_t *w = output;
    memcpy(w, &o, sizeof o);
    w += sizeof o;
    for (uint32_t i = 0; i < npools; i++) {
        uint32_t s = pools[i].state;
        if (s == POOL_REQUEST_ATTACH) s = POOL_ATTACHED;
        else if (s == POOL_REQUEST_DETACH) s = POOL_DETACHED;
        r->pools[i] = pools[i];
        r->pools[i].state = s;
        AudrenPoolOut po = {s, {0}};
        memcpy(w, &po, sizeof po);
        w += sizeof po;
    }
    for (int i = 0; i < vc; i++) {
        AudrenVoiceOut vo = {r->voices[i].played, r->voices[i].consumed, r->voices[i].drops};
        memcpy(w, &vo, sizeof vo);
        w += sizeof vo;
    }
    for (int i = 0; i < ec; i++) {   // EffectStatus Enabled 3 / Disabled 4
        w[0] = effects[i].enabled ? 3 : 4;
        if (eo > 16) audio_mixer_effect_result(r, i, w + 16, eo - 16);
        w += eo;
    }
    for (int i = 0; i < sc; i++) {
        AudrenSinkOut so = {0};
        if (r->sinks[i].type == SINK_CIRCULAR) so.last_written_offset = audio_mixer_sink_written(r, i);
        memcpy(w, &so, sizeof so);
        w += sizeof so;
    }
    w += 0x10;                    // performance: nothing written
    w += AUDREN_BEHAVIOR_OUT;     // behavior: no errors
    memcpy(w, &r->elapsed_frames, 8);
    plat_mutex_unlock(&r->lock);
}

// ---- render tick: one frame each time the output device has taken the ring below its target (audio_mixer_pace_ns),
// or every sample_count / sample_rate seconds of the host clock without a device, while stopped or while it stalls
static void advance_voice(AudioRenderer *r, ServerVoice *v, double out_seconds) {
    if (!v->in.in_use || v->state != SV_STARTED || !v->in.sample_rate) return;
    double want = v->fraction + out_seconds * v->in.sample_rate * (v->in.pitch > 0 ? v->in.pitch : 1.0);
    uint64_t samples = (uint64_t)want;
    v->fraction = want - (double)samples;
    while (samples && v->valid[v->index]) {
        AudrenWaveBuffer *b = &v->buffers[v->index];
        uint64_t length = (uint64_t)(b->end - b->start), left = length - v->offset;
        uint64_t step = samples < left ? samples : left;
        v->offset += step;
        v->played += step;
        samples -= step;
        if (v->offset < length) break;
        if (b->loop && (b->loop_count < 0 || v->loops_done < b->loop_count)) {
            v->loops_done++;
            v->offset = b->loop_start > b->start && b->loop_start < b->end ? (uint64_t)(b->loop_start - b->start) : 0;
            continue;
        }
        v->valid[v->index] = 0;
        v->consumed++;
        v->offset = 0;
        v->loops_done = 0;
        v->index = (v->index + 1) & 3;
        if (b->end_of_stream) {
            v->played = 0;
            break;
        }
        skip_empty(r, v);
    }
}

static void render_thread(void *p) {
    AudioRenderer *r = p;
    plat_thread_priority(PLAT_PRIO_HIGHEST);
    const uint64_t frame_ns = (uint64_t)r->param.sample_count * 1000000000ull / (uint64_t)r->param.sample_rate;
    const double frame = (double)r->param.sample_count / r->param.sample_rate;
    uint64_t next = kern_now_ns();
    while (plat_cas32(&r->running, 0, 0)) {
        uint64_t now = kern_now_ns();
        int64_t pace = audio_mixer_pace_ns(r, now);
        if (pace > 0) {
            plat_wait_ns((uint64_t)pace);
            continue;
        }
        if (pace == 0) {
            next = now + frame_ns;   // where the timer goes on if the device stops pacing
        } else {
            if (next > now) plat_wait_ns(next - now);
            else if (now - next > 100000000ull) next = now;   // fell far behind (debugger, sleep): resynchronise
            next += frame_ns;
        }
        plat_mutex_lock(&r->lock);
        if (r->state == 0) {
            voices_prepare(r);
            audio_mixer_render(r, frame);
            for (int i = 0; i < r->param.voice_count; i++) advance_voice(r, &r->voices[i], frame);
            r->elapsed_frames++;
            uint64_t given = r->stop_released + r->empty_played + r->flushed;
            if ((rt_trace & RT_TRACE_IPC) && given != r->logged_released && r->elapsed_frames % 1000 == 0) {
                r->logged_released = given;
                rt_log("audren: wave buffers given back: %llu by stopped voices, %llu without samples, %llu flushed",
                       (unsigned long long)r->stop_released, (unsigned long long)r->empty_played,
                       (unsigned long long)r->flushed);
            }
        }
        plat_mutex_unlock(&r->lock);
        kern_event_signal(r->event);
    }
}

// ---- IAudioRenderer
static IpcBuffer pick(const IpcBuffer *a, unsigned na, const IpcBuffer *b, unsigned nb, unsigned i) {
    IpcBuffer x = i < na ? a[i] : (IpcBuffer){0}, y = i < nb ? b[i] : (IpcBuffer){0};
    return x.size ? x : y;
}

static float voice_drop = 1.0f;   // IAudioRenderer 12/13

static void renderer_handler(IpcSession *s, const IpcRequest *rq, IpcResponse *rs) {
    AudioRenderer *r = s->state;
    switch (rq->cmd) {
    case 0: { int32_t v = r->param.sample_rate; IPC_OUT(rs, v); return; }       // GetSampleRate
    case 1: { int32_t v = r->param.sample_count; IPC_OUT(rs, v); return; }      // GetSampleCount
    case 2: { int32_t v = r->param.mix_buffer_count; IPC_OUT(rs, v); return; }  // GetMixBufferCount
    case 3: { uint32_t v = r->state; IPC_OUT(rs, v); return; }                  // GetState
    case 4: case 10: {   // RequestUpdate(Auto): out(output), out(performance), in(input)
        IpcBuffer in = pick(rq->a, rq->na, rq->x, rq->nx, 0);
        IpcBuffer out = pick(rq->b, rq->nb, rq->c, rq->nc, 0), perf = pick(rq->b, rq->nb, rq->c, rq->nc, 1);
        if (!r->logged)
            rt_log("audren: RequestUpdate cmd %u in=%#llx+%#llx out=%#llx+%#llx perf=%#llx+%#llx (a%u b%u x%u c%u)",
                   rq->cmd, (unsigned long long)in.addr, (unsigned long long)in.size, (unsigned long long)out.addr,
                   (unsigned long long)out.size, (unsigned long long)perf.addr, (unsigned long long)perf.size, rq->na,
                   rq->nb, rq->nx, rq->nc);
        need(in.size && out.size, "RequestUpdate buffers");
        request_update(r, ipc_guest(in.addr, in.size), in.size, ipc_guest(out.addr, out.size), out.size, perf.size);
        for (unsigned i = 0; i < rq->nc && rq->cmd == 10; i++)
            if (rq->c[i].size && (i >= rq->nb || !rq->b[i].size))
                rs->xout[rs->nxout++] = (IpcBuffer){rq->c[i].addr, rq->c[i].size, i};
        return;
    }
    case 5:   // Start
        plat_mutex_lock(&r->lock);
        r->state = 0;
        audio_mixer_set_running(r, 1);
        plat_mutex_unlock(&r->lock);
        return;
    case 6:   // Stop
        plat_mutex_lock(&r->lock);
        r->state = 1;
        audio_mixer_set_running(r, 0);
        plat_mutex_unlock(&r->lock);
        return;
    case 7: rs->copy[rs->ncopy++] = kern_event_readable(r->event); return;   // QuerySystemEvent
    case 8: r->time_limit = IPC_ARG(rq, uint32_t, 0); return;                // SetRenderingTimeLimit
    case 9: { uint32_t v = r->time_limit ? r->time_limit : 100; IPC_OUT(rs, v); return; }   // GetRenderingTimeLimit
    // [15.0.0+] Set/GetVoiceDropParameter (a float, as nn::audio::SetAudioRendererVoiceDropParameter takes): the host
    // mixer drops no voices, so the value is only kept for the getter. One renderer is open at a time.
    case 12: voice_drop = IPC_ARG(rq, float, 0); return;
    case 13: { float v = voice_drop; IPC_OUT(rs, v); return; }
    case 14: return;   // [23.0.0+] SetAsyncMemoryPoolControlEnabled(bool): memory pools are always synchronous here
    default: ipc_unimplemented(s, rq);
    }
}

static void renderer_close(void *p) {
    AudioRenderer *r = p;
    plat_xchg32(&r->running, 0);
    int away = kern_core_away();
    plat_thread_join(r->thread);
    kern_core_back(&away);
    plat_dec32(&g_live);
    audio_mixer_close(r);
    kern_handle_close(r->event);
    rt_log("audren: renderer closed after %llu frames", (unsigned long long)r->elapsed_frames);
    renderer_free(r);
}

// ---- aud:u, nn::audio::IUserClientSession (Switch 2): the SDK reaches the audio managers through it
// (nn::audio::CreateUserClientSessionByHipc) instead of opening audren:u itself. Switchbrew, "Audio services": command
// 2 returns an IAudioRendererManager. 0 (IAudioInManager), 1 (IAudioOutManager), 3 and 4 are not served yet.
// ---- hwopus: the hardware Opus decoder
// Pokopia opens it to decode voice/music. This host has no Opus decoder and the game's audio output is silent here, so
// the decoder answers with silence: a decode request gets a zeroed frame of the requested size, which is what a
// silent port needs. The command set is the Switch 2 SDK's (OpenDecoder, Decode, GetWorkBufferSize, ...).
static void hwopus_decoder_handler(IpcSession *s, const IpcRequest *rq, IpcResponse *rs) {
    (void)s;
    switch (rq->cmd) {
    case 0: {   // Decode(input, input size, output pointer, output size) - silence for the whole output buffer
        uint64_t out = IPC_ARG(rq, uint64_t, 0x10);
        uint32_t size = IPC_ARG(rq, uint32_t, 0x18);
        if (out && size && plat_mem_readable(out, size)) memset((void *)(uintptr_t)out, 0, size);
        return;
    }
    default:
        rt_log("hwopus: decoder command %u accepted without an effect", rq->cmd);
        return;
    }
}

void hwopus_handler(IpcSession *s, const IpcRequest *rq, IpcResponse *rs) {
    // Command set of the Switch 2 SDK (nn::codec::opus::hw::server), numbered as Eglantine's
    // IHardwareOpusDecoderManager: 0/2/4/6 open a decoder, 1/3/5/7/8/9 report its work-buffer size as a u32.
    switch (rq->cmd) {
    case 1: case 3: case 5: case 7: case 8: case 9: {   // GetWorkBufferSize... -> Out<u32>
        uint32_t size = 0x4000;                          // 16 KiB: enough for the decoder's state
        IPC_OUT(rs, size);
        return;
    }
    case 0: case 2: case 4: case 6:   // OpenHardwareOpusDecoder... -> IHardwareOpusDecoder
        rt_log("hwopus: decoder opened (silent, command %u)", rq->cmd);
        rs->move[rs->nmove++] = ipc_session_new("IHardwareOpusDecoder", hwopus_decoder_handler, NULL, NULL);
        return;
    default:
        rt_log("hwopus: command %u accepted without an effect", rq->cmd);
        return;
    }
}

// ---- IAudioOut: the SDK 20 audio output device (aud:u 1 hands one out). This host has no audio device of its
// own; the object models the console's buffer queue and releases buffers as the played-sample clock passes them, so
// the game's audio thread paces itself against real time and the rest of the game is unaffected. Nothing is audible.
static void audio_out_handler(IpcSession *s, const IpcRequest *rq, IpcResponse *rs);
// ---- IAudioOut
// The console's audio output device as a buffer queue: the game appends NVN-style AudioOutBuffer entries, gets a
// played-sample clock and collects released buffers. This host plays nothing, so buffers are released as soon as
// they are appended and the played-sample count follows real time (48000 Hz); the audio thread then paces itself
// exactly as it would against a device that is always ready.
typedef struct { int started; uint32_t event; int have_event; uint64_t samples; uint64_t t0; } AudioOut;
static AudioOut *g_audio_out;   // the one silent output device (aud:u object 1)

static void audio_out_close(void *p) { free(p); }

static void audio_out_handler(IpcSession *s, const IpcRequest *rq, IpcResponse *rs) {
    AudioOut *o = s->state;
    switch (rq->cmd) {
    case 0: {   // GetAudioOutState
        uint32_t st = (uint32_t)o->started;
        IPC_OUT(rs, st);
        return;
    }
    case 1: o->started = 1; o->t0 = plat_now_ns(); return;   // Start
    case 2: o->started = 0; return;                          // Stop
    case 3: case 7:                                          // AppendAudioOutBuffer(Auto): released at once
        return;
    case 4: {   // RegisterBufferEvent
        if (!o->have_event) {
            o->event = kern_event_new();
            o->have_event = 1;
        }
        rs->copy[rs->ncopy++] = kern_event_readable(o->event);
        return;
    }
    case 5: case 8: {   // GetReleasedAudioOutBuffer(Auto): the queue is empty, nothing is ever held back
        uint32_t n = 0;
        IPC_OUT(rs, n);
        return;
    }
    case 6: {   // ContainsAudioOutBuffer
        uint32_t held = 0;
        IPC_OUT(rs, held);
        return;
    }
    case 9: {   // GetAudioOutBufferCount
        uint32_t n = 0;
        IPC_OUT(rs, n);
        return;
    }
    case 10: {   // GetAudioOutPlayedSampleCount: 48 kHz since Start
        uint64_t played = o->started ? (plat_now_ns() - o->t0) * 48000 / 1000000000ull : 0;
        IPC_OUT(rs, played);
        return;
    }
    case 11: return;   // FlushAudioOutBuffers
    case 12: return;   // SetAudioOutVolume
    case 13: {         // GetAudioOutVolume
        float v = 1.0f;
        IPC_OUT(rs, v);
        return;
    }
    default:
        // Not modeled: the game may reach it later. Log it once per command so the trace names what to implement
        // next; the answer is success with no output, which keeps a buffer-less command neutral.
        rt_log("IAudioOut: command %u accepted without an effect", rq->cmd);
        return;
    }
}

void aud_user_handler(IpcSession *s, const IpcRequest *rq, IpcResponse *rs) {
    switch (rq->cmd) {
    case 1:
        // aud:u 1 = OpenAudioOut (the SDK 20 audio output device interface). This host has no audio out:
        // answer with a device-not-available Result instead of a session. Pokopia handles that (main f_0x2748f40's
        // caller at main+0x11dc264 tests the result, marks audio unavailable and returns success), so startup
        // continues without sound. Implementing the IAudioOut buffer queue is not on the first-frame path.
        rt_log("aud:u: OpenAudioOut: the host's audio out is a silent device");
        AudioOut *ao = calloc(1, sizeof *ao);
        if (!ao) rt_fatal("aud:u: out of memory");
        g_audio_out = ao;
        rs->move[rs->nmove++] = ipc_session_new("IAudioOut", audio_out_handler, ao, audio_out_close);
        return;
    case 2:
        rs->move[rs->nmove++] = ipc_session_new("audren:u", audren_manager_handler, NULL, NULL);
        return;
    default: ipc_unimplemented(s, rq);
    }
}

// ---- IAudioRendererManager
void audren_manager_handler(IpcSession *s, const IpcRequest *rq, IpcResponse *rs) {
    switch (rq->cmd) {
    case 0: {   // OpenAudioRenderer(param, pad, work size, aruid; copy tmem, process; pid)
        AudrenParameter p = IPC_ARG(rq, AudrenParameter, 0);
        uint64_t work = IPC_ARG(rq, uint64_t, 0x38);
        need(rq->ncopy >= 1, "OpenAudioRenderer without a transfer memory handle");
        IpcTransferMemory *tm = kern_handle_get(rq->copy[0], KERN_TMEM);
        need(tm && tm->size >= work, "OpenAudioRenderer work buffer is not a transfer memory of the stated size");
        AudioRenderer *r = renderer_new(&p);
        r->running = 1;
        audio_mixer_open(r);
        r->thread = plat_thread_new(render_thread, r, "audren");
        if (!r->thread) rt_fatal("audren: cannot start the render thread");
        plat_inc32(&g_live);
        rt_log("audren: renderer open %d Hz x%d, mix buffers %d, voices %d, effects %d, submixes %d, sinks %d, "
               "splitters %d/%d, REV%d, work buffer %#llx+%#llx",
               p.sample_rate, p.sample_count, p.mix_buffer_count, p.voice_count, p.effect_count, p.submix_count,
               p.sink_count, p.splitter_count, p.splitter_destination_count, revision_number(p.revision),
               (unsigned long long)tm->addr, (unsigned long long)work);
        rs->move[rs->nmove++] = ipc_session_new("IAudioRenderer", renderer_handler, r, renderer_close);
        return;
    }
    case 1: {   // GetWorkBufferSize(param) -> u64
        AudrenParameter p = IPC_ARG(rq, AudrenParameter, 0);
        need(p.sample_rate == 48000 || p.sample_rate == 32000, "GetWorkBufferSize: unsupported output rate");
        uint64_t v = AUDREN_WORK_BUFFER_BYTES;
        IPC_OUT(rs, v);
        return;
    }
    case 2: case 4:   // GetAudioDeviceService(aruid), GetAudioDeviceServiceWithRevisionInfo(revision, aruid)
        rs->move[rs->nmove++] = ipc_session_new("IAudioDevice", audio_device_handler, NULL, NULL);
        return;
    default: ipc_unimplemented(s, rq);
    }
}

// ---- bsd:s: the socket service
// Pokopia initializes the socket layer at startup. This host serves no network: registration and monitoring succeed
// (so the SDK's own initialization completes) and every socket operation reports ENETUNREACH the way the console's
// service does, which the game already handles as an offline console.
#define BSD_ERRNO_ENETUNREACH 101

void bsd_handler(IpcSession *s, const IpcRequest *rq, IpcResponse *rs) {
    (void)s;
    switch (rq->cmd) {
    case 0: {   // RegisterClient -> s32 bsd errno
        int32_t err = 0;
        IPC_OUT(rs, err);
        return;
    }
    case 1:   // StartMonitoring
        return;
    case 36: {   // SDK 18+ initialize probe: out u32, non-zero fails the initialization
        uint32_t ok = 0;
        IPC_OUT(rs, ok);
        return;
    }
    default: {   // every socket call: -1 with ENETUNREACH
        int32_t ret = -1, err = BSD_ERRNO_ENETUNREACH;
        IPC_OUT(rs, ret);
        IPC_OUT(rs, err);
        rt_log("bsd:s command %u -> ENETUNREACH", rq->cmd);
        return;
    }
    }
}

// ---- ssl:s: the TLS service
// The console's TLS client runs on top of the socket service. This host has no network, so the objects exist and every
// call succeeds with zeroed outputs; a connection never negotiates, which the game treats like an offline console.
static void ssl_connection_handler(IpcSession *s, const IpcRequest *rq, IpcResponse *rs) {
    (void)s;
    rt_log("ssl: connection command %u accepted without an effect", rq->cmd);
    (void)rs;
}

static void ssl_context_handler(IpcSession *s, const IpcRequest *rq, IpcResponse *rs) {
    (void)s;
    switch (rq->cmd) {
    case 2:   // CreateConnection -> ISslConnection
        rs->move[rs->nmove++] = ipc_session_new("ISslConnection", ssl_connection_handler, NULL, NULL);
        return;
    case 3: {   // GetConnectionCount
        uint32_t n = 0;
        IPC_OUT(rs, n);
        return;
    }
    default:
        rt_log("ssl: context command %u accepted without an effect", rq->cmd);
        return;
    }
}

void ssl_handler(IpcSession *s, const IpcRequest *rq, IpcResponse *rs) {
    (void)s;
    switch (rq->cmd) {
    case 0:   // CreateContext -> ISslContext
        rs->move[rs->nmove++] = ipc_session_new("ISslContext", ssl_context_handler, NULL, NULL);
        return;
    default:
        rt_log("ssl: command %u accepted without an effect", rq->cmd);
        return;
    }
}

// ---- nifm:u: the network interface manager
// An offline console: the connection status reports "not connected" and everything else succeeds with zeroed output.
void nifm_handler(IpcSession *s, const IpcRequest *rq, IpcResponse *rs) {
    (void)s;
    switch (rq->cmd) {
    case 18: {   // GetInternetConnectionStatus: u8 type (1 = Wi-Fi), u8 bars, u16 pad, u32 state (0 = not connected)
        uint8_t st[8] = {1, 0, 0, 0, 0, 0, 0, 0};
        memcpy(rs->data, st, sizeof st);
        rs->data_size = sizeof st;
        return;
    }
    case 21: case 22: {   // IsAnyInternetRequestAccepted / IsAnyForegroundRequestAccepted -> u8
        uint8_t any = 0;
        IPC_OUT(rs, any);
        return;
    }
    default:
        rt_log("nifm: command %u accepted (offline)", rq->cmd);
        return;
    }
}

// ---- bcat:u: background content delivery (news, notifications)
// Offline there is nothing to deliver: every command succeeds and reports nothing available.
void bcat_handler(IpcSession *s, const IpcRequest *rq, IpcResponse *rs) {
    (void)s;
    rt_log("bcat: command %u accepted (offline)", rq->cmd);
    (void)rs;
}

// ---- stpl:u: stoppage/telemetry
void stpl_handler(IpcSession *s, const IpcRequest *rq, IpcResponse *rs) {
    (void)s;
    rt_log("stpl: command %u accepted (nothing reported)", rq->cmd);
    (void)rs;
}

// ---- hid: the Switch 2 input service
// The SDK's hid client opens this before any state query. Input itself is served at the nn::hid API level by the
// host overrides (runtime/ov_input.c), so the service only needs to answer: pad state is never "new" here.
void hid_handler(IpcSession *s, const IpcRequest *rq, IpcResponse *rs) {
    (void)s;
    rt_log("hid: command %u accepted", rq->cmd);
    (void)rs;
}

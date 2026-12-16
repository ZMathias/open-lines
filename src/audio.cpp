#include "audio.h"

#include <libopenmpt/libopenmpt.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>

namespace {
bool audioDebug() {
    static const bool enabled = std::getenv("ARCADELINES_DEBUG_AUDIO") != nullptr;
    return enabled;
}
} // namespace

Audio::~Audio() {
    shutdown();
}

bool Audio::init(const Assets& assets) {
    shutdown();
    assets_ = &assets;
    musicHeard_ = false;
    debugMixLogged_ = false;
    voiceCount_ = 0;
    requestRead_.store(0, std::memory_order_relaxed);
    requestWrite_.store(0, std::memory_order_relaxed);

    // Load the soundtrack before touching the device.  A missing audio device
    // must not hide a decoder or asset problem, and vice versa.
    if (!assets.musicData().empty()) {
        try {
            music_ = std::make_unique<openmpt::module>(assets.musicData());
            music_->set_repeat_count(-1);
            if (audioDebug()) {
                std::fprintf(stderr,
                             "[audio] music loaded: %zu bytes, %.1f s, %d channels\n",
                             assets.musicData().size(),
                             music_->get_duration_seconds(),
                             int(music_->get_num_channels()));
                // Prove the decoder produces samples even when the device is
                // unavailable (dummy driver, headless tests).  Cosmic.XM opens
                // with a short silent lead-in, so probe a few seconds in.
                std::vector<float> probe(2048 * 2, 0.0f);
                music_->set_position_seconds(5.0);
                const size_t got = music_->read_interleaved_stereo(48000, 2048, probe.data());
                float peak = 0.0f;
                for (size_t i = 0; i < got * 2; ++i) peak = std::max(peak, std::fabs(probe[i]));
                std::fprintf(stderr, "[audio] decoder probe at 5s: %zu frames, peak %.4f\n", got, peak);
                music_->set_position_seconds(0.0);
            }
        } catch (const std::exception& e) {
            music_.reset();
            if (audioDebug()) std::fprintf(stderr, "[audio] music load failed: %s\n", e.what());
        } catch (...) {
            music_.reset();
            if (audioDebug()) std::fprintf(stderr, "[audio] music load failed: unknown exception\n");
        }
    } else if (audioDebug()) {
        std::fprintf(stderr, "[audio] no music data (Cosmic.XM missing or empty)\n");
    }

    SDL_AudioSpec spec{};
    spec.format = SDL_AUDIO_F32;
    spec.channels = 2;
    spec.freq = 48000;

    stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, callback, this);
    if (!stream_) {
        if (audioDebug()) {
            std::fprintf(stderr, "[audio] device open failed: %s\n", SDL_GetError());
        }
        return false;
    }

    SDL_ResumeAudioStreamDevice(stream_);
    if (audioDebug()) {
        std::fprintf(stderr, "[audio] device open: 48000 Hz stereo f32\n");
    }
    return true;
}

void Audio::setPaused(bool paused) {
    if (!stream_) return;
    if (paused) {
        SDL_PauseAudioStreamDevice(stream_);
    } else {
        SDL_ResumeAudioStreamDevice(stream_);
    }
}

void Audio::shutdown() {
    if (stream_) {
        // Destroying the stream stops and joins the audio thread, so the voice
        // table and request ring can be cleared safely afterwards.
        SDL_DestroyAudioStream(stream_);
        stream_ = nullptr;
    }
    voiceCount_ = 0;
    requestRead_.store(0, std::memory_order_relaxed);
    requestWrite_.store(0, std::memory_order_relaxed);
    music_.reset();
    assets_ = nullptr;
}

void Audio::play(const std::string& name, float volume) {
    if (!stream_ || !assets_) return;
    const SoundData* s = assets_->sound(name);
    if (!s || s->pcm.empty()) return;

    const uint32_t write = requestWrite_.load(std::memory_order_relaxed);
    const uint32_t read = requestRead_.load(std::memory_order_acquire);
    if (write - read >= uint32_t(kRequestCapacity)) return; // full: drop
    requests_[write & uint32_t(kRequestCapacity - 1)] = PlayRequest{s, volume};
    requestWrite_.store(write + 1, std::memory_order_release);
}

void Audio::drainRequests() {
    uint32_t read = requestRead_.load(std::memory_order_relaxed);
    const uint32_t write = requestWrite_.load(std::memory_order_acquire);
    while (read != write) {
        const PlayRequest& req = requests_[read & uint32_t(kRequestCapacity - 1)];
        if (req.sound && !req.sound->pcm.empty()) {
            if (voiceCount_ < kMaxVoices) {
                voices_[voiceCount_++] = Voice{req.sound, 0.0, req.volume};
            } else {
                // Keep the newest request audible rather than silently
                // starving it behind a full table.
                voices_[kMaxVoices - 1] = Voice{req.sound, 0.0, req.volume};
            }
        }
        ++read;
    }
    requestRead_.store(read, std::memory_order_release);
}

void SDLCALL Audio::callback(void* userdata, SDL_AudioStream* stream, int additional, int total) {
    (void)total;
    Audio* self = static_cast<Audio*>(userdata);
    if (!self || additional <= 0) return;
    int frames = additional / (int(sizeof(float)) * 2);
    if (frames <= 0) return;

    self->drainRequests();
    while (frames > 0) {
        const int chunk = std::min(frames, kMixFrames);
        self->mix(self->mixBuffer_.data(), chunk);
        SDL_PutAudioStreamData(stream, self->mixBuffer_.data(),
                               chunk * 2 * int(sizeof(float)));
        frames -= chunk;
    }
}

void Audio::mix(float* out, int frames) {
    std::fill(out, out + size_t(frames) * 2, 0.0f);

    if (music_) {
        const size_t got = music_->read_interleaved_stereo(48000, size_t(frames), out);
        const float mv = musicVolume_.load(std::memory_order_relaxed);
        for (size_t i = 0; i < got * 2; ++i) out[i] *= mv;
        if (audioDebug() && !musicHeard_.load() && got > 0) {
            float peak = 0.0f;
            for (size_t i = 0; i < got * 2; ++i) peak = std::max(peak, std::fabs(out[i]));
            if (peak > 0.0001f) {
                musicHeard_ = true;
                std::fprintf(stderr, "[audio] first music samples: %zu frames, peak %.4f, volume %.2f\n",
                             got, peak, double(mv));
            }
        }
    }

    const float sv = sfxVolume_.load(std::memory_order_relaxed);
    if (audioDebug() && !debugMixLogged_.exchange(true)) {
        std::fprintf(stderr, "[audio] mixer running: music=%s musicVolume=%.2f sfxVolume=%.2f\n",
                     music_ ? "yes" : "no", double(musicVolume_.load()), double(sv));
    }
    for (int v = 0; v < voiceCount_;) {
        Voice& voice = voices_[v];
        const SoundData* s = voice.sound;
        if (!s || s->pcm.empty()) {
            voices_[v] = voices_[--voiceCount_];
            continue;
        }
        const double step = double(s->rate) / 48000.0;
        const size_t sampleCount = s->pcm.size() / 2;
        bool finished = false;
        for (int i = 0; i < frames; ++i) {
            const size_t idx = size_t(voice.pos);
            if (idx + 1 >= sampleCount) {
                finished = true;
                break;
            }
            const double frac = voice.pos - double(idx);
            const float l0 = s->pcm[idx * 2];
            const float r0 = s->pcm[idx * 2 + 1];
            const float l1 = s->pcm[(idx + 1) * 2];
            const float r1 = s->pcm[(idx + 1) * 2 + 1];
            out[i * 2] += (l0 + (l1 - l0) * float(frac)) * voice.volume * sv;
            out[i * 2 + 1] += (r0 + (r1 - r0) * float(frac)) * voice.volume * sv;
            voice.pos += step;
        }
        if (finished) voices_[v] = voices_[--voiceCount_];
        else ++v;
    }

    for (int i = 0; i < frames * 2; ++i) {
        out[i] = std::clamp(out[i], -1.0f, 1.0f);
    }
}
